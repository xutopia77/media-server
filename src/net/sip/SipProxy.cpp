// Native SIP proxy implementation for GB28181 signaling.
// Replaces the former osip2/pjsip backends with a self-contained text codec
// plus uvpp based UDP/TCP transport.

#include "SipProxy.h"

#include "EnvironmentBase.h"
#include "HTTPDigest.h"
#include "SocketAddr.hpp"
#include "net/tcp/TcpCli.hpp"
#include "TcpCon.hpp"
#include "net/tcp/TcpSrv.hpp"
#include "Udp.hpp"
#include "logger.hpp"
#include "SdpAnalyze.hpp"
#include "timeex.hpp"
#include "uuid.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifndef WIN32
#include <strings.h>
#endif

namespace nsSip {

namespace {

const size_t SIP_MAX_HEADER_SIZE = 64 * 1024;  // sanity cap for one header block
const size_t SIP_MAX_BUFFER_SIZE = 1024 * 1024;

std::string trim_str(const std::string& _s) {
    size_t b = _s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) {
        return "";
    }
    size_t e = _s.find_last_not_of(" \t\r\n");
    return _s.substr(b, e - b + 1);
}

std::string str_to_lower(const std::string& _s) {
    std::string out = _s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char _c) { return std::tolower(_c); });
    return out;
}

std::string str_to_upper(const std::string& _s) {
    std::string out = _s;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char _c) { return std::toupper(_c); });
    return out;
}

std::string sip_trans_str(SipTransportType _t) { return _t == SipTransportType::Udp ? "UDP" : "TCP"; }

// ---------------- wire format helpers ----------------
// The formats below intentionally match the messages the legacy osip/pjsip
// backends produced, so peers see the same wire behavior.

std::string sip_make_call_id() { return make_uuid16(); }

// ACK sip:34017101011320000003@192.168.6.156:5061 SIP/2.0
std::string sip_gen_ack(SipAck& _ack) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "ACK sip:%s@%s SIP/2.0", _ack.user.c_str(), _ack.host.c_str());
    return tmp_buf;
}

// SIP/2.0 200 OK
std::string sip_gen_resp_url(int _code, const std::string& _status) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "SIP/2.0 %d %s", _code, _status.c_str());
    return tmp_buf;
}

// REGISTER sip:34020000002000000001@3402000000 SIP/2.0
std::string sip_gen_req_url(const std::string& _method, const std::string& _sip_id, const std::string& _sip_realm) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "%s sip:%s@%s SIP/2.0", _method.c_str(), _sip_id.c_str(), _sip_realm.c_str());
    return tmp_buf;
}

// Via: SIP/2.0/TCP 192.168.6.156:5060;rport;branch=z9hG4bK1845429872
std::string sip_gen_via(SipVia& _via) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "Via: SIP/2.0/%s %s;rport;branch=%s", _via.transport.c_str(),
             _via.host.c_str(), _via.branch.c_str());
    return tmp_buf;
}

// Response Via echoes the request Via with the received port filled in.
std::string sip_gen_via_echo(const SipVia& _via, uint16_t _peer_port) {
    char tmp_buf[512] = {0};
    std::string transport = _via.transport.empty() ? "UDP" : _via.transport;
    snprintf(tmp_buf, sizeof(tmp_buf), "Via: SIP/2.0/%s %s;rport=%u;branch=%s", transport.c_str(),
             _via.host.c_str(), (unsigned)_peer_port, _via.branch.c_str());
    return tmp_buf;
}

// From: <sip:34020000001110000001@3402000000>;tag=109503364
std::string sip_gen_from(SipFrom& _from) {
    char tmp_buf[512] = {0};
    if (_from.tag.empty()) {
        snprintf(tmp_buf, sizeof(tmp_buf), "From: <sip:%s@%s>", _from.user.c_str(), _from.host.c_str());
    } else {
        snprintf(tmp_buf, sizeof(tmp_buf), "From: <sip:%s@%s>;tag=%s", _from.user.c_str(), _from.host.c_str(),
                 _from.tag.c_str());
    }
    return tmp_buf;
}

// To: <sip:34020000002000000001@3402000000>;tag=3015596348
std::string sip_gen_to(SipTo& _to) {
    char tmp_buf[512] = {0};
    if (_to.tag.empty()) {
        snprintf(tmp_buf, sizeof(tmp_buf), "To: <sip:%s@%s>", _to.user.c_str(), _to.host.c_str());
    } else {
        snprintf(tmp_buf, sizeof(tmp_buf), "To: <sip:%s@%s>;tag=%s", _to.user.c_str(), _to.host.c_str(),
                 _to.tag.c_str());
    }
    return tmp_buf;
}

std::string sip_gen_call_id(const std::string& _call_id) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "Call-ID: %s", _call_id.c_str());
    return tmp_buf;
}

std::string sip_gen_cseq(int _seq, const std::string& _method) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "CSeq: %d %s", _seq, _method.c_str());
    return tmp_buf;
}

std::string sip_gen_agent(const std::string& _agent) {
    char tmp_buf[512] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "User-Agent: %s", _agent.c_str());
    return tmp_buf;
}

std::string sip_gen_content_len(int _content_len) {
    char tmp_buf[128] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "Content-Length: %d", _content_len);
    return tmp_buf;
}

std::string sip_gen_content_type(const std::string& _type) {
    char tmp_buf[128] = {0};
    snprintf(tmp_buf, sizeof(tmp_buf), "Content-Type: %s", _type.c_str());
    return tmp_buf;
}

// ---------------- header parsing helpers ----------------

struct SipHeaderLine {
    std::string name;
    std::string value;
};

// Split a header block into lines; supports folded continuation lines
// (leading SP/HT) and both CRLF / LF endings. Header names keep their
// original case; matching is done case-insensitively by the caller.
void sip_split_headers(const std::string& _block, std::vector<SipHeaderLine>& _out) {
    size_t pos = 0;
    while (pos < _block.size()) {
        size_t eol = _block.find('\n', pos);
        if (eol == std::string::npos) {
            eol = _block.size();
        }
        std::string line = _block.substr(pos, eol - pos);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        pos = eol + 1;
        if (line.empty()) {
            continue;
        }
        if ((line[0] == ' ' || line[0] == '\t') && !_out.empty()) {
            // folded continuation of the previous header
            std::string cont = trim_str(line);
            if (!cont.empty()) {
                _out.back().value += " ";
                _out.back().value += cont;
            }
            continue;
        }
        size_t colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        SipHeaderLine h;
        h.name = trim_str(line.substr(0, colon));
        h.value = trim_str(line.substr(colon + 1));
        if (!h.name.empty()) {
            _out.push_back(h);
        }
    }
}

// parse "<sip:user@host[:port]>;tag=xxx" or "sip:user@host[:port];tag=xxx".
// Like the legacy backend, _host keeps the ":port" suffix when a port is
// present, e.g. host = "192.168.6.156:5061".
void sip_parse_addr_spec(const std::string& _in, std::string& _user, std::string& _host, std::string& _tag) {
    std::string s = trim_str(_in);
    _user = "";
    _host = "";
    _tag = "";
    if (s.empty()) {
        return;
    }
    // tag param (never appears inside <>)
    {
        std::string low = str_to_lower(s);
        size_t p = low.find(";tag=");
        if (p != std::string::npos) {
            size_t v = p + 5;
            size_t e = s.find(';', v);
            _tag = trim_str(e == std::string::npos ? s.substr(v) : s.substr(v, e - v));
        }
    }
    // address part
    size_t lt = s.find('<');
    size_t gt = s.rfind('>');
    std::string addr;
    if (lt != std::string::npos && gt != std::string::npos && gt > lt) {
        addr = s.substr(lt + 1, gt - lt - 1);
    } else {
        addr = s.substr(0, s.find(';'));  // tolerate missing brackets
    }
    addr = trim_str(addr);
    std::string low_addr = str_to_lower(addr);
    if (low_addr.rfind("sip:", 0) == 0) {
        addr = addr.substr(4);
    } else if (low_addr.rfind("sips:", 0) == 0) {
        addr = addr.substr(5);
    }
    size_t at = addr.rfind('@');
    if (at != std::string::npos) {
        _user = addr.substr(0, at);
        _host = addr.substr(at + 1);
    } else {
        _host = addr;
    }
}

// parse "SIP/2.0/UDP 192.168.6.156:5061;rport;branch=z9hG4bK897"
void sip_parse_via(const std::string& _in, SipVia& _via) {
    std::string s = trim_str(_in);
    size_t sp = s.find(' ');
    if (sp == std::string::npos) {
        return;
    }
    std::string proto = s.substr(0, sp);
    if (proto.rfind("SIP/2.0/", 0) == 0 && proto.size() > 8) {
        _via.transport = str_to_upper(proto.substr(8));
    }
    std::string rest = trim_str(s.substr(sp + 1));
    size_t semi = rest.find(';');
    std::string hostport = trim_str(semi == std::string::npos ? rest : rest.substr(0, semi));
    _via.host = hostport;
    _via.port = 0;
    size_t colon = hostport.rfind(':');
    if (colon != std::string::npos && colon + 1 < hostport.size()) {
        if (hostport.find_first_not_of("0123456789", colon + 1) == std::string::npos) {
            _via.host = hostport.substr(0, colon);
            _via.port = (uint16_t)atoi(hostport.c_str() + colon + 1);
        }
    }
    std::string low = str_to_lower(rest);
    size_t b = low.find("branch=");
    if (b != std::string::npos) {
        size_t v = b + 7;
        size_t e = rest.find(';', v);
        _via.branch = trim_str(e == std::string::npos ? rest.substr(v) : rest.substr(v, e - v));
    }
}

// Locate the header/body separator inside one message text.
// Returns separator start (npos when not found), separator length out.
size_t sip_find_body_sep(const std::string& _msg, size_t& _sep_len) {
    size_t p1 = _msg.find("\r\n\r\n");
    size_t p2 = _msg.find("\n\n");
    if (p1 == std::string::npos && p2 == std::string::npos) {
        return std::string::npos;
    }
    if (p1 == std::string::npos) {
        _sep_len = 2;
        return p2;
    }
    if (p2 == std::string::npos) {
        _sep_len = 4;
        return p1;
    }
    if (p2 < p1) {
        _sep_len = 2;
        return p2;
    }
    _sep_len = 4;
    return p1;
}

}  // namespace

// ---------------- digest auth helpers ----------------
// Exported in SipPub.h so both the proxy layer and GB server can reuse them.

// Parse "Digest realm="x", nonce="y", ..." style header values (both
// WWW-Authenticate and Authorization). Values may be quoted or bare.
void sip_parse_auth_params(const std::string& _in, std::map<std::string, std::string>& _out) {
    std::string s = trim_str(_in);
    // strip the leading scheme ("Digest ")
    std::string low = str_to_lower(s);
    if (low.rfind("digest", 0) == 0) {
        s = trim_str(s.substr(6));
    }
    size_t i = 0;
    while (i < s.size()) {
        size_t eq = s.find('=', i);
        if (eq == std::string::npos) {
            break;
        }
        std::string key = trim_str(str_to_lower(s.substr(i, eq - i)));
        size_t vbegin = eq + 1;
        std::string value;
        if (vbegin < s.size() && s[vbegin] == '"') {
            size_t vend = s.find('"', vbegin + 1);
            if (vend == std::string::npos) {
                value = s.substr(vbegin + 1);
                i = s.size();
            } else {
                value = s.substr(vbegin + 1, vend - vbegin - 1);
                i = vend + 1;
                if (i < s.size() && s[i] == ',') {
                    i++;
                }
            }
        } else {
            size_t vend = s.find(',', vbegin);
            if (vend == std::string::npos) {
                value = trim_str(s.substr(vbegin));
                i = s.size();
            } else {
                value = trim_str(s.substr(vbegin, vend - vbegin));
                i = vend + 1;
            }
        }
        if (!key.empty()) {
            _out[key] = value;
        }
    }
}

// Build the raw Authorization header value for a digest challenge
// (qop is not used, matching common GB28181 device behavior).
std::string sip_make_digest_auth(const std::string& _method, const std::string& _username,
                                 const std::string& _realm, const std::string& _password,
                                 const std::string& _nonce, const std::string& _uri) {
    HASHHEX ha1 = {0};
    HASHHEX response = {0};
    DigestCalcHA1("MD5", _username.c_str(), _realm.c_str(), _password.c_str(), _nonce.c_str(), "", ha1);
    DigestCalcResponse(ha1, _nonce.c_str(), "", "", "", 0, _method.c_str(), _uri.c_str(), "", response);
    char buf[1024] = {0};
    snprintf(buf, sizeof(buf),
             "Digest username=\"%s\", realm=\"%s\", nonce=\"%s\", uri=\"%s\", response=\"%s\", algorithm=MD5",
             _username.c_str(), _realm.c_str(), _nonce.c_str(), _uri.c_str(), response);
    return buf;
}

// ---------------- stream framing ----------------

// Locate one complete SIP message in the receive buffer.
// Returns 1 when found (_msg_size set), 0 when more data is needed,
// -1 when the stream is broken (first line is not SIP).
static int sip_find_msg(const char* _buf, size_t _len, size_t& _msg_size) {
    if (_len == 0) {
        return 0;
    }
    // validate the first line before trusting anything
    {
        const char* nl = (const char*)memchr(_buf, '\n', _len);
        if (!nl) {
            return (_len > 8192) ? -1 : 0;
        }
        std::string first(_buf, nl - _buf);
        if (!first.empty() && first.back() == '\r') {
            first.pop_back();
        }
        bool is_resp = (first.rfind("SIP/", 0) == 0);
        bool is_req = (first.size() > 7 && first.compare(first.size() - 7, 7, "SIP/2.0") == 0);
        if (!is_resp && !is_req) {
            return -1;
        }
    }
    // locate the header/body separator
    size_t p1 = std::string::npos;
    size_t p2 = std::string::npos;
    for (size_t i = 0; i + 3 < _len; i++) {
        if (_buf[i] == '\r' && _buf[i + 1] == '\n' && _buf[i + 2] == '\r' && _buf[i + 3] == '\n') {
            p1 = i;
            break;
        }
    }
    for (size_t i = 0; i + 1 < _len; i++) {
        if (_buf[i] == '\n' && _buf[i + 1] == '\n') {
            p2 = i;
            break;
        }
    }
    if (p1 == std::string::npos && p2 == std::string::npos) {
        if (_len > SIP_MAX_HEADER_SIZE) {
            return -1;  // header block oversized, drop the stream
        }
        return 0;
    }
    size_t sep_pos;
    size_t sep_len;
    if (p1 == std::string::npos) {
        sep_pos = p2;
        sep_len = 2;
    } else if (p2 == std::string::npos) {
        sep_pos = p1;
        sep_len = 4;
    } else if (p2 < p1) {
        sep_pos = p2;
        sep_len = 2;
    } else {
        sep_pos = p1;
        sep_len = 4;
    }
    // scan the header block for Content-Length (case-insensitive)
    int content_len = 0;
    {
        std::string headers(_buf, sep_pos);
        size_t pos = 0;
        while (pos < headers.size()) {
            size_t eol = headers.find('\n', pos);
            if (eol == std::string::npos) {
                eol = headers.size();
            }
            std::string line = headers.substr(pos, eol - pos);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            pos = eol + 1;
            if (line.size() <= 15) {
                continue;
            }
            std::string low = str_to_lower(line.substr(0, 15));
            if (low == "content-length:") {
                content_len = atoi(line.c_str() + 15);
                if (content_len < 0) {
                    return -1;
                }
            }
        }
    }
    _msg_size = sep_pos + sep_len + (size_t)content_len;
    if (_msg_size > _len) {
        return 0;  // body not complete yet
    }
    return 1;
}

// ---------------- SipReqProto ----------------

bool SipReqProto::parse(const char* _buf, size_t _len) {
    if (!_buf || _len == 0) {
        return false;
    }
    std::string msg(_buf, _len);
    // request line: METHOD sp request-uri sp SIP/2.0
    size_t line_end = msg.find('\n');
    if (line_end == std::string::npos) {
        return false;
    }
    std::string first = msg.substr(0, line_end);
    if (!first.empty() && first.back() == '\r') {
        first.pop_back();
    }
    size_t sp1 = first.find(' ');
    size_t sp2 = first.rfind(' ');
    if (sp1 == std::string::npos || sp2 == std::string::npos || sp2 <= sp1) {
        return false;
    }
    if (first.compare(sp2 + 1, 7, "SIP/2.0") != 0) {
        return false;
    }
    m_method = sip_method_get_by_str(str_to_upper(first.substr(0, sp1)));
    if (m_method == SipMethod::Unknown) {
        return false;
    }
    // header block + body
    size_t sep_len = 0;
    size_t sep = sip_find_body_sep(msg, sep_len);
    size_t hdr_end = (sep == std::string::npos) ? msg.size() : sep;
    if (hdr_end < line_end + 1) {
        return false;
    }
    int content_len = 0;
    std::vector<SipHeaderLine> headers;
    sip_split_headers(msg.substr(line_end + 1, hdr_end - line_end - 1), headers);
    for (auto& h : headers) {
        std::string name = str_to_lower(h.name);
        if (name == "from") {
            sip_parse_addr_spec(h.value, m_from.user, m_from.host, m_from.tag);
            m_sip_id = m_from.user;
            m_sip_realm = m_from.host;
        } else if (name == "to") {
            sip_parse_addr_spec(h.value, m_to.user, m_to.host, m_to.tag);
        } else if (name == "via") {
            if (m_via.host.empty()) {
                sip_parse_via(h.value, m_via);  // keep the first (topmost) via
            }
        } else if (name == "call-id") {
            m_call_id = h.value;
        } else if (name == "cseq") {
            // "1 REGISTER"
            std::istringstream is(h.value);
            std::string method;
            is >> m_seq >> method;
        } else if (name == "expires") {
            m_expires = (uint32_t)atoi(h.value.c_str());
        } else if (name == "content-type") {
            m_content_type = h.value;
        } else if (name == "content-length") {
            content_len = atoi(h.value.c_str());
            if (content_len < 0) {
                return false;
            }
        } else if (name == "authorization") {
            m_auth = h.value;
        }
    }
    if (sep != std::string::npos && content_len > 0) {
        size_t body_off = sep + sep_len;
        size_t avail = msg.size() - body_off;
        m_body = msg.substr(body_off, std::min((size_t)content_len, avail));
    }
    return true;
}

std::string SipReqProto::gen(GenParam& _param) {
    SipProxyInfo* info = _param.m_info;
    if (!info) {
        return "";
    }
    const std::string crlf = "\r\n";
    const std::string method = sip_method_get_str(m_method);
    std::stringstream ss;
    SipVia via;
    if (m_via.host.empty()) {
        via.branch = make_uuid16();
        via.host = info->ip + ":" + std::to_string(info->port);
        via.transport = sip_trans_str(info->type);
    } else {
        via = m_via;  // caller preset the via (e.g. retransmission)
    }
    SipFrom from;
    from.user = info->sipId;
    from.host = info->sipRealm;
    from.tag = m_from.tag;
    SipTo to;
    to.user = m_sip_id;
    to.host = m_sip_realm.empty() ? info->sipRealm : m_sip_realm;
    to.tag = m_to.tag;
    if (m_method == SipMethod::Register) {
        to.user = info->sipId;
        to.host = info->sipRealm;
    }
    ss << sip_gen_req_url(method, m_sip_id, m_sip_realm.empty() ? info->sipRealm : m_sip_realm) << crlf;
    ss << sip_gen_via(via) << crlf;
    ss << sip_gen_from(from) << crlf;
    ss << sip_gen_to(to) << crlf;
    if (m_method == SipMethod::Register) {
        char contact[256] = {0};
        snprintf(contact, sizeof(contact), "Contact: <sip:%s@%s:%d>", info->sipId.c_str(), info->ip.c_str(),
                 info->port);
        ss << contact << crlf;
    }
    ss << sip_gen_call_id(m_call_id) << crlf;
    ss << sip_gen_cseq(++m_seq, method) << crlf;
    ss << sip_gen_agent(info->m_name) << crlf;
    if (m_method == SipMethod::Register) {
        ss << (m_is_unregister ? "Expires: 0" : "Expires: 3600") << crlf;
    }
    if (!m_auth.empty()) {
        ss << "Authorization: " << m_auth << crlf;
    }
    if (!m_body.empty()) {
        ss << sip_gen_content_type(m_content_type) << crlf;
        ss << sip_gen_content_len((int)m_body.size()) << crlf;
        ss << crlf;
        ss << m_body;
    } else {
        ss << sip_gen_content_len(0) << crlf;
        ss << crlf;
    }
    return ss.str();
}

// ---------------- SipRespProto ----------------

bool SipRespProto::parse(const char* _buf, size_t _len) {
    if (!_buf || _len == 0) {
        return false;
    }
    std::string msg(_buf, _len);
    // status line: SIP/2.0 sp code [reason...]
    size_t line_end = msg.find('\n');
    if (line_end == std::string::npos) {
        return false;
    }
    std::string first = msg.substr(0, line_end);
    if (!first.empty() && first.back() == '\r') {
        first.pop_back();
    }
    if (first.rfind("SIP/", 0) != 0) {
        return false;
    }
    {
        // status line: "SIP/2.0 <code> [reason]"
        size_t sp = first.find(' ');
        if (sp == std::string::npos) {
            return false;
        }
        std::istringstream is(first.substr(sp + 1));
        is >> m_code;
        if (m_code < 100 || m_code > 699) {
            return false;
        }
        std::string rest;
        std::getline(is, rest);
        m_status = trim_str(rest);
    }
    size_t sep_len = 0;
    size_t sep = sip_find_body_sep(msg, sep_len);
    size_t hdr_end = (sep == std::string::npos) ? msg.size() : sep;
    int content_len = 0;
    std::vector<SipHeaderLine> headers;
    sip_split_headers(msg.substr(line_end + 1, hdr_end - line_end - 1), headers);
    for (auto& h : headers) {
        std::string name = str_to_lower(h.name);
        if (name == "from") {
            sip_parse_addr_spec(h.value, m_from.user, m_from.host, m_from.tag);
            m_sip_id = m_from.user;
            m_sip_realm = m_from.host;
        } else if (name == "to") {
            sip_parse_addr_spec(h.value, m_to.user, m_to.host, m_to.tag);
        } else if (name == "via") {
            if (m_via.host.empty()) {
                sip_parse_via(h.value, m_via);
            }
        } else if (name == "call-id") {
            m_call_id = h.value;
        } else if (name == "cseq") {
            std::istringstream is(h.value);
            std::string method;
            is >> m_seq >> method;
            m_method = sip_method_get_by_str(str_to_upper(method));
        } else if (name == "content-type") {
            m_content_type = h.value;
        } else if (name == "content-length") {
            content_len = atoi(h.value.c_str());
            if (content_len < 0) {
                return false;
            }
        } else if (name == "www-authenticate") {
            m_www_auth = h.value;
        }
    }
    if (sep != std::string::npos && content_len > 0) {
        size_t body_off = sep + sep_len;
        size_t avail = msg.size() - body_off;
        m_body = msg.substr(body_off, std::min((size_t)content_len, avail));
    }
    return true;
}

std::string SipRespProto::gen(GenParam& _param) {
    SipProxyInfo* info = _param.m_info;
    if (!info) {
        return "";
    }
    const std::string crlf = "\r\n";
    std::stringstream ss;
    if (m_method == SipMethod::Ack) {
        // ACK is a new request built from the 200 OK it acknowledges
        ss << sip_gen_ack(m_ack) << crlf;
        SipVia via;
        via.transport = sip_trans_str(info->type);
        via.host = info->ip + ":" + std::to_string(info->port);
        via.branch = make_uuid16();
        ss << sip_gen_via(via) << crlf;
    } else {
        ss << sip_gen_resp_url(m_code, m_status) << crlf;
        if (!m_via.host.empty()) {
            ss << sip_gen_via_echo(m_via, m_peer_port) << crlf;
        } else {
            SipVia via;
            via.transport = sip_trans_str(info->type);
            via.host = info->ip + ":" + std::to_string(info->port);
            via.branch = make_uuid16();
            ss << sip_gen_via(via) << crlf;
        }
    }
    ss << sip_gen_from(m_from) << crlf;
    SipTo to = m_to;
    if (m_method == SipMethod::Ack) {
        to.user = m_ack.user;
        to.host = m_ack.host;
    }
    ss << sip_gen_to(to) << crlf;
    ss << sip_gen_call_id(m_call_id) << crlf;
    ss << sip_gen_cseq(m_seq, sip_method_get_str(m_method)) << crlf;
    ss << sip_gen_agent(info->m_name) << crlf;
    if (!m_www_auth.empty() && m_method != SipMethod::Ack) {
        ss << "WWW-Authenticate: " << m_www_auth << crlf;
    }
    if (!m_body.empty() && m_method != SipMethod::Ack) {
        ss << sip_gen_content_type(m_content_type) << crlf;
        ss << sip_gen_content_len((int)m_body.size()) << crlf;
        ss << crlf;
        ss << m_body;
    } else {
        ss << sip_gen_content_len(0) << crlf;
        ss << crlf;
    }
    return ss.str();
}

// ---------------- transport ----------------

class SipProto {
protected:
    enum class CliSrv { C, S } m_cs;
    explicit SipProto(CliSrv _cs) : m_cs(_cs) {}

    EnvironmentBase* m_env = nullptr;
    std::shared_ptr<uv::TcpSrv> m_tcp_srv;
    std::shared_ptr<uv::TcpCli> m_tcp_cli;
    std::shared_ptr<uv::Udp> m_udp;
    std::vector<uint8_t> m_buf;
    std::function<void()> m_on_sip_ready_cbk;
    std::function<void()> m_on_sip_stop_cbk;

    bool start_transport(SipProxyInfo& _info, SipRegisterReq* _reg_req = nullptr,
                         std::function<void()> _cbk = nullptr);
    bool stop_transport(std::function<void()> _cbk = nullptr);
    void handle_tcp_pkt(uv::SocketAddr _addr, const char* _buf, ssize_t _len);
    void handle_udp_pkt(uv::SocketAddr _addr, const char* _buf, ssize_t _len);
    void parse_stream(uv::SocketAddr _addr, const char* _buf, ssize_t _len);
    virtual void handle_req(uv::SocketAddr _addr, SipReq::Ptr _req) = 0;
    virtual void handle_resp(uv::SocketAddr _addr, SipResp::Ptr _resp) = 0;
    bool send_data(uv::SocketAddr& _to, const std::string& _msg);
    uint32_t m_req_seq = 0;
    uint32_t make_req_seq() { return m_req_seq++; }
    void do_resp_req(SipProxyInfo& _info, SipReq::Ptr _req, int _code, std::string _status, std::string _msg,
                     const std::string& _www_auth = "");
};

void SipProto::handle_tcp_pkt(uv::SocketAddr _addr, const char* _buf, ssize_t _len) {
    parse_stream(_addr, _buf, _len);
}

void SipProto::handle_udp_pkt(uv::SocketAddr _addr, const char* _buf, ssize_t _len) {
    parse_stream(_addr, _buf, _len);
}

void SipProto::parse_stream(uv::SocketAddr _addr, const char* _buf, ssize_t _len) {
    LOG_D("sip recv [%s] %u bytes", _addr.to_string().c_str(), (unsigned)_len);
    m_buf.insert(m_buf.end(), _buf, _buf + _len);
    // strip leading NUL padding (seen from some devices)
    size_t start = 0;
    while (start < m_buf.size() && m_buf[start] == 0) {
        start++;
    }
    if (start > 0) {
        m_buf.erase(m_buf.begin(), m_buf.begin() + start);
    }
    while (!m_buf.empty()) {
        size_t msg_size = 0;
        int re = sip_find_msg((const char*)m_buf.data(), m_buf.size(), msg_size);
        if (re == 0) {
            if (m_buf.size() > SIP_MAX_BUFFER_SIZE) {
                LOG_E("sip recv buffer overflow, drop %u bytes", (unsigned)m_buf.size());
                m_buf.clear();
            }
            return;
        }
        if (re < 0) {
            LOG_E("sip recv broken stream, drop %u bytes", (unsigned)m_buf.size());
            m_buf.clear();
            return;
        }
        std::string recv_msg((const char*)m_buf.data(), msg_size);
        m_buf.erase(m_buf.begin(), m_buf.begin() + msg_size);
        static const std::string kRespTag = "SIP/";
        bool is_resp = (recv_msg.compare(0, kRespTag.size(), kRespTag) == 0);
        if (is_resp) {
            auto resp = std::make_shared<SipRespProto>();
            resp->m_peer_ip = _addr.ip;
            resp->m_peer_port = _addr.port;
            if (!resp->parse(recv_msg.c_str(), recv_msg.size())) {
                LOG_E("sip parse resp err [%s]", recv_msg.c_str());
                continue;
            }
            handle_resp(_addr, resp);
        } else {
            auto req = std::make_shared<SipReqProto>();
            req->m_peer_ip = _addr.ip;
            req->m_peer_port = _addr.port;
            if (!req->parse(recv_msg.c_str(), recv_msg.size())) {
                LOG_E("sip parse req err [%s]", recv_msg.c_str());
                continue;
            }
            handle_req(_addr, req);
        }
    }
}

bool SipProto::send_data(uv::SocketAddr& _to, const std::string& _msg) {
    const char* data_ptr = _msg.c_str();
    unsigned data_len = (unsigned)_msg.length();
    if (m_tcp_srv) {
        auto name = _to.to_string();
        m_tcp_srv->write(name, data_ptr, data_len);
        return true;
    } else if (m_udp) {
        return m_udp->send(_to, data_ptr, data_len);
    } else if (m_tcp_cli) {
        return m_tcp_cli->write(data_ptr, data_len);
    }
    return false;
}

void SipProto::do_resp_req(SipProxyInfo& _info, SipReq::Ptr _req, int _code, std::string _status, std::string _msg,
                           const std::string& _www_auth) {
    auto sipreq = std::dynamic_pointer_cast<SipReqProto>(_req);
    if (!sipreq) {
        return;
    }
    SipRespProto::GenParam gen_param;
    gen_param.m_info = &_info;

    auto resp = std::make_shared<SipRespProto>();
    resp->m_code = _code;
    resp->m_status = _status;
    resp->m_from.host = _req->m_to.host;
    resp->m_from.user = _req->m_to.user;
    resp->m_to.host = _req->m_from.host;
    resp->m_to.user = _req->m_from.user;
    if (resp->m_to.tag.empty()) {
        resp->m_to.tag = make_uuid16();  // responses carry a locally generated to-tag
    }
    resp->m_via = _req->m_via;
    resp->m_call_id = sipreq->m_call_id;
    resp->m_method = _req->m_method;
    resp->m_seq = _req->m_seq;  // echo the request cseq
    resp->m_www_auth = _www_auth;
    resp->m_sip_id = _req->m_from.user;
    resp->m_sip_realm = _req->m_to.host;
    resp->m_peer_ip = _req->m_peer_ip;
    resp->m_peer_port = _req->m_peer_port;
    if (_req->m_method == SipMethod::Invite) {
        resp->m_content_type = "application/sdp";
        resp->m_body = _msg;
    }
    auto msg = resp->gen(gen_param);
    auto addr = uv::SocketAddr(sipreq->m_peer_ip, sipreq->m_peer_port);
    LOG_D("%s send resp[%s][%s]", _info.m_name.c_str(), addr.to_string().c_str(), msg.c_str());
    send_data(addr, msg);
    // close the tcp connection after answering an un-REGISTER
    if (_info.type == SipTransportType::Tcp && m_tcp_srv && _req->m_method == SipMethod::Register &&
        _req->m_expires == 0) {
        m_tcp_srv->close_con(addr.to_string());
    }
    if (_req->m_method == SipMethod::Invite) {
        return;
    }
    if (_msg.empty()) {
        return;
    }
    // legacy behavior kept: a MESSAGE response carrying a body is followed by
    // a separate MESSAGE request with that body (e.g. the catalog answer)
    {
        auto sipmsg = std::make_shared<SipReqProto>();
        sipmsg->m_sip_id = _req->m_from.user;
        sipmsg->m_sip_realm = _req->m_from.host;
        sipmsg->m_method = SipMethod::Message;
        sipmsg->m_content_type = "Application/MANSCDP+xml";
        sipmsg->m_body = _msg;
        sipmsg->m_call_id = sip_make_call_id();
        sipmsg->m_seq = make_req_seq();
        sipmsg->m_peer_ip = _req->m_peer_ip;
        sipmsg->m_peer_port = _req->m_peer_port;
        SipReqProto::GenParam msg_gen_param;
        msg_gen_param.m_info = &_info;
        auto msg2 = sipmsg->gen(msg_gen_param);
        LOG_I("%s send[%s][%s]", _info.m_name.c_str(), addr.to_string().c_str(), msg2.c_str());
        send_data(addr, msg2);
    }
}

bool SipProto::stop_transport(std::function<void()> _cbk) {
    m_on_sip_stop_cbk = _cbk;
    if (m_tcp_cli) {
        m_tcp_cli->close([&](uv::TcpCli*) {
            LOG_I("sip tcp cli on closed");
            if (m_on_sip_stop_cbk) {
                m_on_sip_stop_cbk();
            }
        });
    }
    if (m_tcp_srv) {
        m_tcp_srv->close([&]() {
            LOG_I("sip tcp srv on closed");
            if (m_on_sip_stop_cbk) {
                m_on_sip_stop_cbk();
            }
        });
    }
    if (m_udp) {
        m_udp->close([&]() {
            LOG_I("sip udp on closed");
            if (m_on_sip_stop_cbk) {
                m_on_sip_stop_cbk();
            }
        });
    }
    return true;
}

bool SipProto::start_transport(SipProxyInfo& _info, SipRegisterReq* _reg_req, std::function<void()> _cbk) {
    m_on_sip_ready_cbk = _cbk;
    if (!m_env) {
        LOG_E("%s start err, env not set", _info.m_name.c_str());
        return false;
    }
    // servers bind the wildcard address so any interface can reach them
    // (the advertised ip is carried in Via/SDP via _info.ip); clients bind
    // the local interface explicitly
    uv::SocketAddr addr(m_cs == CliSrv::S ? "0.0.0.0" : _info.ip, _info.port);
    if (_info.type == SipTransportType::Tcp) {
        if (m_cs == CliSrv::C) {
            if ((!_reg_req) || (_reg_req->srv_port == 0)) {
                LOG_E("sip cli start err, no srv info");
                return false;
            }
            SipRegisterReq* reg_req = _reg_req;
            uv::SocketAddr local_addr(_info.ip, _info.port);
            uv::SocketAddr srv_addr(reg_req->srv_ip, reg_req->srv_port);
            m_tcp_cli = std::make_shared<uv::TcpCli>(m_env->getCtx());
            m_tcp_cli->set_msg_cbk([&](const char* _buf, ssize_t _len) {
                auto saddr = uv::SocketAddr(reg_req->srv_ip, reg_req->srv_port);
                handle_tcp_pkt(saddr, _buf, _len);
            });
            m_tcp_cli->set_status_cbk([&](uv::TcpConStatus _status) {
                LOG_I("%s con status:%s", _info.m_name.c_str(), tcp_con_get_status_str(_status).c_str());
                if (_status == uv::TcpConStatus::Success && m_on_sip_ready_cbk) {
                    m_on_sip_ready_cbk();
                }
            });
            m_tcp_cli->connect(local_addr, srv_addr);
            LOG_I("%s tcp listen %s , srv %s", _info.m_name.c_str(), addr.to_string().c_str(),
                  srv_addr.to_string().c_str());
        } else {
            m_tcp_srv = uv::TcpSrv::New(m_env->getCtx());
            m_tcp_srv->set_msg_cbk([&](uv::TcpConnectionPtr _con, const char* _buf, ssize_t _len) {
                auto saddr = _con->get_peer_addr();
                handle_tcp_pkt(saddr, _buf, _len);
            });
            bool b_re = m_tcp_srv->bindAndListen(addr);
            LOG_I("%s tcp listen %s %s", _info.m_name.c_str(), addr.to_string().c_str(), b_re ? "success" : "failed");
        }
    } else if (_info.type == SipTransportType::Udp) {
        m_udp = std::make_shared<uv::Udp>(m_env->getCtx());
        m_udp->bindAndRead(addr);
        m_udp->set_msg_cbk(std::bind(&SipProto::handle_udp_pkt, this, std::placeholders::_1, std::placeholders::_2,
                                     std::placeholders::_3));
        LOG_I("%s udp listen %s", _info.m_name.c_str(), addr.to_string().c_str());
    } else {
        LOG_W("%s unknown transport", _info.m_name.c_str());
        return false;
    }
    return true;
}

// ---------------- SipSrvProto ----------------

class SipSrvProto : public SipSrv, public SipProto {
public:
    explicit SipSrvProto(SipProxyInfo _info) : SipProto(CliSrv::S) {
        m_info = _info;
        m_env = _info.m_env;
    }
    bool send_req(SipReq::Ptr _req) override;
    void resp_req(SipReq::Ptr _req, int _code = 200, std::string _status = "OK", std::string _msg = "") override {
        do_resp_req(m_info, _req, _code, _status, _msg);
    }
    void resp_req_with_auth(SipReq::Ptr _req, const std::string& _www_auth) override {
        do_resp_req(m_info, _req, 401, "Unauthorized", "", _www_auth);
    }
    void ack(SipResp::Ptr _resp) override;
    bool start() override { return start_transport(m_info); }
    bool stop() override { return stop_transport(); }

protected:
    void handle_req(uv::SocketAddr _addr, SipReq::Ptr _req) override {
        if (m_on_req_cbk) {
            m_on_req_cbk(_req);
        }
    }
    void handle_resp(uv::SocketAddr _addr, SipResp::Ptr _resp) override {
        if (m_on_resp_cbk) {
            m_on_resp_cbk(_resp);
        }
    }
};

bool SipSrvProto::send_req(SipReq::Ptr _req) {
    auto req = std::dynamic_pointer_cast<SipReqProto>(_req);
    if (!req) {
        return false;
    }
    switch (req->m_method) {
        case SipMethod::Bye:
            req->m_to.tag = make_uuid16();
            break;
        case SipMethod::Ack:
            break;
        case SipMethod::Invite:
            req->m_from.tag = make_uuid16();
            req->m_call_id = sip_make_call_id();
            break;
        default:
            req->m_call_id = sip_make_call_id();
            break;
    }
    req->m_seq = make_req_seq();
    SipReqProto::GenParam gen_param;
    gen_param.m_info = &m_info;
    uv::SocketAddr addr(req->m_peer_ip, req->m_peer_port);
    auto msg = req->gen(gen_param);
    LOG_I("%s send[%s][%s]", m_info.m_name.c_str(), addr.to_string().c_str(), msg.c_str());
    return send_data(addr, msg);
}

void SipSrvProto::ack(SipResp::Ptr _resp) {
    auto sipresp = std::dynamic_pointer_cast<SipRespProto>(_resp);
    if (!sipresp) {
        return;
    }
    sipresp->m_method = SipMethod::Ack;
    sipresp->m_ack.user = _resp->m_from.user;
    sipresp->m_ack.host = _resp->m_from.host;
    sipresp->m_from.host = _resp->m_to.host;
    sipresp->m_from.user = _resp->m_to.user;
    SipRespProto::GenParam param;
    param.m_info = &m_info;
    auto msg = sipresp->gen(param);
    uv::SocketAddr addr = uv::SocketAddr(_resp->m_peer_ip, _resp->m_peer_port);
    LOG_I("%s send[%s][%s]", m_info.m_name.c_str(), addr.to_string().c_str(), msg.c_str());
    send_data(addr, msg);
}

// ---------------- SipCliProto ----------------

class SipCliProto : public SipCli, public SipProto {
public:
    explicit SipCliProto(SipProxyInfo _info) : SipProto(CliSrv::C) {
        m_info = _info;
        m_env = _info.m_env;
    }
    void resp_req(SipReq::Ptr _req, int _code = 200, std::string _status = "OK", std::string _msg = "") override {
        do_resp_req(m_info, _req, _code, _status, _msg);
    }
    bool send_req(SipReq::Ptr _req) override;
    bool start(std::function<void()> _cbk) override { return start_transport(m_info, &m_reg_req, _cbk); }
    bool stop(std::function<void()> _cbk) override { return stop_transport(_cbk); }
    bool start_register(const SipRegisterReq _reg_info) override;
    bool unregister(const SipRegisterReq _reg_info) override;

protected:
    void handle_req(uv::SocketAddr _addr, SipReq::Ptr _req) override {
        if (m_on_req_cbk) {
            m_on_req_cbk(_req);
        }
    }
    void handle_resp(uv::SocketAddr _addr, SipResp::Ptr _resp) override;
    bool send_register(const SipRegisterReq& _reg_info, bool _unregister);

protected:
    std::string m_reg_call_id;  // register dialog call-id, kept across the 401 retry
    std::string m_auth_hdr;     // last Authorization header value ("" when unauthenticated)
};

bool SipCliProto::send_req(SipReq::Ptr _req) {
    auto req = std::dynamic_pointer_cast<SipReqProto>(_req);
    if (!req) {
        return false;
    }
    req->m_from.tag = make_uuid16();
    req->m_call_id = sip_make_call_id();
    switch (req->m_method) {
        case SipMethod::Message:
            break;  // keepalive keeps its own cseq progression
        default:
            req->m_seq = make_req_seq();
            break;
    }
    SipReqProto::GenParam gen_param;
    gen_param.m_info = &m_info;
    uv::SocketAddr addr(req->m_peer_ip, req->m_peer_port);
    auto msg = req->gen(gen_param);
    if (req->type == SipReq::Type::Keepalive) {
        LOG_D("send heart beart");
    } else {
        LOG_D("%s send[%s][%s]", m_info.m_name.c_str(), addr.to_string().c_str(), msg.c_str());
    }
    return send_data(addr, msg);
}

bool SipCliProto::send_register(const SipRegisterReq& _reg_info, bool _unregister) {
    m_reg_req = _reg_info;
    if (m_reg_call_id.empty()) {
        m_reg_call_id = sip_make_call_id();
    }
    auto req = std::make_shared<SipReqProto>();
    req->m_method = SipMethod::Register;
    req->m_is_unregister = _unregister;
    req->m_sip_id = _reg_info.srv_sip_id;
    req->m_sip_realm = _reg_info.srv_host.empty() ? "3402000000" : _reg_info.srv_host;
    req->m_call_id = m_reg_call_id;
    req->m_seq = make_req_seq();
    req->m_auth = m_auth_hdr;
    req->m_peer_ip = _reg_info.srv_ip;
    req->m_peer_port = _reg_info.srv_port;
    SipReqProto::GenParam gen_param;
    gen_param.m_info = &m_info;
    uv::SocketAddr addr(_reg_info.srv_ip, _reg_info.srv_port);
    auto msg = req->gen(gen_param);
    LOG_I("%s send[%s][%s]", m_info.m_name.c_str(), addr.to_string().c_str(), msg.c_str());
    return send_data(addr, msg);
}

bool SipCliProto::start_register(const SipRegisterReq _reg_info) {
    m_reg_call_id = sip_make_call_id();
    m_auth_hdr = "";
    return send_register(_reg_info, false);
}

bool SipCliProto::unregister(const SipRegisterReq _reg_info) {
    m_reg_call_id = sip_make_call_id();
    m_auth_hdr = "";
    return send_register(_reg_info, true);
}

void SipCliProto::handle_resp(uv::SocketAddr _addr, SipResp::Ptr _resp) {
    if (m_on_resp_cbk) {
        m_on_resp_cbk(_resp);
    }
    // digest challenge: answer a REGISTER 401 once with computed credentials
    if (_resp->m_code == 401 && _resp->m_method == SipMethod::Register && m_auth_hdr.empty() &&
        !_resp->m_www_auth.empty()) {
        std::map<std::string, std::string> params;
        sip_parse_auth_params(_resp->m_www_auth, params);
        auto realm_it = params.find("realm");
        auto nonce_it = params.find("nonce");
        if (realm_it != params.end() && nonce_it != params.end() && !nonce_it->second.empty()) {
            std::string realm = realm_it->second.empty() ? m_reg_req.srv_host : realm_it->second;
            std::string uri = "sip:" + m_reg_req.srv_sip_id + "@" + realm;
            m_auth_hdr = sip_make_digest_auth("REGISTER", m_info.sipId, realm, m_info.sipPass, nonce_it->second, uri);
            LOG_I("%s register challenged, retry with digest auth", m_info.m_name.c_str());
            send_register(m_reg_req, false);
        }
    }
}

// ---------------- factories ----------------

SipReq::Ptr SipReq::New() { return std::make_shared<SipReqProto>(); }

SipResp::Ptr SipResp::New() { return std::make_shared<SipRespProto>(); }

SipSrv::Ptr SipSrv::New(SipProxyInfo _info) { return std::make_shared<SipSrvProto>(_info); }

SipCli::Ptr SipCli::New(SipProxyInfo _info) { return std::make_shared<SipCliProto>(_info); }

// ---------------- sdp ----------------

std::string SipSdp::dump_sdp_req() {
    std::stringstream ss;
    ss << "invite:" << m_invite_type << ",";
    ss << "m_peer_ip:" << m_peer_ip << ",";
    for (auto& media : m_media) {
        ss << "type:" << media->type << ":";
        ss << "port:" << media->peer_port << ",";
        ss << "setup:" << media->setup << ",";
        for (auto rtp : media->rtp) {
            ss << "{" << rtp.codec << "," << rtp.payload << "," << rtp.rate << "},";
        }
    }
    return ss.str();
}

void SipSdp::parse(const std::string _sdp) {
    /*
        gb28181 sdp sample
        v=0
        o=34020000002000000002 0 0 IN IP4 172.20.67.22
        s=Play
        c=IN IP4 172.20.67.22
        t=0 0
        m=video 9000 TCP/RTP/AVP 96
        a=recvonly
        a=rtpmap:96 PS/90000
        y=0200009823
    */
    nsMedia::SdpAnalyze sdp_parser;
    auto jsdp = sdp_parser.parse(_sdp);
    LOG_I("sdp json:%s", jsdp.dump().c_str());

    {
        auto jiter = jsdp.find("connection");
        if (jiter == jsdp.end()) {
            LOG_W("not find connection");
        } else {
            m_peer_ip = (*jiter)["ip"];
        }
    }

    {
        auto jiter = jsdp.find("media");
        if (jiter == jsdp.end() || (!jiter->is_array())) {
            LOG_W("not find media");
        } else {
            for (auto jitem : *jiter) {
                auto media = std::make_shared<Media>();
                m_media.push_back(media);
                media->type = jitem["type"];
                if (jitem.find("setup") != jitem.end()) {
                    media->setup = jitem["setup"];
                }
                auto jitemiter = jitem.find("port");
                if (jitemiter != jitem.end()) {
                    media->peer_port = jitemiter->get<int>();
                }
                auto jrtpiter = jitem.find("rtp");
                if (jrtpiter != jitem.end() && jrtpiter->is_array()) {
                    for (auto jrtp : *jrtpiter) {
                        Rtp rtp;
                        rtp.codec = jrtp["codec"];
                        rtp.payload = jrtp["payload"];
                        rtp.rate = jrtp["rate"];
                        media->rtp.push_back(rtp);
                    }
                }
                auto jprotoiter = jitem.find("protocol");
                if (jprotoiter != jitem.end() && jprotoiter->is_string()) {
                    // TCP/RTP/AVP or UDP/RTP/AVP
                    std::string str = jprotoiter->get<std::string>();
                    if (str == "TCP/RTP/AVP") {
                        media->protocol = SipTransportType::Tcp;
                    } else if (str == "UDP/RTP/AVP") {
                        media->protocol = SipTransportType::Udp;
                    }
                }
            }
        }
    }
}

std::string SipUser::dump() {
    std::stringstream ss;
    ss << "ip:" << m_ip << ",";
    ss << "port:" << m_port << ",";
    ss << "id:" << m_id << ",";
    ss << "rtp_port:" << m_rtp_port << ",";
    return ss.str();
}

}  // namespace nsSip

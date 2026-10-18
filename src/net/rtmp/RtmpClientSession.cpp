#include "RtmpClientSession.hpp"
#include "RtmpCtlHandler.hpp"
#include "RtmpPub.hpp"
#include "logger.hpp"
#include "ByteStream.hpp"
#include "amf/amf0.hpp"
namespace nsMedia {
namespace nsRtmp {
RtmpClientSession::RtmpClientSession(EnvironmentBase* _env, RtmpClientCallbackI* callback)
    : conn_(_env,
        std::bind(&RtmpClientSession::on_connect, this, std::placeholders::_1),
        std::bind(&RtmpClientSession::on_read, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3),
        std::bind(&RtmpClientSession::on_write, this, std::placeholders::_1, std::placeholders::_2))
    , hs_(this)
    , ctrl_handler_(this)
    , m_env(_env) {
    msg_cb_ = [callback](int ret_code, MediaPkt::Ptr pkt_ptr) {
        callback->on_message(ret_code, pkt_ptr);
    };
    close_cb_ = [callback](int ret_code) {
        callback->on_close(ret_code);
    };
    LOG_I("rtmp client session construct....");
}

RtmpClientSession::RtmpClientSession(EnvironmentBase* _env, RtmpClientMessageCallback msg_cb, RtmpClientCloseCallback close_cb)
    : conn_(_env,
        std::bind(&RtmpClientSession::on_connect, this, std::placeholders::_1),
        std::bind(&RtmpClientSession::on_read, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3),
        std::bind(&RtmpClientSession::on_write, this, std::placeholders::_1, std::placeholders::_2))
    , msg_cb_(std::move(msg_cb))
    , close_cb_(std::move(close_cb))
    , hs_(this)
    , ctrl_handler_(this)
    , m_env(_env) {
    LOG_I("rtmp client session construct....");
}

RtmpClientSession::~RtmpClientSession() {
    LOG_I("rtmp client session desctruct....");
    close();
}

int RtmpClientSession::start(const std::string& url, bool is_publish) {
    int ret = 0;

    ret = get_rtmp_url_info(url, host_, port_, req_.tcurl_, req_.app_, req_.stream_name_);
    if (ret != 0) {
        LOG_E("fail to get rtmp url:%s, return:%d", url.c_str(), ret);
        return ret;
    }
    req_.key_ = req_.app_;
    req_.key_ += "/";
    req_.key_ += req_.stream_name_;

    req_.publish_flag_ = is_publish;

    LOG_I("get rtmp info host:%s, port:%d, tcurl:%s, app:%s, streamname:%s, key:%s, method:%s",
        host_.c_str(), port_, req_.tcurl_.c_str(), req_.app_.c_str(), req_.stream_name_.c_str(),
        req_.key_.c_str(), is_publish_desc());
   
    this->conn_.connect(this->host_, this->port_);

    return 0;
}

int RtmpClientSession::rtmp_write(MediaPkt::Ptr pkt_ptr) {
    uint16_t csid;
    uint8_t  type_id;

    if (!conn_.is_connect()) {
        LOG_I("rtmp tcp connect is closed...");
        return -1;
    }
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        csid = 6;
        type_id = RTMP_MEDIA_PACKET_VIDEO;
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        csid = 4;
        type_id = RTMP_MEDIA_PACKET_AUDIO;
    } else if (pkt_ptr->av_type_ == MEDIA_METADATA_TYPE) {
        csid = 6;
        type_id = pkt_ptr->typeid_;
    } else {
        LOG_E("doesn't support av type:%d", (int)pkt_ptr->av_type_);
        return -1;
    }
    
        write_data_by_chunk_stream(this, csid,
                    pkt_ptr->dts_, type_id,
                    pkt_ptr->streamid_, this->get_chunk_size(),
                    pkt_ptr->buffer_ptr_);


    return RTMP_OK;
}

int RtmpClientSession::rtmp_send(char* data, int len) {
    conn_.send(data, len);
    return 0;
}

int RtmpClientSession::rtmp_send(std::shared_ptr<DataBuffer> data_ptr) {
    conn_.send(data_ptr->data(), data_ptr->data_len());
    return 0;
}

DataBuffer* RtmpClientSession::get_recv_buffer() {
    return &recv_buffer_;
}

void RtmpClientSession::close() {
    conn_.close();
}

bool RtmpClientSession::is_ready() {
    return client_phase_ == client_media_handle_phase;
}

void RtmpClientSession::on_connect(int ret_code) {
    if (ret_code != 0) {
        LOG_E("rtmp tcp connect error:%d", ret_code);
        close();
        return;
    }

    client_phase_ = client_c0c1_phase;
    recv_buffer_.reset();
    (void)hs_.send_c0c1();
}

void RtmpClientSession::on_write(int ret_code, size_t sent_size) {
    if (ret_code != 0) {
        LOG_E("rtmp write error:%d", ret_code);
        close();
        return;
    }
}

void RtmpClientSession::on_read(int ret_code, const char* data, size_t data_size) {
    if (ret_code != 0) {
        LOG_E("rtmp on read error:%d", ret_code);
        //close();
        if (close_cb_) {
            close_cb_(ret_code);
        }
        return;
    }

    recv_buffer_.append_data(data, data_size);

    int ret = handle_message();
    if (ret < 0) {
        close();
        if (close_cb_) {
            close_cb_(ret);
        }
        return;
    } else if (ret == RTMP_NEED_READ_MORE) {
        return;
    }
    LOG_I("handle message unkown return:%d", ret);
}

int RtmpClientSession::handle_message() {
    int ret = 0;

    if (client_phase_ == client_c0c1_phase) {
        if (!recv_buffer_.require(RtmpClientHandshake::s0s1s2_size)) {
            return RTMP_NEED_READ_MORE;
        }
        uint8_t* p = (uint8_t*)recv_buffer_.data();
        ret = hs_.parse_s0s1s2(p, RtmpClientHandshake::s0s1s2_size);
        if (ret < 0) {
            LOG_E("rtmp handshake parse s0s1s3 error:%d", ret);
            return ret;
        }
        ret = hs_.send_c2();
        if (ret < 0) {
            LOG_E("rtmp handshake send c2 error:%d", ret);
            return ret;
        }
        LOG_I("rtmp client handshake is done");

        client_phase_ = client_connect_phase;
        //send rtmp connect
        ret = rtmp_connect();
        if (ret < 0) {
            LOG_E("rtmp connect error:%d", ret);
            return -1;
        }
        LOG_I("rtmp client connect...");
        client_phase_ = client_connect_resp_phase;
        recv_buffer_.reset();
        return RTMP_NEED_READ_MORE;
    }
    
    if (client_phase_ == client_connect_resp_phase) {
        ret = receive_resp_message();
        if (ret < 0) {
            LOG_E("rtmp connect resp error:%d", ret);
            return -1;
        } else if (ret == RTMP_NEED_READ_MORE) {
            return RTMP_NEED_READ_MORE;
        } else if (ret == 0) {
            client_phase_ = client_create_stream_phase;
        } else {
            LOG_E("rtmp connect resp unkown return:%d", ret);
            return -1;
        }
    }
    
    if (client_phase_ == client_create_stream_phase) {
        //send create stream
        LOG_I("client send create stream message...");
        ret = rtmp_createstream();
        if (ret < 0) {
            LOG_E("rtmp create stream error:%d", ret);
            return ret;
        }
        recv_buffer_.reset();
        client_phase_ = client_create_stream_resp_phase;
        return RTMP_NEED_READ_MORE;
    }

    if (client_phase_ == client_create_stream_resp_phase) {
        ret = receive_resp_message();
        if (ret < 0) {
            LOG_E("rtmp receive resp message in the create stream response phrase error:%d", ret);
            return ret;
        } else if (ret == RTMP_NEED_READ_MORE) {
            return RTMP_NEED_READ_MORE;
        } else if (ret == 0) {
            if (req_.publish_flag_) {
                client_phase_ = client_create_publish_phase;
            } else {
                client_phase_ = client_create_play_phase;
            }
            LOG_I("change to rtmp phase:%s", get_client_phase_desc(client_phase_));
            recv_buffer_.reset();
        } else {
            LOG_E("rtmp connect unkown return:%d", ret);
            return -1;
        }
    }

    if (client_phase_ == client_create_play_phase) {
        ret = rtmp_play();
        if (ret < 0) {
            LOG_E("rtmp play error:%d", ret);
            return ret;
        }
        recv_buffer_.reset();
        client_phase_ = client_media_handle_phase;
        return RTMP_NEED_READ_MORE;
    }

    if (client_phase_ == client_create_publish_phase) {
        ret = rtmp_publish();
        if (ret < 0) {
            LOG_E("rtmp publish error:%d", ret);
            return ret;
        }
        recv_buffer_.reset();
        client_phase_ = client_media_handle_phase;
        LOG_I("client publish send done.");
        return RTMP_NEED_READ_MORE;
    }

    if (client_phase_ == client_media_handle_phase) {
        LOG_D("rtmp client start media %s", is_publish_desc());
        ret = receive_resp_message();
        if (ret < 0) {
            return ret;
        }
        return RTMP_NEED_READ_MORE;
    }
    return ret;
}

int RtmpClientSession::receive_resp_message() {
    CHUNK_STREAM_PTR cs_ptr;
    int ret = -1;

    while(true) {
        //receive fmt+csid | basic header | message header | data
        ret = read_chunk_stream(cs_ptr);
        if ((ret < RTMP_OK) || (ret == RTMP_NEED_READ_MORE)) {
            if (ret < RTMP_OK) {
                LOG_E("read_chunk_stream error:%d", ret);
            }
            return ret;
        }

        //check whether chunk stream is ready(data is full)
        if (!cs_ptr || !cs_ptr->is_ready()) {
            if (recv_buffer_.data_len() > 0) {
                continue;
            }
            return RTMP_NEED_READ_MORE;
        }

        if ((cs_ptr->type_id_ >= RTMP_CONTROL_SET_CHUNK_SIZE) && (cs_ptr->type_id_ <= RTMP_CONTROL_SET_PEER_BANDWIDTH)) {
            ret = ctrl_handler_.handle_rtmp_control_message(cs_ptr, false);
            if (ret < RTMP_OK) {
                LOG_I("handle_rtmp_control_message error:%d", ret);
                return ret;
            }
            cs_ptr->reset();
            if (recv_buffer_.data_len() > 0) {
                continue;
            }
            break;
        } else if (cs_ptr->type_id_ == RTMP_COMMAND_MESSAGES_AMF0) {
            std::vector<AMF_ITERM*> amf_vec;
            ret = ctrl_handler_.handle_server_command_message(cs_ptr, amf_vec);
            if (ret < RTMP_OK) {
                for (auto iter : amf_vec) {
                    AMF_ITERM* temp = iter;
                    delete temp;
                }
                LOG_I("handle_server_command_message error:%d", ret);
                return ret;
            }
            for (auto iter : amf_vec) {
                AMF_ITERM* temp = iter;
                delete temp;
            }
            cs_ptr->reset();
            if (recv_buffer_.data_len() > 0) {
                continue;
            }
            break;
        }  else if ((cs_ptr->type_id_ == RTMP_MEDIA_PACKET_VIDEO) || (cs_ptr->type_id_ == RTMP_MEDIA_PACKET_AUDIO)
                || (cs_ptr->type_id_ == RTMP_COMMAND_MESSAGES_META_DATA0) || (cs_ptr->type_id_ == RTMP_COMMAND_MESSAGES_META_DATA3)) {
            auto pkt_ptr = get_media_packet(cs_ptr);
            if (!pkt_ptr || !(pkt_ptr->buffer_ptr_) || pkt_ptr->buffer_ptr_->data_len() == 0) {
                return -1;
            }

            //handle video/audio
            //TODO: send media data to client callback....
            if (msg_cb_) {
                msg_cb_(RTMP_OK, pkt_ptr);
            }

            cs_ptr->reset();
            if (recv_buffer_.data_len() > 0) {
                continue;
            }
            ret = RTMP_NEED_READ_MORE;
        } else {
            LOG_W("rtmp client chunk typeid:%d is not supported.", cs_ptr->type_id_);
        }
    }
    return ret;
}

int RtmpClientSession::rtmp_connect() {
    DataBuffer amf_buffer;

    AMF_Encoder::encode(std::string("connect"), amf_buffer);
    double transid = (double)req_.transaction_id_;
    AMF_Encoder::encode(transid, amf_buffer);

    std::unordered_map<std::string, AMF_ITERM*> event_amf_obj;
    AMF_ITERM* app_item = new AMF_ITERM();
    app_item->set_amf_type(AMF_DATA_TYPE_STRING);
    app_item->desc_str_ = req_.app_;
    event_amf_obj.insert(std::make_pair("app", app_item));
    LOG_I("rtmp connect app:%s", req_.app_.c_str());

    AMF_ITERM* type_item = new AMF_ITERM();
    type_item->set_amf_type(AMF_DATA_TYPE_STRING);
    type_item->desc_str_ = "nonprivate";
    event_amf_obj.insert(std::make_pair("type", type_item));

    AMF_ITERM* ver_item = new AMF_ITERM();
    ver_item->set_amf_type(AMF_DATA_TYPE_STRING);
    ver_item->desc_str_ = "FMS.3.1";
    event_amf_obj.insert(std::make_pair("flashVer", ver_item));

    AMF_ITERM* tcurl_item = new AMF_ITERM();
    tcurl_item->set_amf_type(AMF_DATA_TYPE_STRING);
    tcurl_item->desc_str_ = req_.tcurl_;
    event_amf_obj.insert(std::make_pair("tcUrl", tcurl_item));
    LOG_I("rtmp connect tcurl:%s", req_.tcurl_.c_str());

    AMF_Encoder::encode(event_amf_obj, amf_buffer);

    delete app_item;
    delete type_item;
    delete ver_item;
    delete tcurl_item;

    LOG_I("rtmp connect start chunk_size:%u", chunk_size_);

    uint32_t stream_id = 0;
    int ret = write_data_by_chunk_stream(this, 3, 0, RTMP_COMMAND_MESSAGES_AMF0,
                                    stream_id, get_chunk_size(),
                                    amf_buffer);
    if (ret != RTMP_OK) {
        return ret;
    }

    return ret;
}

int RtmpClientSession::rtmp_createstream() {
    DataBuffer amf_buffer;

    AMF_Encoder::encode(std::string("createStream"), amf_buffer);
    double transid = (double)req_.transaction_id_;
    AMF_Encoder::encode(transid, amf_buffer);
    AMF_Encoder::encode_null(amf_buffer);

    uint32_t stream_id = 0;
    int ret = write_data_by_chunk_stream(this, 3, 0, RTMP_COMMAND_MESSAGES_AMF0,
                                    stream_id, get_chunk_size(),
                                    amf_buffer);
    if (ret != RTMP_OK) {
        return ret;
    }

    return ret;
}

int RtmpClientSession::rtmp_play() {
    DataBuffer amf_buffer;

    AMF_Encoder::encode(std::string("play"), amf_buffer);
    double transid = 0.0;
    AMF_Encoder::encode(transid, amf_buffer);
    AMF_Encoder::encode_null(amf_buffer);
    AMF_Encoder::encode(req_.stream_name_, amf_buffer);

    uint32_t stream_id = 0;
    int ret = write_data_by_chunk_stream(this, 3, 0, RTMP_COMMAND_MESSAGES_AMF0,
                                    stream_id, get_chunk_size(),
                                    amf_buffer);
    if (ret != RTMP_OK) {
        return ret;
    }

    return ret;
}

int RtmpClientSession::rtmp_publish() {
    DataBuffer amf_buffer;

    AMF_Encoder::encode(std::string("publish"), amf_buffer);
    double transid = 0.0;
    AMF_Encoder::encode(transid, amf_buffer);
    AMF_Encoder::encode_null(amf_buffer);
    AMF_Encoder::encode(req_.stream_name_, amf_buffer);
    AMF_Encoder::encode(std::string("live"), amf_buffer);

    uint32_t stream_id = 0;
    int ret = write_data_by_chunk_stream(this, 3, 0, RTMP_COMMAND_MESSAGES_AMF0,
                                    stream_id, get_chunk_size(),
                                    amf_buffer);
    if (ret != RTMP_OK) {
        return ret;
    }

    return ret;
}
}
}

#ifdef __FOR_OVER_H_



#include "HlsWorker.hpp"
#include "logger.hpp"
#include "stringex.hpp"

static HlsWorker* s_worker = nullptr;

/*
void response_error(std::shared_ptr<HttpResponse> response) {
    std::string err_str = "403 Forbidden";
    //StatusForbidden:                    ,
    response->set_status_code(403);
    response->set_status("Forbidden");
    response->write(err_str.c_str(), err_str.length());
    return;
}

void hls_handle(const HttpRequest* request, std::shared_ptr<HttpResponse> response) {
    size_t pos = request->uri_.find(".m3u8");
    if (pos != std::string::npos) {
        std::string m3u8_header;
        std::string key = request->uri_.substr(0, pos);
        if (key[0] == '/') {
            key = key.substr(1);
        }
        LOG_I("http request m3u8 uri:%s, key:%s", request->uri_.c_str(), key.c_str());
        std::shared_ptr<MpegtsHandle> handle_ptr = s_worker->get_mpegts_handle(key);
        if (!handle_ptr) {
            LOG_E("fail to get mpegts handle by key:%s", key.c_str());
            response_error(response);
            return;
        }
        bool ret = handle_ptr->gen_live_m3u8(m3u8_header);
        if (!ret) {
            LOG_I("live m3u8 is not ready");
            response_error(response);
            return;
        }
        LOG_I("hls response m3u8_header:%s", m3u8_header.c_str());

        response->add_header("Access-Control-Allow-Origin", "*");
        response->add_header("Cache-Control", "no-cache");
        response->add_header("Content-Type", "application/x-mpegURL");
        response->write(m3u8_header.c_str(), m3u8_header.size());
    } else {
        pos = request->uri_.find(".ts");
        if (pos == std::string::npos) {
            LOG_E("http request error uri:%s", request->uri_.c_str());
            response_error(response);
            return;
        }
        std::string key = request->uri_.substr(0, pos);
        std::string handle_key;
        std::vector<std::string> output_vec;
        LOG_I("http request ts file uri:%s, key:%s", request->uri_.c_str(), key.c_str());

        string_split(key, "/", output_vec);
        if (output_vec.size() >= 2) {
            if (output_vec[0].empty() && output_vec.size() >= 2) {
                handle_key = output_vec[1];
                handle_key += "/";
                handle_key += output_vec[2];
            } else {
                handle_key = output_vec[0];
                handle_key += "/";
                handle_key += output_vec[1];
            }
        } else {
            handle_key = key;
        }
        std::shared_ptr<MpegtsHandle> handle_ptr = s_worker->get_mpegts_handle(handle_key);
        if (!handle_ptr) {
            LOG_E("fail to get mpegts handle by key:%s", handle_key.c_str());
            response_error(response);
            return;
        }
        std::shared_ptr<TsItemInfo> ts_item = handle_ptr->get_mpegts_item(key);
        if (!ts_item) {
            LOG_E("fail to get mpegts file item by key:%s", key.c_str());
            response_error(response);
            return;
        }
        LOG_I("get http mpegts filename:%s, file key:%s, data len:%lu",
                ts_item->ts_filename.c_str(), ts_item->ts_key.c_str(),
                ts_item->ts_buffer.data_len());
		response->add_header("Access-Control-Allow-Origin", "*");
		response->add_header("Content-Type", "video/mp2ts");
        response->write(ts_item->ts_buffer.data(), ts_item->ts_buffer.data_len());
    }

}
*/
HlsWorker::HlsWorker(boost::asio::io_context& io_context):TimerInterface(io_context, 5000)
                        , io_context_(io_context)
{
    run();
    start_timer();
}

HlsWorker::~HlsWorker()
{
    stop();
    stop_timer();
}

void HlsWorker::run() {
    if (run_flag_) {
        return;
    }
    run_flag_ = true;
    //server_.add_get_handle("/", hls_handle);
    s_worker = this;
    run_thread_ptr_ = std::make_shared<std::thread>(&HlsWorker::on_work, this);
}

void HlsWorker::stop() {
    if (!run_flag_) {
        return;
    }
    run_flag_ = false;
    run_thread_ptr_->join();
}

void HlsWorker::insert_packet(MediaPkt::Ptr pkt_ptr) {
    io_context_.post(std::bind(&HlsWorker::on_handle_packet, this, pkt_ptr));
    return;
}

void HlsWorker::on_handle_packet(MediaPkt::Ptr pkt_ptr) {
    if (!pkt_ptr) {
        return;
    }
    
    std::shared_ptr<MpegtsHandle> handle = get_mpegts_handle(pkt_ptr);
    if (!handle) {
        LOG_E("get mpegts handle error, app:%s, streamname:%s, key:%s",
            pkt_ptr->app_.c_str(), pkt_ptr->streamname_.c_str(), pkt_ptr->key_.c_str());
        return;
    }
    handle->handle_media_packet(pkt_ptr);
    return;
}

std::shared_ptr<MpegtsHandle> HlsWorker::get_mpegts_handle(MediaPkt::Ptr pkt_ptr) {
    auto iter = mpegts_handles_.find(pkt_ptr->key_);
    if (iter != mpegts_handles_.end()) {
        return iter->second;
    }
    std::shared_ptr<MpegtsHandle> handle_ptr = std::make_shared<MpegtsHandle>(pkt_ptr->app_,
                                                                            pkt_ptr->streamname_,
                                                                            path_,
                                                                            rec_enable_);
    mpegts_handles_[pkt_ptr->key_] = handle_ptr;

    return handle_ptr;
}

std::shared_ptr<MpegtsHandle> HlsWorker::get_mpegts_handle(const std::string& key) {
    std::shared_ptr<MpegtsHandle> handle_ptr;
    auto iter = mpegts_handles_.find(key);
    if (iter == mpegts_handles_.end()) {
        return handle_ptr;
    }
    handle_ptr = iter->second;

    return handle_ptr;
}

void HlsWorker::on_work() {
    LOG_I("http hls is running...");
    io_context_.run();
}

void HlsWorker::on_timer() {
    check_timeout();
}

void HlsWorker::check_timeout() {
    for (auto iter = mpegts_handles_.begin();
        iter != mpegts_handles_.end();
        ) {
        if (iter->second->is_alive()) {
            iter++;
            continue;
        }
        LOG_I("mpegts handle is timeout, key:%s", iter->first.c_str());
        iter->second->flush();
        iter = mpegts_handles_.erase(iter);
    }
}
    

#endif

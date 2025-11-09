#include "suuqe/decoder.h"

#include <iostream>
#include <memory>
#include <vector>

#include <stdint.h>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}

namespace suuqe {

struct Decoder::Impl {
    std::string path;
    Impl(const std::string& p) : path(p) {}
};

Decoder::Decoder(const std::string& path) {
    impl_ = new Impl(path);
}

Decoder::~Decoder() {
    delete impl_;
}

bool Decoder::run(FrameCallback callback, void* context) {
    if (!impl_) return false;

    AVFormatContext* fmt_ctx = nullptr;
    if (avformat_open_input(&fmt_ctx, impl_->path.c_str(), nullptr, nullptr) < 0) {
        std::cerr << "Failed to open input: " << impl_->path << std::endl;
        return false;
    }

    if (avformat_find_stream_info(fmt_ctx, nullptr) < 0) {
        std::cerr << "Failed to find stream info" << std::endl;
        avformat_close_input(&fmt_ctx);
        return false;
    }

    int video_stream_index = -1;
    for (unsigned i = 0; i < fmt_ctx->nb_streams; ++i) {
        if (fmt_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) {
            video_stream_index = i;
            break;
        }
    }
    if (video_stream_index < 0) {
        std::cerr << "No video stream found" << std::endl;
        avformat_close_input(&fmt_ctx);
        return false;
    }

    AVCodecParameters* codecpar = fmt_ctx->streams[video_stream_index]->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codecpar->codec_id);
    if (!decoder) {
        std::cerr << "Unsupported codec" << std::endl;
        avformat_close_input(&fmt_ctx);
        return false;
    }

    AVCodecContext* dec_ctx = avcodec_alloc_context3(decoder);
    if (!dec_ctx) {
        std::cerr << "Failed to alloc codec context" << std::endl;
        avformat_close_input(&fmt_ctx);
        return false;
    }

    if (avcodec_parameters_to_context(dec_ctx, codecpar) < 0) {
        std::cerr << "Failed to copy codec params" << std::endl;
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&fmt_ctx);
        return false;
    }

    if (avcodec_open2(dec_ctx, decoder, nullptr) < 0) {
        std::cerr << "Failed to open codec" << std::endl;
        avcodec_free_context(&dec_ctx);
        avformat_close_input(&fmt_ctx);
        return false;
    }

    SwsContext* sws_ctx = sws_getContext(
        dec_ctx->width, dec_ctx->height, dec_ctx->pix_fmt,
        dec_ctx->width, dec_ctx->height, AV_PIX_FMT_RGB24,
        SWS_BILINEAR, nullptr, nullptr, nullptr);

    AVPacket* pkt = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    AVFrame* frame_rgb = av_frame_alloc();

    int rgb_buf_size = av_image_get_buffer_size(AV_PIX_FMT_RGB24, dec_ctx->width, dec_ctx->height, 1);
    std::vector<uint8_t> rgb_buf(rgb_buf_size);
    av_image_fill_arrays(frame_rgb->data, frame_rgb->linesize, rgb_buf.data(), AV_PIX_FMT_RGB24, dec_ctx->width, dec_ctx->height, 1);

    bool keep_running = true;

    // Read packets
    while (keep_running && av_read_frame(fmt_ctx, pkt) >= 0) {
        if (pkt->stream_index == video_stream_index) {
            if (avcodec_send_packet(dec_ctx, pkt) < 0) {
                // skip packet on error
            }

            while (keep_running && avcodec_receive_frame(dec_ctx, frame) == 0) {
                // convert to RGB24
                sws_scale(sws_ctx, frame->data, frame->linesize, 0, dec_ctx->height, frame_rgb->data, frame_rgb->linesize);

                Frame out;
                out.width = dec_ctx->width;
                out.height = dec_ctx->height;
                out.linesize = frame_rgb->linesize[0];
                out.is_keyframe = (frame->flags & AV_FRAME_FLAG_KEY) != 0;
                out.pts = frame->best_effort_timestamp;

                // copy data so the callee can use it during callback
                out.data.resize(rgb_buf_size);
                memcpy(out.data.data(), rgb_buf.data(), rgb_buf_size);

                // call callback
                if (!callback(context, &out)) {
                    keep_running = false;
                    break;
                }
            }
        }
        av_packet_unref(pkt);
    }

    // flush decoder
    avcodec_send_packet(dec_ctx, nullptr);
    while (keep_running && avcodec_receive_frame(dec_ctx, frame) == 0) {
        sws_scale(sws_ctx, frame->data, frame->linesize, 0, dec_ctx->height, frame_rgb->data, frame_rgb->linesize);

        Frame out;
        out.width = dec_ctx->width;
        out.height = dec_ctx->height;
        out.linesize = frame_rgb->linesize[0];
    out.is_keyframe = (frame->flags & AV_FRAME_FLAG_KEY) != 0;
        out.pts = frame->best_effort_timestamp;
        out.data.resize(rgb_buf_size);
        memcpy(out.data.data(), rgb_buf.data(), rgb_buf_size);

        if (!callback(context, &out)) {
            keep_running = false;
            break;
        }
    }

    av_frame_free(&frame);
    av_frame_free(&frame_rgb);
    av_packet_free(&pkt);
    sws_freeContext(sws_ctx);
    avcodec_free_context(&dec_ctx);
    avformat_close_input(&fmt_ctx);

    return keep_running;
}

} // namespace suuqe

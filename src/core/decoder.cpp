#include "decoder.hpp"

#include "logging.hpp"
#include "types.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/mathematics.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

namespace cadence {

namespace {
std::string avError(int code) {
    char buf[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(code, buf, sizeof buf);
    return buf;
}
} // namespace

struct Decoder::Impl {
    AVFormatContext* fmt = nullptr;
    AVCodecContext* ctx = nullptr;
    SwrContext* swr = nullptr;
    AVPacket* pkt = nullptr;
    AVFrame* frame = nullptr;
    int stream = -1;
    AVRational timeBase{1, 1};
    std::int64_t durationFrames = 0;
    std::string lastError;
    EngineError lastErrorCode = EngineError::None;
    bool eof = false;
    bool needSkipCalc = false;
    bool network = false;
    std::atomic<std::int64_t> deadlineTicks{0};
    // Applies to every open/read, local files included: a hung network share or FUSE mount
    // must not block the decode thread forever.
    static constexpr auto kIoTimeout = std::chrono::seconds(15);
    std::int64_t seekTarget = 0;
    std::int64_t skipRemaining = 0;
    int eagainRetries = 0;

    static int interruptCallback(void* opaque) {
        auto* self = static_cast<Impl*>(opaque);
        if (!self)
            return 0;
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        return now >= self->deadlineTicks.load(std::memory_order_relaxed) ? 1 : 0;
    }

    void touch() {
        const auto deadline = std::chrono::steady_clock::now() + kIoTimeout;
        deadlineTicks.store(deadline.time_since_epoch().count(), std::memory_order_relaxed);
    }

    ~Impl() {
        av_frame_free(&frame);
        av_packet_free(&pkt);
        swr_free(&swr);
        avcodec_free_context(&ctx);
        avformat_close_input(&fmt);
    }

    bool initSwr() {
        AVChannelLayout out{};
        av_channel_layout_default(&out, kChannels);
        swr_free(&swr);
        const int r = swr_alloc_set_opts2(&swr, &out, AV_SAMPLE_FMT_FLT, kSampleRate, &ctx->ch_layout,
                                          ctx->sample_fmt, ctx->sample_rate, 0, nullptr);
        av_channel_layout_uninit(&out);
        return r >= 0 && swr && swr_init(swr) >= 0;
    }

    void convert(std::vector<float>& out, const AVFrame* f) {
        const int maxOut = swr_get_out_samples(swr, f ? f->nb_samples : 0);
        if (maxOut <= 0)
            return;
        const std::size_t old = out.size();
        out.resize(old + static_cast<std::size_t>(maxOut) * kChannels);
        auto* dst = reinterpret_cast<std::uint8_t*>(out.data() + old);
        const std::uint8_t* packedPtr{nullptr};
        std::vector<const std::uint8_t*> planarPtrs;
        const std::uint8_t** inPtrs = nullptr;
        if (f) {
            if (av_sample_fmt_is_planar(static_cast<AVSampleFormat>(f->format))) {
                const int channels = std::max(1, f->ch_layout.nb_channels);
                planarPtrs.resize(static_cast<std::size_t>(channels), nullptr);
                for (int i = 0; i < channels && f->extended_data; ++i)
                    planarPtrs[static_cast<std::size_t>(i)] = f->extended_data[i];
                inPtrs = planarPtrs.data();
            } else {
                packedPtr = f->data[0];
                inPtrs = &packedPtr;
            }
        }
        const int n = swr_convert(swr, &dst, maxOut, inPtrs, f ? f->nb_samples : 0);
        if (n < 0) {
            logf(LogLevel::Warning, "swresample failed: {}", avError(n));
            out.resize(old);
            return;
        }
        out.resize(old + static_cast<std::size_t>(n) * kChannels);
    }

    void drainFrames(std::vector<float>& out) {
        for (;;) {
            const int r = avcodec_receive_frame(ctx, frame);
            if (r < 0)
                return;
            if (needSkipCalc) {
                needSkipCalc = false;
                const auto pts = frame->pts != AV_NOPTS_VALUE ? frame->pts : frame->best_effort_timestamp;
                if (pts != AV_NOPTS_VALUE) {
                    const auto startFrame = av_rescale_q(pts, timeBase, AVRational{1, kSampleRate});
                    skipRemaining = std::max<std::int64_t>(0, seekTarget - startFrame);
                } else {
                    skipRemaining = 0;
                }
            }
            convert(out, frame);
            av_frame_unref(frame);
        }
    }
};

Decoder::Decoder(std::unique_ptr<Impl> impl) : d_(std::move(impl)) {}
Decoder::~Decoder() = default;

std::expected<std::unique_ptr<Decoder>, DecodeFailure> Decoder::open(const std::string& path) {
    auto impl = std::make_unique<Impl>();

    AVDictionary* opts = nullptr;
    // Only Cadence's own stream URLs may use the network; local files stay on file/pipe so a
    // malicious playlist entry can never turn a local open into an HTTP request.
    const bool network = path.starts_with("http://") || path.starts_with("https://");
    impl->network = network;
    av_dict_set(&opts, "protocol_whitelist", network ? "file,pipe,http,https,tcp,tls,crypto" : "file,pipe",
                0);
    if (network) {
        av_dict_set(&opts, "reconnect", "1", 0);
        av_dict_set(&opts, "reconnect_streamed", "1", 0);
        av_dict_set(&opts, "reconnect_delay_max", "5", 0);
        const std::string userAgent(kUserAgent);
        av_dict_set(&opts, "user_agent", userAgent.c_str(), 0);
    }
    // Deadline applies to local opens too, so a stalled mount cannot block the decoder.
    impl->touch();
    // The interrupt callback must be installed before avformat_open_input: DNS and connect
    // can block inside the protocol layer as well.
    impl->fmt = avformat_alloc_context();
    if (!impl->fmt) {
        av_dict_free(&opts);
        return std::unexpected(DecodeFailure{EngineError::DecodeOpen, "out of memory"});
    }
    impl->fmt->interrupt_callback.callback = &Impl::interruptCallback;
    impl->fmt->interrupt_callback.opaque = impl.get();
    int r = avformat_open_input(&impl->fmt, path.c_str(), nullptr, &opts);
    av_dict_free(&opts);
    if (r < 0)
        return std::unexpected(DecodeFailure{EngineError::DecodeOpen, avError(r)});
    impl->touch();
    r = avformat_find_stream_info(impl->fmt, nullptr);
    if (r < 0)
        return std::unexpected(DecodeFailure{EngineError::DecodeStreamInfo, avError(r)});
    impl->touch();

    const AVCodec* codec = nullptr;
    impl->stream = av_find_best_stream(impl->fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
    if (impl->stream < 0 || !codec)
        return std::unexpected(DecodeFailure{EngineError::NoAudioStream, {}});

    AVStream* st = impl->fmt->streams[impl->stream];
    impl->timeBase = st->time_base;
    impl->ctx = avcodec_alloc_context3(codec);
    if (!impl->ctx)
        return std::unexpected(DecodeFailure{EngineError::CodecInit, "out of memory"});
    r = avcodec_parameters_to_context(impl->ctx, st->codecpar);
    if (r < 0)
        return std::unexpected(DecodeFailure{EngineError::CodecInit, avError(r)});
    impl->ctx->pkt_timebase = st->time_base;
    r = avcodec_open2(impl->ctx, codec, nullptr);
    if (r < 0)
        return std::unexpected(DecodeFailure{EngineError::CodecInit, avError(r)});
    if (impl->ctx->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC)
        av_channel_layout_default(&impl->ctx->ch_layout, std::max(impl->ctx->ch_layout.nb_channels, 1));
    if (!impl->initSwr())
        return std::unexpected(DecodeFailure{EngineError::ResamplerInit, {}});

    impl->pkt = av_packet_alloc();
    impl->frame = av_frame_alloc();
    if (!impl->pkt || !impl->frame)
        return std::unexpected(DecodeFailure{EngineError::CodecInit, "out of memory"});

    std::int64_t micros = impl->fmt->duration;
    if (micros == AV_NOPTS_VALUE && st->duration != AV_NOPTS_VALUE)
        micros = av_rescale_q(st->duration, st->time_base, AVRational{1, AV_TIME_BASE});
    impl->durationFrames = micros > 0 ? av_rescale(micros, kSampleRate, AV_TIME_BASE) : 0;

    return std::unique_ptr<Decoder>(new Decoder(std::move(impl)));
}

std::int64_t Decoder::durationFrames() const noexcept {
    return d_->durationFrames;
}

const std::string& Decoder::lastError() const noexcept {
    return d_->lastError;
}

EngineError Decoder::lastErrorCode() const noexcept {
    return d_->lastErrorCode;
}

bool Decoder::seek(std::int64_t frame) {
    frame = std::max<std::int64_t>(frame, 0);
    const auto ts = av_rescale(frame, AV_TIME_BASE, kSampleRate);
    d_->touch();
    if (av_seek_frame(d_->fmt, -1, ts, AVSEEK_FLAG_BACKWARD) < 0) {
        logf(LogLevel::Warning, "seek failed for target {} frames", frame);
        return false;
    }
    d_->touch();
    avcodec_flush_buffers(d_->ctx);
    swr_close(d_->swr);
    if (swr_init(d_->swr) < 0) {
        logf(LogLevel::Error, "could not reinitialise resampler after seek");
        return false;
    }
    d_->eof = false;
    d_->needSkipCalc = frame > 0;
    d_->seekTarget = frame;
    d_->skipRemaining = 0;
    return true;
}

Decoder::Status Decoder::readInto(std::vector<float>& out) {
    if (d_->eof)
        return Status::Eof;
    const std::size_t startSize = out.size();

    for (;;) {
        const int r = av_read_frame(d_->fmt, d_->pkt);
        if (r == AVERROR(EAGAIN)) {
            // Never spin: give the demuxer a moment, but stop after a bounded number of tries.
            if (++d_->eagainRetries > 50) {
                d_->lastErrorCode = EngineError::DemuxerStall;
                d_->lastError = "av_read_frame: repeated EAGAIN";
                log(LogLevel::Error, d_->lastError);
                d_->eof = true;
                return Status::Error;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        d_->eagainRetries = 0;
        if (r >= 0)
            d_->touch();
        if (r < 0) { // EOF (or a real read error): drain codec + resampler
            avcodec_send_packet(d_->ctx, nullptr);
            d_->drainFrames(out);
            d_->convert(out, nullptr);
            d_->eof = true;
            if (r != AVERROR_EOF) {
                d_->lastErrorCode = EngineError::ReadError;
                d_->lastError = "av_read_frame: " + avError(r);
                log(LogLevel::Error, d_->lastError);
                return Status::Error;
            }
            break;
        }
        if (d_->pkt->stream_index == d_->stream) {
            int sent = avcodec_send_packet(d_->ctx, d_->pkt);
            if (sent == AVERROR(EAGAIN)) {
                // The decoder still holds output; drain it and retry the same packet once.
                d_->drainFrames(out);
                sent = avcodec_send_packet(d_->ctx, d_->pkt);
            }
            if (sent >= 0)
                d_->drainFrames(out);
            else
                logf(LogLevel::Warning, "decoder rejected packet: {}", avError(sent));
            av_packet_unref(d_->pkt);
            if (out.size() > startSize)
                break;
        } else {
            av_packet_unref(d_->pkt);
        }
    }

    // discard pre-roll after a seek
    if (d_->skipRemaining > 0 && out.size() > startSize) {
        const auto have = static_cast<std::int64_t>((out.size() - startSize) / kChannels);
        const auto drop = std::min(have, d_->skipRemaining);
        out.erase(out.begin() + static_cast<std::ptrdiff_t>(startSize),
                  out.begin() +
                      static_cast<std::ptrdiff_t>(startSize + static_cast<std::size_t>(drop) * kChannels));
        d_->skipRemaining -= drop;
    }
    return (out.size() > startSize || !d_->eof) ? Status::Ok : Status::Eof;
}

} // namespace cadence

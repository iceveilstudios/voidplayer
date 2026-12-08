#include "void_ffmpeg_decoder.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/mathematics.h>
#include <libavutil/mem.h>
#include <libavutil/samplefmt.h>
#include <libswresample/swresample.h>
}

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <mutex>

constexpr int OUTPUT_RATE = 48000;
constexpr int OUTPUT_CHANNELS = 2;

struct ve_ffmpeg_source {
    ma_data_source_base base{};
    std::mutex mutex;
    bool source_initialized = false;
    AVFormatContext* format = nullptr;
    AVCodecContext* codec = nullptr;
    SwrContext* resampler = nullptr;
    AVPacket* packet = nullptr;
    AVFrame* frame = nullptr;
    AVStream* stream = nullptr;
    int stream_index = -1;
    bool sent_eof = false;
    bool decoder_eof = false;
    bool resampler_flushed = false;
    float* output = nullptr;
    int output_capacity = 0;
    int output_frames = 0;
    int output_offset = 0;
    ma_uint64 cursor = 0;
    ma_uint64 length = 0;
    ma_uint64 discard_until = 0;
    char error[256]{};
};

namespace {
void set_error(ve_ffmpeg_source* s, const char* message, int code = 0)
{
    if (code == 0) {
        std::snprintf(s->error, sizeof(s->error), "%s", message ? message : "FFmpeg error");
        return;
    }
    char detail[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(code, detail, sizeof(detail));
    std::snprintf(s->error, sizeof(s->error), "%s: %s", message ? message : "FFmpeg error", detail);
}

void release(ve_ffmpeg_source* s)
{
    if (!s) return;
    if (s->source_initialized) {
        ma_data_source_uninit(reinterpret_cast<ma_data_source*>(&s->base));
    }
    av_freep(&s->output);
    av_packet_free(&s->packet);
    av_frame_free(&s->frame);
    swr_free(&s->resampler);
    avcodec_free_context(&s->codec);
    avformat_close_input(&s->format);
    delete s;
}

bool reserve_output(ve_ffmpeg_source* s, int frames)
{
    if (frames <= s->output_capacity) return true;
    if (frames <= 0 || frames > std::numeric_limits<int>::max() / (OUTPUT_CHANNELS * static_cast<int>(sizeof(float)))) return false;
    const size_t bytes = static_cast<size_t>(frames) * OUTPUT_CHANNELS * sizeof(float);
    void* memory = av_realloc(s->output, bytes);
    if (!memory) return false;
    s->output = static_cast<float*>(memory);
    s->output_capacity = frames;
    return true;
}

bool decode_more(ve_ffmpeg_source* s)
{
    s->output_frames = 0;
    s->output_offset = 0;

    while (!s->decoder_eof) {
        int result = avcodec_receive_frame(s->codec, s->frame);
        if (result == 0) {
            const int capacity = swr_get_out_samples(s->resampler, s->frame->nb_samples);
            if (!reserve_output(s, capacity)) {
                set_error(s, "Could not allocate the decoded audio buffer");
                av_frame_unref(s->frame);
                return false;
            }

            uint8_t* planes[] = { reinterpret_cast<uint8_t*>(s->output) };
            const int converted = swr_convert(
                s->resampler, planes, capacity,
                const_cast<const uint8_t**>(s->frame->extended_data),
                s->frame->nb_samples
            );
            if (converted < 0) {
                set_error(s, "Could not convert decoded audio", converted);
                av_frame_unref(s->frame);
                return false;
            }

            if (converted > 0) {
                int skip = 0;
                if (s->frame->best_effort_timestamp != AV_NOPTS_VALUE) {
                    int64_t frame_timestamp = s->frame->best_effort_timestamp;
                    if (s->stream->start_time != AV_NOPTS_VALUE) {
                        frame_timestamp -= s->stream->start_time;
                    }
                    const int64_t start = av_rescale_q(
                        frame_timestamp,
                        s->stream->time_base,
                        AVRational{1, OUTPUT_RATE}
                    );
                    if (start >= 0 && static_cast<ma_uint64>(start) < s->discard_until) {
                        skip = static_cast<int>(std::min<ma_uint64>(
                            s->discard_until - static_cast<ma_uint64>(start),
                            static_cast<ma_uint64>(converted)
                        ));
                    }
                }
                s->output_offset = skip;
                s->output_frames = converted;
                av_frame_unref(s->frame);
                if (skip < converted) return true;
            } else {
                av_frame_unref(s->frame);
            }
            continue;
        }

        if (result == AVERROR_EOF) {
            s->decoder_eof = true;
            break;
        }
        if (result != AVERROR(EAGAIN)) {
            set_error(s, "FFmpeg decoder failed", result);
            s->decoder_eof = true;
            break;
        }

        if (s->sent_eof) {
            s->decoder_eof = true;
            break;
        }

        bool submitted = false;
        while (!submitted) {
            result = av_read_frame(s->format, s->packet);
            if (result < 0) {
                s->sent_eof = true;
                result = avcodec_send_packet(s->codec, nullptr);
                if (result < 0 && result != AVERROR_EOF) {
                    set_error(s, "Could not flush FFmpeg decoder", result);
                    s->decoder_eof = true;
                }
                submitted = true;
            } else if (s->packet->stream_index == s->stream_index) {
                result = avcodec_send_packet(s->codec, s->packet);
                if (result < 0 && result != AVERROR(EAGAIN)) {
                    set_error(s, "Could not submit audio packet", result);
                    s->decoder_eof = true;
                }
                submitted = true;
            }
            av_packet_unref(s->packet);
        }
    }

    if (s->decoder_eof && !s->resampler_flushed) {
        s->resampler_flushed = true;
        const int capacity = swr_get_out_samples(s->resampler, 0);
        if (capacity > 0 && reserve_output(s, capacity)) {
            uint8_t* planes[] = { reinterpret_cast<uint8_t*>(s->output) };
            const int converted = swr_convert(s->resampler, planes, capacity, nullptr, 0);
            if (converted > 0) {
                s->output_frames = converted;
                s->output_offset = 0;
                return true;
            }
        }
    }
    return false;
}

ma_result read_frames(ma_data_source* data, void* out, ma_uint64 count, ma_uint64* read)
{
    auto* s = reinterpret_cast<ve_ffmpeg_source*>(data);
    if (read) *read = 0;
    if (!s) return MA_INVALID_ARGS;
    std::lock_guard<std::mutex> lock(s->mutex);
    auto* destination = static_cast<float*>(out);
    ma_uint64 total = 0;

    while (total < count) {
        if (s->output_offset >= s->output_frames && !decode_more(s)) break;
        const int available = s->output_frames - s->output_offset;
        const int take = static_cast<int>(std::min<ma_uint64>(count - total, static_cast<ma_uint64>(available)));
        const float* current = s->output + static_cast<size_t>(s->output_offset) * OUTPUT_CHANNELS;
        if (destination) {
            std::memcpy(
                destination + static_cast<size_t>(total) * OUTPUT_CHANNELS,
                current,
                static_cast<size_t>(take) * OUTPUT_CHANNELS * sizeof(float)
            );
        }
        s->output_offset += take;
        s->cursor += static_cast<ma_uint64>(take);
        total += static_cast<ma_uint64>(take);
    }

    if (read) *read = total;
    return total == 0 ? MA_AT_END : MA_SUCCESS;
}

ma_result seek_frames(ma_data_source* data, ma_uint64 index)
{
    auto* s = reinterpret_cast<ve_ffmpeg_source*>(data);
    if (!s || index > static_cast<ma_uint64>(std::numeric_limits<int64_t>::max())) return MA_INVALID_ARGS;
    std::lock_guard<std::mutex> lock(s->mutex);
    int64_t timestamp = av_rescale_q(static_cast<int64_t>(index), AVRational{1, OUTPUT_RATE}, s->stream->time_base);
    if (s->stream->start_time != AV_NOPTS_VALUE) timestamp += s->stream->start_time;

    const int result = av_seek_frame(s->format, s->stream_index, timestamp, AVSEEK_FLAG_BACKWARD);
    if (result < 0) {
        set_error(s, "Could not seek in audio file", result);
        return MA_ERROR;
    }

    avcodec_flush_buffers(s->codec);
    av_packet_unref(s->packet);
    av_frame_unref(s->frame);
    swr_close(s->resampler);
    if (swr_init(s->resampler) < 0) return MA_ERROR;

    s->sent_eof = false;
    s->decoder_eof = false;
    s->resampler_flushed = false;
    s->output_frames = 0;
    s->output_offset = 0;
    s->cursor = index;
    s->discard_until = index;
    return MA_SUCCESS;
}

ma_result get_format(ma_data_source*, ma_format* format, ma_uint32* channels, ma_uint32* rate, ma_channel* map, size_t capacity)
{
    if (format) *format = ma_format_f32;
    if (channels) *channels = OUTPUT_CHANNELS;
    if (rate) *rate = OUTPUT_RATE;
    if (map) {
        if (capacity < OUTPUT_CHANNELS) return MA_INVALID_ARGS;
        map[0] = MA_CHANNEL_FRONT_LEFT;
        map[1] = MA_CHANNEL_FRONT_RIGHT;
    }
    return MA_SUCCESS;
}

ma_result get_cursor(ma_data_source* data, ma_uint64* cursor)
{
    auto* s = reinterpret_cast<ve_ffmpeg_source*>(data);
    if (!s || !cursor) return MA_INVALID_ARGS;
    std::lock_guard<std::mutex> lock(s->mutex);
    *cursor = s->cursor;
    return MA_SUCCESS;
}

ma_result get_length(ma_data_source* data, ma_uint64* length)
{
    auto* s = reinterpret_cast<ve_ffmpeg_source*>(data);
    if (!s || !length) return MA_INVALID_ARGS;
    *length = s->length;
    return s->length ? MA_SUCCESS : MA_NOT_IMPLEMENTED;
}

const ma_data_source_vtable vtable = {
    read_frames, seek_frames, get_format, get_cursor, get_length, nullptr, 0
};
} // namespace

extern "C" ve_ffmpeg_source* ve_ffmpeg_open(const char* path, char* error, size_t error_capacity)
{
    if (!path || !path[0]) return nullptr;
    auto* s = new (std::nothrow) ve_ffmpeg_source();
    if (!s) return nullptr;

    int result = avformat_open_input(&s->format, path, nullptr, nullptr);
    if (result < 0) { set_error(s, "FFmpeg could not open this file", result); goto fail; }
    result = avformat_find_stream_info(s->format, nullptr);
    if (result < 0) { set_error(s, "FFmpeg could not read media information", result); goto fail; }

    s->stream_index = av_find_best_stream(s->format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (s->stream_index < 0) { set_error(s, "No audio stream was found", s->stream_index); goto fail; }
    s->stream = s->format->streams[s->stream_index];

    {
        const AVCodec* decoder = avcodec_find_decoder(s->stream->codecpar->codec_id);
        if (!decoder) { set_error(s, "No decoder is available for this audio codec"); goto fail; }
        s->codec = avcodec_alloc_context3(decoder);
        if (!s->codec) { set_error(s, "Could not allocate FFmpeg codec context"); goto fail; }
        result = avcodec_parameters_to_context(s->codec, s->stream->codecpar);
        if (result < 0) { set_error(s, "Could not read audio codec parameters", result); goto fail; }
        result = avcodec_open2(s->codec, decoder, nullptr);
        if (result < 0) { set_error(s, "Could not initialize audio decoder", result); goto fail; }
    }

    {
        AVChannelLayout output_layout;
        AVChannelLayout fallback_layout;
        av_channel_layout_default(&output_layout, OUTPUT_CHANNELS);
        const AVChannelLayout* input_layout = &s->codec->ch_layout;
        bool owns_fallback = false;
        if (s->codec->ch_layout.nb_channels == 0) {
            av_channel_layout_default(&fallback_layout, OUTPUT_CHANNELS);
            input_layout = &fallback_layout;
            owns_fallback = true;
        }
        result = swr_alloc_set_opts2(
            &s->resampler, &output_layout, AV_SAMPLE_FMT_FLT, OUTPUT_RATE,
            input_layout, s->codec->sample_fmt, s->codec->sample_rate, 0, nullptr
        );
        av_channel_layout_uninit(&output_layout);
        if (owns_fallback) av_channel_layout_uninit(&fallback_layout);
        if (result < 0 || !s->resampler) { set_error(s, "Could not configure audio resampler", result); goto fail; }
        result = swr_init(s->resampler);
        if (result < 0) { set_error(s, "Could not initialize audio resampler", result); goto fail; }
    }

    s->packet = av_packet_alloc();
    s->frame = av_frame_alloc();
    if (!s->packet || !s->frame) { set_error(s, "Could not allocate FFmpeg packet buffers"); goto fail; }

    if (s->stream->duration != AV_NOPTS_VALUE && s->stream->duration > 0) {
        s->length = static_cast<ma_uint64>(av_rescale_q(s->stream->duration, s->stream->time_base, AVRational{1, OUTPUT_RATE}));
    } else if (s->format->duration != AV_NOPTS_VALUE && s->format->duration > 0) {
        s->length = static_cast<ma_uint64>(av_rescale(s->format->duration, OUTPUT_RATE, AV_TIME_BASE));
    }

    {
        ma_data_source_config config = ma_data_source_config_init();
        config.vtable = &vtable;
        result = ma_data_source_init(&config, reinterpret_cast<ma_data_source*>(&s->base));
        if (result != MA_SUCCESS) { set_error(s, "Could not initialize miniaudio data source", result); goto fail; }
        s->source_initialized = true;
    }
    return s;

fail:
    if (error && error_capacity) std::snprintf(error, error_capacity, "%s", s->error[0] ? s->error : "FFmpeg decoder initialization failed");
    release(s);
    return nullptr;
}

extern "C" ma_data_source* ve_ffmpeg_data_source(ve_ffmpeg_source* source)
{
    return source ? reinterpret_cast<ma_data_source*>(&source->base) : nullptr;
}

extern "C" void ve_ffmpeg_close(ve_ffmpeg_source* source)
{
    if (source) release(source);
}

#include "void_media.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/pixfmt.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>
#include <vector>

namespace {

std::string lower_key(const char* raw)
{
    std::string key = raw ? raw : "";
    std::transform(key.begin(), key.end(), key.begin(),
        [](unsigned char value) { return static_cast<char>(std::tolower(value)); });
    return key;
}

void read_tags(
    AVDictionary* dictionary,
    std::string& title,
    std::string& artist,
    std::string& album
)
{
    const AVDictionaryEntry* entry = nullptr;
    while ((entry = av_dict_get(dictionary, "", entry, AV_DICT_IGNORE_SUFFIX))) {
        if (!entry->key || !entry->value) continue;

        const std::string key = lower_key(entry->key);
        const std::string value(entry->value);
        if (value.empty()) continue;

        if (title.empty() && (key == "title" || key == "©nam")) {
            title = value;
        } else if (artist.empty() &&
                   (key == "artist" || key == "album_artist" ||
                    key == "album artist" || key == "performer" ||
                    key == "©art" || key == "aart")) {
            artist = value;
        } else if (album.empty() && (key == "album" || key == "©alb")) {
            album = value;
        }
    }
}

int read_metadata_impl(
    const std::string& path,
    std::string& title,
    std::string& artist,
    std::string& album
)
{
    AVFormatContext* format = nullptr;
    if (avformat_open_input(&format, path.c_str(), nullptr, nullptr) < 0) {
        return -1;
    }

    avformat_find_stream_info(format, nullptr);
    read_tags(format->metadata, title, artist, album);

    for (unsigned int index = 0; index < format->nb_streams; ++index) {
        if (title.empty() || artist.empty() || album.empty()) {
            read_tags(format->streams[index]->metadata, title, artist, album);
        }
        if (!title.empty() && !artist.empty() && !album.empty()) break;
    }

    avformat_close_input(&format);
    return 0;
}

bool decode_cover_impl(
    const std::string& path,
    std::vector<std::uint8_t>& rgba,
    int& width,
    int& height
)
{
    AVFormatContext* format = nullptr;
    AVCodecContext* decoder = nullptr;
    AVFrame* frame = nullptr;
    SwsContext* scaler = nullptr;
    bool success = false;

    if (avformat_open_input(&format, path.c_str(), nullptr, nullptr) < 0) {
        return false;
    }

    avformat_find_stream_info(format, nullptr);

    AVStream* cover_stream = nullptr;
    for (unsigned int index = 0; index < format->nb_streams; ++index) {
        AVStream* stream = format->streams[index];
        if ((stream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0 &&
            stream->attached_pic.data && stream->attached_pic.size > 0) {
            cover_stream = stream;
            break;
        }
    }

    if (!cover_stream || cover_stream->attached_pic.size <= 0) {
        avformat_close_input(&format);
        return false;
    }

    const AVCodec* codec = avcodec_find_decoder(cover_stream->codecpar->codec_id);
    if (!codec) {
        avformat_close_input(&format);
        return false;
    }

    decoder = avcodec_alloc_context3(codec);
    frame = av_frame_alloc();
    if (!decoder || !frame ||
        avcodec_parameters_to_context(decoder, cover_stream->codecpar) < 0) {
        goto cleanup;
    }
    decoder->max_pixels = 32000000;
    if (avcodec_open2(decoder, codec, nullptr) < 0 ||
        avcodec_send_packet(decoder, &cover_stream->attached_pic) < 0 ||
        avcodec_receive_frame(decoder, frame) < 0) {
        goto cleanup;
    }

    if (frame->width <= 0 || frame->height <= 0 ||
        frame->width > 16384 || frame->height > 16384 ||
        static_cast<std::int64_t>(frame->width) * frame->height > 32000000) {
        goto cleanup;
    }

    {
        constexpr int max_dimension = 512;
        const double scale = std::min(
            1.0,
            std::min(
                static_cast<double>(max_dimension) / frame->width,
                static_cast<double>(max_dimension) / frame->height
            )
        );
        width = std::max(1, static_cast<int>(frame->width * scale));
        height = std::max(1, static_cast<int>(frame->height * scale));

        scaler = sws_getContext(
            frame->width,
            frame->height,
            static_cast<AVPixelFormat>(frame->format),
            width,
            height,
            AV_PIX_FMT_RGBA,
            SWS_BILINEAR,
            nullptr,
            nullptr,
            nullptr
        );
        if (!scaler) goto cleanup;

        const std::size_t byte_count =
            static_cast<std::size_t>(width) *
            static_cast<std::size_t>(height) * 4U;
        rgba.assign(byte_count, 0);

        std::uint8_t* destination[4] = { rgba.data(), nullptr, nullptr, nullptr };
        int destination_stride[4] = { width * 4, 0, 0, 0 };
        const int rows = sws_scale(
            scaler,
            frame->data,
            frame->linesize,
            0,
            frame->height,
            destination,
            destination_stride
        );
        success = rows == height;
    }

cleanup:
    if (scaler) sws_freeContext(scaler);
    if (frame) av_frame_free(&frame);
    if (decoder) avcodec_free_context(&decoder);
    if (format) avformat_close_input(&format);

    if (!success) {
        rgba.clear();
        width = 0;
        height = 0;
    }
    return success;
}

int lua_metadata(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    std::string title;
    std::string artist;
    std::string album;

    void_media_read_metadata(raw_path, title, artist, album);

    lua_createtable(state, 0, 4);
    lua_pushlstring(state, title.data(), title.size());
    lua_setfield(state, -2, "title");
    lua_pushlstring(state, artist.data(), artist.size());
    lua_setfield(state, -2, "artist");
    lua_pushlstring(state, album.data(), album.size());
    lua_setfield(state, -2, "album");
    lua_pushliteral(state, "ffmpeg");
    lua_setfield(state, -2, "source");
    return 1;
}

int lua_version(lua_State* state)
{
    lua_pushliteral(state, "ffmpeg");
    return 1;
}

const luaL_Reg functions[] = {
    {"metadata", lua_metadata},
    {"version", lua_version},
    {nullptr, nullptr}
};

int open_media(lua_State* state)
{
    luaL_newlib(state, functions);
    return 1;
}

} // namespace

bool void_media_read_metadata(
    const std::string& path,
    std::string& title,
    std::string& artist,
    std::string& album
)
{
    return read_metadata_impl(path, title, artist, album) == 0;
}

bool void_media_decode_cover(
    const std::string& path,
    std::vector<std::uint8_t>& rgba,
    int& width,
    int& height
)
{
    return decode_cover_impl(path, rgba, width, height);
}

void void_media_register(lua_State* state)
{
    luaL_requiref(state, "media", open_media, 1);
    lua_pop(state, 1);
}

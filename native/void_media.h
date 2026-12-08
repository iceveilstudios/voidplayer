#ifndef VOID_MEDIA_H
#define VOID_MEDIA_H

#include <cstdint>
#include <string>
#include <vector>

struct lua_State;

bool void_media_read_metadata(
    const std::string& path,
    std::string& title,
    std::string& artist,
    std::string& album
);

bool void_media_decode_cover(
    const std::string& path,
    std::vector<std::uint8_t>& rgba,
    int& width,
    int& height
);

void void_media_register(lua_State* state);

#endif

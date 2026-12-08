#include "void_ui.h"
#include "void_media.h"

#include <SDL3/SDL.h>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <unordered_map>
#include <system_error>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

SDL_Window* window_handle = nullptr;
SDL_Renderer* renderer_handle = nullptr;
bool running = false;
bool mouse_clicked = false;
bool mouse_button_down = false;
bool text_input_active = false;
float mouse_x = 0.0f;
float mouse_y = 0.0f;
float mouse_wheel = 0.0f;
std::string text_input_buffer;
std::mutex dialog_mutex;
std::vector<std::string> selected_files;

struct artwork_cache_entry {
    SDL_Texture* texture = nullptr;
    std::int64_t modified = 0;
    std::uint64_t last_used = 0;
    bool attempted = false;
};

std::unordered_map<std::string, artwork_cache_entry> artwork_cache;
std::uint64_t artwork_clock = 0;

void clear_artwork_cache()
{
    for (auto& item : artwork_cache) {
        if (item.second.texture) SDL_DestroyTexture(item.second.texture);
    }
    artwork_cache.clear();
}

std::filesystem::path path_from_utf8(const char* value)
{
    return std::filesystem::u8path(value ? value : "");
}

void set_color(int r, int g, int b, int a)
{
    SDL_SetRenderDrawColor(
        renderer_handle,
        static_cast<Uint8>(std::clamp(r, 0, 255)),
        static_cast<Uint8>(std::clamp(g, 0, 255)),
        static_cast<Uint8>(std::clamp(b, 0, 255)),
        static_cast<Uint8>(std::clamp(a, 0, 255))
    );
}

void remove_last_utf8_character()
{
    if (text_input_buffer.empty()) {
        return;
    }

    do {
        const unsigned char value =
            static_cast<unsigned char>(text_input_buffer.back());
        text_input_buffer.pop_back();

        if ((value & 0xC0U) != 0x80U) {
            break;
        }
    } while (!text_input_buffer.empty());
}

int ui_open(lua_State* state)
{
    const char* title = luaL_optstring(state, 1, "VOID PLAYER");
    const int width = static_cast<int>(luaL_optinteger(state, 2, 1040));
    const int height = static_cast<int>(luaL_optinteger(state, 3, 720));

    if (window_handle) {
        lua_pushboolean(state, 1);
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        lua_pushnil(state);
        lua_pushstring(state, SDL_GetError());
        return 2;
    }

    window_handle = SDL_CreateWindow(
        title,
        std::max(640, width),
        std::max(480, height),
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );

    if (!window_handle) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        lua_pushnil(state);
        lua_pushstring(state, error.c_str());
        return 2;
    }

    renderer_handle = SDL_CreateRenderer(window_handle, nullptr);
    if (!renderer_handle) {
        const std::string error = SDL_GetError();
        SDL_DestroyWindow(window_handle);
        window_handle = nullptr;
        SDL_Quit();
        lua_pushnil(state);
        lua_pushstring(state, error.c_str());
        return 2;
    }

    SDL_SetRenderDrawBlendMode(renderer_handle, SDL_BLENDMODE_BLEND);
    SDL_SetWindowMinimumSize(window_handle, 760, 540);
    running = true;

#ifdef _WIN32
    if (HWND console = GetConsoleWindow()) {
        ShowWindow(console, SW_HIDE);
    }
#endif

    lua_pushboolean(state, 1);
    return 1;
}

int ui_close(lua_State*)
{
    running = false;
    mouse_button_down = false;
    mouse_clicked = false;

    if (window_handle && text_input_active) {
        SDL_StopTextInput(window_handle);
    }
    text_input_active = false;
    text_input_buffer.clear();
    clear_artwork_cache();

    if (renderer_handle) {
        SDL_DestroyRenderer(renderer_handle);
        renderer_handle = nullptr;
    }
    if (window_handle) {
        SDL_DestroyWindow(window_handle);
        window_handle = nullptr;
    }

    SDL_Quit();
    return 0;
}

int ui_poll(lua_State* state)
{
    if (!running || !window_handle) {
        lua_pushboolean(state, 0);
        return 1;
    }

    mouse_clicked = false;
    mouse_wheel = 0.0f;
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            running = false;
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                   event.button.button == SDL_BUTTON_LEFT) {
            mouse_clicked = true;
            mouse_button_down = true;
            mouse_x = event.button.x;
            mouse_y = event.button.y;
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                   event.button.button == SDL_BUTTON_LEFT) {
            mouse_button_down = false;
            mouse_x = event.button.x;
            mouse_y = event.button.y;
        } else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            mouse_button_down = false;
        } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            mouse_x = event.motion.x;
            mouse_y = event.motion.y;
        } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            mouse_wheel += event.wheel.y;
        } else if (event.type == SDL_EVENT_TEXT_INPUT && text_input_active) {
            if (text_input_buffer.size() < 4096) {
                text_input_buffer += event.text.text;
            }
        } else if (event.type == SDL_EVENT_KEY_DOWN && text_input_active) {
            if (event.key.key == SDLK_BACKSPACE) {
                remove_last_utf8_character();
            } else if (event.key.key == SDLK_RETURN ||
                       event.key.key == SDLK_KP_ENTER ||
                       event.key.key == SDLK_ESCAPE) {
                text_input_active = false;
                SDL_StopTextInput(window_handle);
            }
        }
    }

    SDL_GetMouseState(&mouse_x, &mouse_y);
    lua_pushboolean(state, running);
    return 1;
}

int ui_mouse(lua_State* state)
{
    lua_pushnumber(state, mouse_x);
    lua_pushnumber(state, mouse_y);
    lua_pushboolean(state, mouse_clicked);
    return 3;
}

int ui_mouse_down(lua_State* state)
{
    lua_pushboolean(state, mouse_button_down);
    return 1;
}

int ui_read_file_range(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    const lua_Integer offset = luaL_checkinteger(state, 2);
    const lua_Integer requested_size = luaL_checkinteger(state, 3);
    constexpr lua_Integer max_read_size = 16 * 1024 * 1024;

    if (offset < 0 || requested_size < 0 || requested_size > max_read_size) {
        lua_pushnil(state);
        lua_pushliteral(state, "invalid file range (maximum read is 16 MiB)");
        return 2;
    }

    std::ifstream file(path_from_utf8(raw_path), std::ios::binary);
    if (!file) {
        lua_pushnil(state);
        lua_pushliteral(state, "could not open file");
        return 2;
    }

    file.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    if (!file) {
        lua_pushnil(state);
        lua_pushliteral(state, "could not seek in file");
        return 2;
    }

    std::string content(static_cast<size_t>(requested_size), '\0');
    if (requested_size > 0) {
        file.read(content.data(), static_cast<std::streamsize>(requested_size));
        content.resize(static_cast<size_t>(file.gcount()));
        if (file.bad()) {
            lua_pushnil(state);
            lua_pushliteral(state, "could not read file range");
            return 2;
        }
    }

    lua_pushlstring(state, content.data(), content.size());
    return 1;
}

int ui_scroll(lua_State* state)
{
    lua_pushnumber(state, mouse_wheel);
    mouse_wheel = 0.0f;
    return 1;
}

int ui_set_text_input_active(lua_State* state)
{
    const bool enabled = lua_toboolean(state, 1) != 0;
    if (!window_handle) {
        lua_pushboolean(state, 0);
        return 1;
    }

    if (enabled != text_input_active) {
        text_input_active = enabled;
        if (enabled) {
            SDL_StartTextInput(window_handle);
        } else {
            SDL_StopTextInput(window_handle);
        }
    }

    lua_pushboolean(state, text_input_active);
    return 1;
}

int ui_text_input_active(lua_State* state)
{
    lua_pushboolean(state, text_input_active);
    return 1;
}

int ui_get_text_input(lua_State* state)
{
    lua_pushlstring(
        state,
        text_input_buffer.data(),
        text_input_buffer.size()
    );
    return 1;
}

int ui_set_text_input(lua_State* state)
{
    const char* value = luaL_checkstring(state, 1);
    text_input_buffer.assign(value, std::min<size_t>(std::char_traits<char>::length(value), 4096));
    return 0;
}

int ui_rect(lua_State* state)
{
    if (!renderer_handle) return 0;

    SDL_FRect rect{
        static_cast<float>(luaL_checknumber(state, 1)),
        static_cast<float>(luaL_checknumber(state, 2)),
        static_cast<float>(luaL_checknumber(state, 3)),
        static_cast<float>(luaL_checknumber(state, 4))
    };

    const int r = static_cast<int>(luaL_optinteger(state, 5, 255));
    const int g = static_cast<int>(luaL_optinteger(state, 6, 255));
    const int b = static_cast<int>(luaL_optinteger(state, 7, 255));
    const int a = static_cast<int>(luaL_optinteger(state, 8, 255));

    set_color(r, g, b, a);
    SDL_RenderFillRect(renderer_handle, &rect);
    return 0;
}

int ui_text(lua_State* state)
{
    if (!renderer_handle) return 0;

    const float x = static_cast<float>(luaL_checknumber(state, 1));
    const float y = static_cast<float>(luaL_checknumber(state, 2));
    const char* text = luaL_checkstring(state, 3);
    const int scale = std::clamp(
        static_cast<int>(luaL_optinteger(state, 4, 2)),
        1,
        4
    );

    const int r = static_cast<int>(luaL_optinteger(state, 5, 235));
    const int g = static_cast<int>(luaL_optinteger(state, 6, 240));
    const int b = static_cast<int>(luaL_optinteger(state, 7, 248));
    const int a = static_cast<int>(luaL_optinteger(state, 8, 255));

    set_color(r, g, b, a);
    SDL_SetRenderScale(
        renderer_handle,
        static_cast<float>(scale),
        static_cast<float>(scale)
    );
    SDL_RenderDebugText(
        renderer_handle,
        x / static_cast<float>(scale),
        y / static_cast<float>(scale),
        text
    );
    SDL_SetRenderScale(renderer_handle, 1.0f, 1.0f);
    return 0;
}

int ui_begin_frame(lua_State* state)
{
    if (!renderer_handle) return 0;

    const int r = static_cast<int>(luaL_optinteger(state, 1, 12));
    const int g = static_cast<int>(luaL_optinteger(state, 2, 16));
    const int b = static_cast<int>(luaL_optinteger(state, 3, 24));

    set_color(r, g, b, 255);
    SDL_RenderClear(renderer_handle);
    return 0;
}

int ui_present(lua_State*)
{
    if (renderer_handle) {
        SDL_RenderPresent(renderer_handle);
    }
    return 0;
}

int ui_confirm(lua_State* state)
{
    if (!window_handle) {
        lua_pushboolean(state, 0);
        return 1;
    }

    SDL_MessageBoxButtonData buttons[2]{};
    buttons[0].flags = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    buttons[0].buttonID = 0;
    buttons[0].text = "CANCEL";
    buttons[1].flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    buttons[1].buttonID = 1;
    buttons[1].text = "CONFIRM";

    SDL_MessageBoxData data{};
    data.flags = SDL_MESSAGEBOX_INFORMATION;
    data.window = window_handle;
    data.title = luaL_optstring(state, 1, "VOID PLAYER");
    data.message = luaL_optstring(state, 2, "Continue?");
    data.numbuttons = 2;
    data.buttons = buttons;

    int button_id = 0;
    if (!SDL_ShowMessageBox(&data, &button_id)) {
        lua_pushnil(state);
        lua_pushstring(state, SDL_GetError());
        return 2;
    }

    lua_pushboolean(state, button_id == 1);
    return 1;
}

void SDLCALL file_dialog_callback(
    void*,
    const char* const* filelist,
    int
)
{
    if (!filelist) return;

    std::lock_guard<std::mutex> lock(dialog_mutex);
    for (size_t i = 0; filelist[i] != nullptr; ++i) {
        selected_files.emplace_back(filelist[i]);
    }
}

int ui_open_files(lua_State*)
{
    if (!window_handle) return 0;

    static const SDL_DialogFileFilter filters[] = {
        {"Audio files", "mp3;wav;flac;ogg;m4a;aac;opus;wma"},
        {"All files", "*"}
    };

    SDL_ShowOpenFileDialog(
        file_dialog_callback,
        nullptr,
        window_handle,
        filters,
        2,
        nullptr,
        true
    );
    return 0;
}

int ui_take_files(lua_State* state)
{
    std::vector<std::string> files;
    {
        std::lock_guard<std::mutex> lock(dialog_mutex);
        files.swap(selected_files);
    }

    lua_createtable(state, static_cast<int>(files.size()), 0);
    for (size_t i = 0; i < files.size(); ++i) {
        lua_pushlstring(state, files[i].data(), files[i].size());
        lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
    }
    return 1;
}

int ui_size(lua_State* state)
{
    int width = 0;
    int height = 0;

    if (window_handle) {
        SDL_GetWindowSize(window_handle, &width, &height);
    }

    lua_pushinteger(state, width);
    lua_pushinteger(state, height);
    return 2;
}

int ui_delay(lua_State* state)
{
    const auto milliseconds = static_cast<Uint32>(
        std::clamp<lua_Integer>(luaL_optinteger(state, 1, 1), 0, 100)
    );
    SDL_Delay(milliseconds);
    return 0;
}

int push_filesystem_error(lua_State* state, const std::error_code& error)
{
    lua_pushnil(state);
    const std::string message = error ? error.message() : "filesystem operation failed";
    lua_pushlstring(state, message.data(), message.size());
    return 2;
}

int ui_ensure_dir(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    std::error_code error;
    std::filesystem::create_directories(path_from_utf8(raw_path), error);
    if (error) return push_filesystem_error(state, error);
    lua_pushboolean(state, 1);
    return 1;
}

int ui_read_file(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    std::ifstream file(path_from_utf8(raw_path), std::ios::binary);
    if (!file) {
        lua_pushnil(state);
        lua_pushliteral(state, "could not open file");
        return 2;
    }

    const std::string content(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );
    if (file.bad()) {
        lua_pushnil(state);
        lua_pushliteral(state, "could not read file");
        return 2;
    }

    lua_pushlstring(state, content.data(), content.size());
    return 1;
}

int ui_write_file(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    size_t content_size = 0;
    const char* content = luaL_checklstring(state, 2, &content_size);

    std::ofstream file(path_from_utf8(raw_path), std::ios::binary | std::ios::trunc);
    if (!file) return push_filesystem_error(state, std::make_error_code(std::errc::io_error));

    file.write(content, static_cast<std::streamsize>(content_size));
    if (!file) return push_filesystem_error(state, std::make_error_code(std::errc::io_error));

    file.close();
    if (!file) return push_filesystem_error(state, std::make_error_code(std::errc::io_error));

    lua_pushboolean(state, 1);
    return 1;
}

int ui_file_exists(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    std::error_code error;
    const bool exists = std::filesystem::is_regular_file(path_from_utf8(raw_path), error);
    lua_pushboolean(state, !error && exists);
    return 1;
}

int ui_remove_file(lua_State* state)
{
    const char* raw_path = luaL_checkstring(state, 1);
    std::error_code error;
    std::filesystem::remove(path_from_utf8(raw_path), error);
    if (error) return push_filesystem_error(state, error);
    lua_pushboolean(state, 1);
    return 1;
}

int ui_rename_file(lua_State* state)
{
    const char* source = luaL_checkstring(state, 1);
    const char* destination = luaL_checkstring(state, 2);
    std::error_code error;
    std::filesystem::rename(path_from_utf8(source), path_from_utf8(destination), error);
    if (error) return push_filesystem_error(state, error);
    lua_pushboolean(state, 1);
    return 1;
}


int ui_draw_cover(lua_State* state)
{
    if (!renderer_handle) {
        lua_pushboolean(state, 0);
        return 1;
    }

    const char* raw_path = luaL_checkstring(state, 1);
    const float x = static_cast<float>(luaL_checknumber(state, 2));
    const float y = static_cast<float>(luaL_checknumber(state, 3));
    const float width = static_cast<float>(luaL_checknumber(state, 4));
    const float height = static_cast<float>(luaL_checknumber(state, 5));
    if (width <= 0.0f || height <= 0.0f) {
        lua_pushboolean(state, 0);
        return 1;
    }

    const std::string path(raw_path);
    std::error_code file_error;
    const auto modified_time = std::filesystem::last_write_time(
        path_from_utf8(raw_path), file_error
    );
    const std::int64_t modified = file_error
        ? 0
        : static_cast<std::int64_t>(modified_time.time_since_epoch().count());

    auto found = artwork_cache.find(path);
    if (found != artwork_cache.end() && found->second.modified != modified) {
        if (found->second.texture) SDL_DestroyTexture(found->second.texture);
        artwork_cache.erase(found);
        found = artwork_cache.end();
    }

    if (found == artwork_cache.end()) {
        found = artwork_cache.emplace(path, artwork_cache_entry{}).first;
        found->second.modified = modified;
    }

    artwork_cache_entry& entry = found->second;
    entry.last_used = ++artwork_clock;

    if (!entry.attempted) {
        entry.attempted = true;
        std::vector<std::uint8_t> pixels;
        int image_width = 0;
        int image_height = 0;

        if (void_media_decode_cover(path, pixels, image_width, image_height)) {
            entry.texture = SDL_CreateTexture(
                renderer_handle,
                SDL_PIXELFORMAT_RGBA32,
                SDL_TEXTUREACCESS_STATIC,
                image_width,
                image_height
            );
            if (entry.texture) {
                if (!SDL_UpdateTexture(
                    entry.texture,
                    nullptr,
                    pixels.data(),
                    image_width * 4
                )) {
                    SDL_DestroyTexture(entry.texture);
                    entry.texture = nullptr;
                } else {
                    SDL_SetTextureScaleMode(entry.texture, SDL_SCALEMODE_LINEAR);
                    SDL_SetTextureBlendMode(entry.texture, SDL_BLENDMODE_BLEND);
                }
            }
        }
    }

    if (entry.texture) {
        const SDL_FRect destination{x, y, width, height};
        SDL_RenderTexture(renderer_handle, entry.texture, nullptr, &destination);
    }

    if (artwork_cache.size() > 24) {
        auto oldest = artwork_cache.end();
        for (auto item = artwork_cache.begin(); item != artwork_cache.end(); ++item) {
            if (item == found) continue;
            if (oldest == artwork_cache.end() ||
                item->second.last_used < oldest->second.last_used) {
                oldest = item;
            }
        }
        if (oldest != artwork_cache.end()) {
            if (oldest->second.texture) SDL_DestroyTexture(oldest->second.texture);
            artwork_cache.erase(oldest);
        }
    }

    lua_pushboolean(state, entry.texture != nullptr);
    return 1;
}

int ui_version(lua_State* state)
{
    lua_pushliteral(state, "SDL3");
    return 1;
}

const luaL_Reg ui_functions[] = {
    {"open", ui_open},
    {"close", ui_close},
    {"poll", ui_poll},
    {"mouse", ui_mouse},
    {"mouse_down", ui_mouse_down},
    {"scroll", ui_scroll},
    {"set_text_input_active", ui_set_text_input_active},
    {"text_input_active", ui_text_input_active},
    {"get_text_input", ui_get_text_input},
    {"set_text_input", ui_set_text_input},
    {"rect", ui_rect},
    {"text", ui_text},
    {"begin_frame", ui_begin_frame},
    {"present", ui_present},
    {"confirm", ui_confirm},
    {"open_files", ui_open_files},
    {"take_files", ui_take_files},
    {"size", ui_size},
    {"delay", ui_delay},
    {"ensure_dir", ui_ensure_dir},
    {"read_file", ui_read_file},
    {"read_file_range", ui_read_file_range},
    {"write_file", ui_write_file},
    {"file_exists", ui_file_exists},
    {"remove_file", ui_remove_file},
    {"rename_file", ui_rename_file},
    {"draw_cover", ui_draw_cover},
    {"version", ui_version},
    {nullptr, nullptr}
};

int open_ui_module(lua_State* state)
{
    luaL_newlib(state, ui_functions);
    return 1;
}

} // namespace

void void_ui_register(lua_State* state)
{
    luaL_requiref(state, "ui", open_ui_module, 1);
    lua_pop(state, 1);
}

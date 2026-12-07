#include "void_ui.h"

#include <SDL3/SDL.h>
#include <lua.h>
#include <lauxlib.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

namespace {

SDL_Window* window_handle = nullptr;
SDL_Renderer* renderer_handle = nullptr;
bool running = false;
bool mouse_clicked = false;
float mouse_x = 0.0f;
float mouse_y = 0.0f;
std::mutex dialog_mutex;
std::vector<std::string> selected_files;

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
    lua_pushboolean(state, 1);
    return 1;
}

int ui_close(lua_State*)
{
    running = false;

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
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            running = false;
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                   event.button.button == SDL_BUTTON_LEFT) {
            mouse_clicked = true;
            mouse_x = event.button.x;
            mouse_y = event.button.y;
        } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            mouse_x = event.motion.x;
            mouse_y = event.motion.y;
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

int ui_version(lua_State* state)
{
    lua_pushstring(state, SDL_GetVersion() >= SDL_VERSIONNUM(3, 0, 0)
        ? "SDL3"
        : "SDL");
    return 1;
}

const luaL_Reg ui_functions[] = {
    {"open", ui_open},
    {"close", ui_close},
    {"poll", ui_poll},
    {"mouse", ui_mouse},
    {"rect", ui_rect},
    {"text", ui_text},
    {"begin_frame", ui_begin_frame},
    {"present", ui_present},
    {"open_files", ui_open_files},
    {"take_files", ui_take_files},
    {"size", ui_size},
    {"delay", ui_delay},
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

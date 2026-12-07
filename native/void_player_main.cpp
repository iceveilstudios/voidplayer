#include "void_lua.h"
#include "void_ui.h"

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include <cstdio>
#include <string_view>

#ifndef VOID_PLAYER_VERSION
#define VOID_PLAYER_VERSION "0.1.0"
#endif

int main(int argc, char** argv)
{
    if (argc > 1 && std::string_view(argv[1]) == "--version") {
        std::printf("VOID Player Lua Runtime %s\n", VOID_PLAYER_VERSION);
        return 0;
    }

    const bool check_script = argc > 1 &&
        std::string_view(argv[1]) == "--check-script";
    const char* script_path = check_script
        ? (argc > 2 ? argv[2] : "lua/main.lua")
        : (argc > 1 ? argv[1] : "lua/main.lua");

    lua_State* state = luaL_newstate();
    if (!state) {
        std::fprintf(stderr, "VOID Player: could not create Lua state.\n");
        return 1;
    }

    luaL_openlibs(state);
    void_lua_register(state);
    void_ui_register(state);

    int status = luaL_loadfile(state, script_path);
    if (status == LUA_OK && check_script) {
        std::printf("Lua syntax OK: %s\\n", script_path);
        lua_pop(state, 1);
    } else if (status == LUA_OK) {
        status = lua_pcall(state, 0, LUA_MULTRET, 0);
    }

    if (status != LUA_OK) {
        const char* message = lua_tostring(state, -1);
        std::fprintf(
            stderr,
            "VOID Lua error: %s\n",
            message ? message : "unknown error"
        );
    }

    lua_close(state);
    return status == LUA_OK ? 0 : 1;
}

#include "void_lua.h"
#include "void_ui.h"
#include "void_performance.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include <cstdio>
#include <string_view>

#ifndef VOID_PLAYER_VERSION
#define VOID_PLAYER_VERSION "0.1.0"
#endif

namespace {
int performance_smoke_task(void* context)
{
    if (!context) {
        return -1;
    }

    ++*static_cast<int*>(context);
    return 0;
}
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string_view(argv[1]) == "--version") {
        std::printf("VOID Player Lua Runtime %s\n", VOID_PLAYER_VERSION);
        return 0;
    }

    const bool check_runtime = argc > 1 &&
        std::string_view(argv[1]) == "--check-runtime";
    const bool check_script = argc > 1 &&
        std::string_view(argv[1]) == "--check-script";
    const char* script_path = check_script
        ? (argc > 2 ? argv[2] : "lua/main.lua")
        : (argc > 1 && !check_runtime ? argv[1] : "lua/main.lua");

    if (vp_initialize(0, 2, 64LL * 1024 * 1024) != 0) {
        std::fprintf(stderr, "VOID Player: could not initialize VOID Performance.\n");
        return 1;
    }

    if (check_runtime) {
        int cpu_tasks = 0;
        int disk_tasks = 0;

        if (vp_run_cpu_task(performance_smoke_task, &cpu_tasks) != 0 ||
            cpu_tasks != 1) {
            std::fprintf(stderr, "VOID Player: CPU task callback test failed.\n");
            vp_shutdown();
            return 1;
        }

        if (vp_run_disk_task(performance_smoke_task, &disk_tasks) != 0 ||
            disk_tasks != 1) {
            std::fprintf(stderr, "VOID Player: disk task callback test failed.\n");
            vp_shutdown();
            return 1;
        }
    }

    lua_State* state = luaL_newstate();
    if (!state) {
        std::fprintf(stderr, "VOID Player: could not create Lua state.\n");
        vp_shutdown();
        return 1;
    }

    luaL_openlibs(state);
    void_lua_register(state);
    void_ui_register(state);
    void_performance_register(state);

    int status = LUA_OK;
    if (check_runtime) {
        status = luaL_dostring(
            state,
            "local audio = require('void')\n"
            "local ui = require('ui')\n"
            "local performance = require('performance')\n"
            "assert(type(audio.create_player) == 'function')\n"
            "assert(audio.version() == '0.1.0')\n"
            "assert(type(ui.open) == 'function')\n"
            "assert(ui.version() == 'SDL3')\n"
            "assert(performance.version() == '1.0.0-native')\n"
            "local metrics = assert(performance.snapshot())\n"
            "assert(type(metrics.working_set_bytes) == 'number')\n"
            "assert(performance.try_reserve_memory(64))\n"
            "assert(performance.release_memory(64))\n"
            "print('Lua runtime modules OK')"
        );
    } else {
        status = luaL_loadfile(state, script_path);
        if (status == LUA_OK && check_script) {
            lua_pop(state, 1);
            status = luaL_dostring(
                state,
                "package.path = 'lua/?.lua;lua/?/init.lua;' .. package.path\\n"
                "local modules = {\\n"
                "  'void.app', 'void.artwork', 'void.dialogs', 'void.history',\\n"
                "  'void.json', 'void.library', 'void.metadata', 'void.playlist',\\n"
                "  'void.screen', 'void.settings', 'void.theme', 'void.util'\\n"
                "}\\n"
                "for _, name in ipairs(modules) do require(name) end\\n"
            );
            if (status == LUA_OK) {
                std::printf("Lua script and modules OK: %s\\n", script_path);
            }
        } else if (status == LUA_OK) {
            status = lua_pcall(state, 0, LUA_MULTRET, 0);
        }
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
    vp_shutdown();
    return status == LUA_OK ? 0 : 1;
}

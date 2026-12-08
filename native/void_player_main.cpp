#include "void_lua.h"
#include "void_ui.h"
#include "void_performance.h"
#include "void_embedded_lua.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#ifdef __linux__
#include <unistd.h>
#endif

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifndef VOID_PLAYER_VERSION
#define VOID_PLAYER_VERSION "0.1.0"
#endif

namespace {

std::filesystem::path executable_directory(const char* executable_argument)
{
#ifdef _WIN32
    std::wstring buffer(32768, 0);
    const DWORD length = GetModuleFileNameW(
        nullptr,
        buffer.data(),
        static_cast<DWORD>(buffer.size())
    );
    if (length > 0 && length < buffer.size()) {
        buffer.resize(length);
        return std::filesystem::path(buffer).parent_path();
    }
#endif

#ifdef __linux__
    std::vector<char> buffer(4096);
    const ssize_t length = readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    if (length > 0) {
        return std::filesystem::path(
            std::string(buffer.data(), static_cast<size_t>(length))
        ).parent_path();
    }
#endif

    std::error_code error;
    auto executable = std::filesystem::u8path(
        executable_argument && executable_argument[0]
            ? executable_argument
            : "void-player"
    );
    executable = std::filesystem::absolute(executable, error);
    if (!error) return executable.parent_path();
    return std::filesystem::current_path();
}

std::filesystem::path resolve_script_path(
    const char* requested_path,
    bool has_requested_path,
    const char* executable_argument
)
{
    std::error_code error;
    if (has_requested_path && requested_path && requested_path[0]) {
        auto path = std::filesystem::u8path(requested_path);
        if (path.is_relative()) {
            path = std::filesystem::absolute(path, error);
        }
        return path.lexically_normal();
    }

    const auto beside_executable = executable_directory(executable_argument) / "lua" / "main.lua";
    if (std::filesystem::is_regular_file(beside_executable, error) && !error) {
        return beside_executable;
    }

    error.clear();
    return std::filesystem::absolute(
        std::filesystem::path("lua") / "main.lua",
        error
    ).lexically_normal();
}

std::string path_to_utf8(const std::filesystem::path& path)
{
    return path.u8string();
}

const void_embedded_lua_file* find_embedded_lua(const std::string& path)
{
    for (std::size_t i = 0; i < void_embedded_lua_file_count; ++i) {
        if (path == void_embedded_lua_files[i].path) {
            return &void_embedded_lua_files[i];
        }
    }
    return nullptr;
}

int embedded_lua_searcher(lua_State* state)
{
    const char* module_name = luaL_checkstring(state, 1);
    std::string path(module_name ? module_name : "");
    for (char& character : path) {
        if (character == '.') character = '/';
    }
    path += ".lua";

    const auto* file = find_embedded_lua(path);
    if (!file) {
        lua_pushfstring(state, "\\n\\tno embedded Lua module '%s'", module_name);
        return 1;
    }

    const std::string chunk_name = "@" + path;
    const int status = luaL_loadbuffer(
        state,
        reinterpret_cast<const char*>(file->data),
        file->size,
        chunk_name.c_str()
    );
    if (status != LUA_OK) {
        return lua_error(state);
    }
    return 1;
}

void install_embedded_lua_searcher(lua_State* state)
{
    lua_getglobal(state, "package");
    lua_getfield(state, -1, "searchers");
    const int searchers = lua_gettop(state);
    const lua_Integer count = luaL_len(state, searchers);

    for (lua_Integer index = count; index >= 2; --index) {
        lua_rawgeti(state, searchers, index);
        lua_rawseti(state, searchers, index + 1);
    }

    lua_pushcfunction(state, embedded_lua_searcher);
    lua_rawseti(state, searchers, 2);
    lua_pushliteral(state, "");
    lua_setfield(state, -2, "path");
    lua_pop(state, 2);
}

bool read_script(const std::filesystem::path& path, std::string& content)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;

    content.assign(
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    );
    return !file.bad();
}

} // namespace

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
    const bool requested_script = argc > 1 && !check_runtime && !check_script;

    const std::filesystem::path script_path = resolve_script_path(
        check_script ? (argc > 2 ? argv[2] : nullptr) : (requested_script ? argv[1] : nullptr),
        check_script ? argc > 2 : requested_script,
        argc > 0 ? argv[0] : nullptr
    );
    const std::string script_path_utf8 = path_to_utf8(script_path);

    lua_State* state = luaL_newstate();
    if (!state) {
        std::fprintf(stderr, "VOID Player: could not create Lua state.\n");

        return 1;
    }

    // Initialize the native performance fallback before exposing it to Lua.
    // The fallback tracks cache reservations; it does not allocate this budget.
    constexpr int64_t cache_budget_bytes = 64LL * 1024LL * 1024LL;
    if (vp_initialize(0, 2, cache_budget_bytes) != 0) {
        std::fprintf(stderr, "VOID Player: could not initialize performance runtime.\n");
        lua_close(state);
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
            "assert(type(ui.ensure_dir) == 'function')\n"
            "assert(type(ui.read_file) == 'function')\n"
            "assert(type(ui.write_file) == 'function')\n"
            "assert(type(ui.confirm) == 'function')\n"
            "assert(type(ui.scroll) == 'function')\n"
            "assert(type(ui.mouse_down) == 'function')\n"
            "assert(type(ui.read_file_range) == 'function')\n"
            "assert(type(ui.file_exists) == 'function')\n"
            "assert(type(ui.rename_file) == 'function')\n"
            "local temp_path = os.tmpname() .. '.void-player-smoke'\n"
            "local renamed_path = temp_path .. '.renamed'\n"
            "os.remove(temp_path)\n"
            "os.remove(renamed_path)\n"
            "assert(ui.write_file(temp_path, 'void-player-native-io'))\n"
            "assert(ui.read_file(temp_path) == 'void-player-native-io')\n"
            "assert(ui.read_file_range(temp_path, 0, 4) == 'void')\n"
            "assert(ui.read_file_range(temp_path, 5, 6) == 'player')\n"
            "assert(ui.rename_file(temp_path, renamed_path))\n"
            "assert(ui.file_exists(renamed_path))\n"
            "assert(ui.remove_file(renamed_path))\n"
            "assert(not ui.file_exists(renamed_path))\n"
            "assert(ui.version() == 'SDL3')\n"
            "assert(performance.version() == '1.0.0-native-fallback')\n"
            "local metrics = assert(performance.snapshot())\n"
            "assert(type(metrics.working_set_bytes) == 'number')\n"
            "assert(performance.try_reserve_memory(64))\n"
            "assert(performance.release_memory(64))\n"
            "print('Lua runtime modules OK')"
        );
    } else {
        const bool use_embedded_frontend = !check_script && !requested_script;
        if (use_embedded_frontend) {
            install_embedded_lua_searcher(state);
            const auto* main_script = find_embedded_lua("main.lua");
            if (!main_script) {
                std::fprintf(stderr, "VOID Player: embedded lua/main.lua is missing.\\n");
                status = LUA_ERRFILE;
            } else {
                status = luaL_loadbuffer(
                    state,
                    reinterpret_cast<const char*>(main_script->data),
                    main_script->size,
                    "@lua/main.lua"
                );
                if (status == LUA_OK) {
                    status = lua_pcall(state, 0, LUA_MULTRET, 0);
                }
            }
        } else {
        std::string source;
        if (!read_script(script_path, source)) {
            std::fprintf(
                stderr,
                "VOID Player: could not read Lua script: %s\n",
                script_path_utf8.c_str()
            );
            status = LUA_ERRFILE;
        } else {
            const std::string chunk_name = "@" + script_path_utf8;
            status = luaL_loadbuffer(
                state,
                source.data(),
                source.size(),
                chunk_name.c_str()
            );

            if (status == LUA_OK && check_script) {
                lua_pop(state, 1);
                const std::string script_directory =
                    path_to_utf8(script_path.parent_path());
                lua_pushlstring(
                    state,
                    script_directory.data(),
                    script_directory.size()
                );
                lua_setglobal(state, "VOID_SCRIPT_DIR");

                status = luaL_dostring(
                    state,
                    "local root = assert(VOID_SCRIPT_DIR)\n"
                    "package.path = root .. '/?.lua;' .. root .. '/?/init.lua;' .. package.path\n"
                    "local ui = require('ui')\n"
                    "table.insert(package.searchers, 2, function(module_name)\n"
                    "  local relative = module_name:gsub('%.', '/')\n"
                    "  for template in package.path:gmatch('[^;]+') do\n"
                    "    local path = template:gsub('%?', relative)\n"
                    "    local content = ui.read_file(path)\n"
                    "    if content then\n"
                    "      local loader, load_error = load(content, '@' .. path, 't')\n"
                    "      if loader then return loader end\n"
                    "      return '\\n\\t' .. tostring(load_error)\n"
                    "    end\n"
                    "  end\n"
                    "  return '\\n\\tno Lua module found in UTF-8 paths: ' .. module_name\n"
                    "end)\n"
                    "local modules = {\n"
                    "  'void.app', 'void.artwork', 'void.dialogs', 'void.history',\n"
                    "  'void.json', 'void.library', 'void.metadata', 'void.playlist',\n"
                    "  'void.screen', 'void.settings', 'void.theme', 'void.util'\n"
                    "}\n"
                    "for _, name in ipairs(modules) do require(name) end\n"
                    "local metadata = require('void.metadata')\n"
                    "local metadata_path = os.tmpname() .. '.mp3'\n"
                    "local function frame(id, value)\n"
                    "  local payload = string.char(0) .. value\n"
                    "  return id .. string.char(0, 0, 0, #payload, 0, 0) .. payload\n"
                    "end\n"
                    "local body = frame('TIT2', 'Native title') .. frame('TPE1', 'Iceveil') .. frame('TALB', 'VOID Player')\n"
                    "local n = #body\n"
                    "local size = string.char(math.floor(n / 2097152) % 128, math.floor(n / 16384) % 128, math.floor(n / 128) % 128, n % 128)\n"
                    "assert(ui.write_file(metadata_path, 'ID3' .. string.char(3, 0, 0) .. size .. body))\n"
                    "local tags = metadata.get(metadata_path)\n"
                    "assert(tags.title == 'Native title' and tags.artist == 'Iceveil' and tags.album == 'VOID Player')\n"
                    "assert(ui.remove_file(metadata_path))\n"
                );
                if (status == LUA_OK) {
                    std::printf("Lua script and modules OK: %s\n", script_path_utf8.c_str());
                }
            } else if (status == LUA_OK) {
                status = lua_pcall(state, 0, LUA_MULTRET, 0);
            }
        }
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

    vp_shutdown();
    lua_close(state);

    return status == LUA_OK ? 0 : 1;
}

#include "void_lua.h"

#include "void_engine.h"

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace {

constexpr const char* PLAYER_METATABLE = "void.player";

struct player_handle {
    ve_context* context;
};

player_handle* check_player(lua_State* state)
{
    auto* player = static_cast<player_handle*>(
        luaL_checkudata(state, 1, PLAYER_METATABLE)
    );

    if (!player->context) {
        luaL_error(state, "player is already closed");
    }

    return player;
}

int player_gc(lua_State* state)
{
    auto* player = static_cast<player_handle*>(
        luaL_checkudata(state, 1, PLAYER_METATABLE)
    );

    if (player->context) {
        ve_destroy(player->context);
        player->context = nullptr;
    }

    return 0;
}

int player_load(lua_State* state)
{
    player_handle* player = check_player(state);
    const char* path = luaL_checkstring(state, 2);

    if (!ve_load(player->context, path)) {
        lua_pushnil(state);
        lua_pushstring(state, ve_get_last_error(player->context));
        return 2;
    }

    lua_pushboolean(state, 1);
    return 1;
}

int player_play(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushboolean(state, ve_play(player->context));
    return 1;
}

int player_pause(lua_State* state)
{
    player_handle* player = check_player(state);
    ve_pause(player->context);
    return 0;
}

int player_stop(lua_State* state)
{
    player_handle* player = check_player(state);
    ve_stop(player->context);
    return 0;
}

int player_set_volume(lua_State* state)
{
    player_handle* player = check_player(state);
    const float volume = static_cast<float>(luaL_checknumber(state, 2));
    ve_set_volume(player->context, volume);
    return 0;
}

int player_set_position(lua_State* state)
{
    player_handle* player = check_player(state);
    const lua_Integer position = luaL_checkinteger(state, 2);
    const uint64_t safe_position = position > 0
        ? static_cast<uint64_t>(position)
        : 0;

    ve_set_position_ms(player->context, safe_position);
    return 0;
}

int player_get_position(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushinteger(
        state,
        static_cast<lua_Integer>(ve_get_position_ms(player->context))
    );
    return 1;
}

int player_get_duration(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushinteger(
        state,
        static_cast<lua_Integer>(ve_get_duration_ms(player->context))
    );
    return 1;
}

int player_get_state(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushinteger(state, ve_get_state(player->context));
    return 1;
}

int player_is_at_end(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushboolean(state, ve_is_at_end(player->context));
    return 1;
}

int player_last_error(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushstring(state, ve_get_last_error(player->context));
    return 1;
}

int player_queue_clear(lua_State* state)
{
    player_handle* player = check_player(state);
    ve_queue_clear(player->context);
    return 0;
}

int player_queue_add(lua_State* state)
{
    player_handle* player = check_player(state);
    const char* path = luaL_checkstring(state, 2);
    lua_pushboolean(state, ve_queue_add(player->context, path));
    return 1;
}

int player_queue_set_current(lua_State* state)
{
    player_handle* player = check_player(state);
    const int index = static_cast<int>(luaL_checkinteger(state, 2));
    lua_pushboolean(state, ve_queue_set_current(player->context, index));
    return 1;
}

int player_queue_get_current(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushinteger(state, ve_queue_get_current(player->context));
    return 1;
}

int player_queue_next(lua_State* state)
{
    player_handle* player = check_player(state);
    const int track_ended = lua_toboolean(state, 2) ? 1 : 0;
    lua_pushinteger(state, ve_queue_next(player->context, track_ended));
    return 1;
}

int player_queue_previous(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushinteger(state, ve_queue_previous(player->context));
    return 1;
}

int player_set_shuffle(lua_State* state)
{
    player_handle* player = check_player(state);
    ve_queue_set_shuffle(player->context, lua_toboolean(state, 2));
    return 0;
}

int player_get_shuffle(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushboolean(state, ve_queue_get_shuffle(player->context));
    return 1;
}

int player_set_repeat(lua_State* state)
{
    player_handle* player = check_player(state);
    ve_queue_set_repeat(player->context, lua_toboolean(state, 2));
    return 0;
}

int player_get_repeat(lua_State* state)
{
    player_handle* player = check_player(state);
    lua_pushboolean(state, ve_queue_get_repeat(player->context));
    return 1;
}

int create_player(lua_State* state)
{
    ve_context* context = ve_create();
    if (!context) {
        lua_pushnil(state);
        lua_pushliteral(state, "could not initialize the native audio engine");
        return 2;
    }

    auto* player = static_cast<player_handle*>(
        lua_newuserdatauv(state, sizeof(player_handle), 0)
    );
    player->context = context;

    luaL_getmetatable(state, PLAYER_METATABLE);
    lua_setmetatable(state, -2);
    return 1;
}

int module_version(lua_State* state)
{
    lua_pushliteral(state, "0.1.0");
    return 1;
}

const luaL_Reg player_methods[] = {
    {"load", player_load},
    {"play", player_play},
    {"pause", player_pause},
    {"stop", player_stop},
    {"set_volume", player_set_volume},
    {"set_position_ms", player_set_position},
    {"position_ms", player_get_position},
    {"duration_ms", player_get_duration},
    {"state", player_get_state},
    {"is_at_end", player_is_at_end},
    {"last_error", player_last_error},
    {"queue_clear", player_queue_clear},
    {"queue_add", player_queue_add},
    {"queue_set_current", player_queue_set_current},
    {"queue_current", player_queue_get_current},
    {"queue_next", player_queue_next},
    {"queue_previous", player_queue_previous},
    {"set_shuffle", player_set_shuffle},
    {"shuffle", player_get_shuffle},
    {"set_repeat", player_set_repeat},
    {"repeat", player_get_repeat},
    {nullptr, nullptr}
};

const luaL_Reg module_functions[] = {
    {"create_player", create_player},
    {"version", module_version},
    {nullptr, nullptr}
};

int open_void_module(lua_State* state)
{
    luaL_newmetatable(state, PLAYER_METATABLE);

    lua_pushcfunction(state, player_gc);
    lua_setfield(state, -2, "__gc");

    lua_newtable(state);
    luaL_setfuncs(state, player_methods, 0);
    lua_setfield(state, -2, "__index");

    luaL_newlib(state, module_functions);
    return 1;
}

} // namespace

void void_lua_register(lua_State* state)
{
    luaL_requiref(state, "void", open_void_module, 1);
    lua_pop(state, 1);
}

#ifndef VOID_LUA_H
#define VOID_LUA_H

struct lua_State;

/* Register the built-in 'void' module in an already-created Lua state. */
void void_lua_register(lua_State* state);

#endif

#include "void_performance.h"

#include <cstddef>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

static_assert(sizeof(vp_snapshot) == 56, "C/C++ performance snapshot size mismatch.");
static_assert(offsetof(vp_snapshot, cpu_usage_percent) == 0);
static_assert(offsetof(vp_snapshot, working_set_bytes) == 8);
static_assert(offsetof(vp_snapshot, managed_heap_bytes) == 16);
static_assert(offsetof(vp_snapshot, cache_reserved_bytes) == 24);
static_assert(offsetof(vp_snapshot, cache_limit_bytes) == 32);
static_assert(offsetof(vp_snapshot, active_disk_operations) == 40);
static_assert(offsetof(vp_snapshot, completed_disk_operations) == 48);

namespace {
int snapshot(lua_State* s) {
 vp_snapshot p{}; int rc=vp_capture(&p);
 if(rc){lua_pushnil(s);lua_pushfstring(s,"VOID Performance capture failed (%d)",rc);return 2;}
 lua_createtable(s,0,7);
 lua_pushnumber(s,p.cpu_usage_percent);lua_setfield(s,-2,"cpu_usage_percent");
 lua_pushinteger(s,p.working_set_bytes);lua_setfield(s,-2,"working_set_bytes");
 lua_pushinteger(s,p.managed_heap_bytes);lua_setfield(s,-2,"managed_heap_bytes");
 lua_pushinteger(s,p.cache_reserved_bytes);lua_setfield(s,-2,"cache_reserved_bytes");
 lua_pushinteger(s,p.cache_limit_bytes);lua_setfield(s,-2,"cache_limit_bytes");
 lua_pushinteger(s,p.active_disk_operations);lua_setfield(s,-2,"active_disk_operations");
 lua_pushinteger(s,p.completed_disk_operations);lua_setfield(s,-2,"completed_disk_operations");
 return 1;
}
int reserve_memory(lua_State* s){lua_Integer n=luaL_checkinteger(s,1);lua_pushboolean(s,n>=0&&vp_try_reserve_memory(n)==1);return 1;}
int release_memory(lua_State* s){lua_Integer n=luaL_checkinteger(s,1);int rc=vp_release_memory(n);lua_pushboolean(s,rc==0);if(rc){lua_pushfstring(s,"VOID Performance release failed (%d)",rc);return 2;}return 1;}
int version(lua_State* s){lua_pushliteral(s,"1.0.0-native-fallback");return 1;}
const luaL_Reg funcs[]={{"snapshot",snapshot},{"try_reserve_memory",reserve_memory},{"release_memory",release_memory},{"version",version},{nullptr,nullptr}};
int open_module(lua_State* s){luaL_newlib(s,funcs);return 1;}
}
void void_performance_register(lua_State* s){luaL_requiref(s,"performance",open_module,1);lua_pop(s,1);}

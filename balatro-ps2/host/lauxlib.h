#ifndef HOST_LAUXLIB_SHIM_H
#define HOST_LAUXLIB_SHIM_H
#include "lua.h"
int luaL_loadbufferx(lua_State *L, const char *buff, size_t sz, const char *name, const char *mode);
int luaL_loadfilex(lua_State *L, const char *filename, const char *mode);
lua_Number luaL_checknumber(lua_State *L, int arg);
lua_Number luaL_optnumber(lua_State *L, int arg, lua_Number def);
lua_Integer luaL_checkinteger(lua_State *L, int arg);
lua_Integer luaL_optinteger(lua_State *L, int arg, lua_Integer def);
const char *luaL_checklstring(lua_State *L, int arg, size_t *l);
int luaL_error(lua_State *L, const char *fmt, ...);
#define luaL_loadbuffer(L, s, sz, n) luaL_loadbufferx(L, s, sz, n, NULL)
#define luaL_loadfile(L, f) luaL_loadfilex(L, f, NULL)
#define luaL_checkstring(L, n) luaL_checklstring(L, (n), NULL)
#endif

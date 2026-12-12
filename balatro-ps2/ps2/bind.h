/* bind.h - exposes the MicroLua / uLibrary API the DS game expects to Lua. */
#ifndef BIND_H
#define BIND_H
#include "lua.h"

void bind_register(lua_State *L);     /* call after luaL_openlibs and pak_open */
void bind_set_layout(int mode);       /* 0 = stacked, fit height; 1 = stacked 1:1; 2 = side by side */
void bind_error_screen(const char *msg);  /* draws a plain error message (one frame) */

/* Runs index.lua of the DS port inside a fresh Lua state. Returns 0 when the game
 * quits normally. compat_paths (optional, PC harness only) are Lua files run before the prelude. */
int run_game(const char **compat_paths, int ncompat);
#endif

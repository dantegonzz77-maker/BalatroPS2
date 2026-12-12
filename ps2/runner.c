/* runner.c - creates the Lua state, loads the prelude from the pak and runs the
 * unmodified index.lua of the Balatro DS port. */
#include <stdio.h>
#include <string.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "bind.h"
#include "pak.h"
#include "platform.h"
#include "gfx.h"
#include "platform.h"

static void show_error(const char *msg)
{
    int i;
    plat_log("LUA ERROR: %s\n", msg);
    for (i = 0;; i++) {
        bind_error_screen(msg);
        if (plat_pad_read() & K_START) break;
        if (plat_headless() && i >= 2) break;
    }
}

int run_game(const char **compat_paths, int ncompat)
{
    lua_State *L = luaL_newstate();
    const PakEntry *e;
    int rc, i;
    if (!L) return 1;
    luaL_openlibs(L);
    bind_register(L);

    for (i = 0; i < ncompat; i++) {
        if (luaL_loadfile(L, compat_paths[i]) || lua_pcall(L, 0, 0, 0)) {
            show_error(lua_tostring(L, -1));
            lua_close(L);
            return 2;
        }
    }
    e = pak_find("ps2/prelude.lua");
    if (!e) { show_error("BALATRO.PAK has no ps2/prelude.lua (rebuild it with tools/pack_assets.py)"); lua_close(L); return 3; }
    if (luaL_loadbuffer(L, (const char *)pak_data(e), e->size, "=prelude") || lua_pcall(L, 0, 0, 0)) {
        show_error(lua_tostring(L, -1));
        lua_close(L);
        return 4;
    }

    lua_getglobal(L, "__traceback");            /* stack: handler */
    lua_getglobal(L, "dofile");
    lua_pushstring(L, "index.lua");
    rc = lua_pcall(L, 1, 0, 1);
    if (rc != 0) {
        const char *m = lua_tostring(L, -1);
        show_error(m ? m : "unknown error");
        lua_close(L);
        return 5;
    }
    lua_close(L);
    return 0;
}

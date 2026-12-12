/* bind.c - the DS platform API (screen.*, Image.*, Sound.*, ...) on top of gfx.h,
 * pak.h and snd.h.  Portable: the same file runs on the PS2 and in the PC harness.
 *
 * The game draws to two 256x192 "screens" (SCREEN_UP = 1, SCREEN_DOWN = 0).
 * Here both are placed on ONE TV picture, see bind_set_layout(). Coordinates
 * are transformed and clipped here, so back-ends only see final rectangles. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "gfx.h"
#include "pak.h"
#include "snd.h"
#include "platform.h"
#include "bind.h"

#define DS_W 256
#define DS_H 192
#define MAX_IMG 1024
#define FONT_W 6
#define FONT_H 11
#define LINE_H 9

typedef struct {
    int used, tex, w, h;
    int dw, dh;           /* size used when blitting (Image.scale) */
    int mirror_v;
    uint32_t tint;        /* 0xRRGGBB */
} Img;

typedef struct { float ox, oy, s; } Xf;

static Img g_img[MAX_IMG];
static int g_font;              /* handle (index + 1) of the font atlas, 0 = none */
static int g_alpha = 100;       /* 0..100, as screen.setAlpha */
static Xf  g_xf[2];             /* [0] = SCREEN_DOWN, [1] = SCREEN_UP */

/* ------------------------------------------------------------------ layout */

void bind_set_layout(int mode)
{
    float W = (float)be_width(), H = (float)be_height(), s;
    if (mode == 1) {                                   /* stacked, exact 1:1 pixels */
        s = 1.0f;
        g_xf[1].ox = g_xf[0].ox = (W - DS_W) / 2;
        g_xf[1].oy = (H - 2 * DS_H) / 2;
        g_xf[0].oy = g_xf[1].oy + DS_H;
    } else if (mode == 2) {                            /* side by side */
        s = W / (2.0f * DS_W);
        g_xf[1].ox = 0;
        g_xf[0].ox = DS_W * s;
        g_xf[1].oy = g_xf[0].oy = (H - DS_H * s) / 2;
    } else {                                           /* stacked, scaled to the TV height */
        s = H / (2.0f * DS_H);
        if (DS_W * s > W) s = W / (float)DS_W;
        g_xf[1].ox = g_xf[0].ox = (W - DS_W * s) / 2;
        g_xf[1].oy = (H - 2 * DS_H * s) / 2;
        g_xf[0].oy = g_xf[1].oy + DS_H * s;
    }
    g_xf[0].s = g_xf[1].s = s;
}

/* ------------------------------------------------------------------ helpers */

static uint32_t col_rgb(lua_Number c)
{
    uint32_t v = (uint32_t)(long long)c;
    uint32_t r = v & 31, g = (v >> 5) & 31, b = (v >> 10) & 31;
    return ((r * 255 / 31) << 16) | ((g * 255 / 31) << 8) | (b * 255 / 31);
}

static int alpha128(void) { return g_alpha <= 0 ? 0 : g_alpha >= 100 ? 128 : g_alpha * 128 / 100; }

static Img *get_img(lua_State *L, int arg)
{
    int h = (int)luaL_checkinteger(L, arg);
    if (h < 1 || h > MAX_IMG || !g_img[h - 1].used) luaL_error(L, "invalid image");
    return &g_img[h - 1];
}

/* Image from the pak -> new handle (1-based), 0 on failure. */
static int image_from_pak(const char *path)
{
    const PakEntry *e = pak_find(path);
    uint32_t *px;
    int i, n, h, tex;
    if (!e || e->kind == PAK_RAW || !e->w || !e->h) return 0;
    for (h = 0; h < MAX_IMG && g_img[h].used; h++) {}
    if (h == MAX_IMG) return 0;
    n = e->w * e->h;
    px = (uint32_t *)malloc((size_t)n * 4);
    if (!px) return 0;
    {
        const uint8_t *d = pak_data(e);
        if (e->kind == PAK_RGBA) {
            memcpy(px, d, (size_t)n * 4);
        } else {
            const uint8_t *pal = d, *idx = d + e->ncolors * 4;
            for (i = 0; i < n; i++) memcpy(&px[i], pal + idx[i] * 4, 4);
        }
    }
    tex = be_tex_new(e->w, e->h, px);
    free(px);
    if (!tex) return 0;
    g_img[h].used = 1; g_img[h].tex = tex;
    g_img[h].w = g_img[h].dw = e->w; g_img[h].h = g_img[h].dh = e->h;
    g_img[h].mirror_v = 0; g_img[h].tint = 0xFFFFFF;
    return h + 1;
}

/* Draw a source rectangle of an image at DS-screen coordinates, clipped to that screen. */
static void draw_img(int scr, const Img *im, float dx, float dy, float dw, float dh,
                     float su, float sv, float sw, float sh, int flip_v, uint32_t tint)
{
    const Xf *x = &g_xf[scr == 1 ? 1 : 0];
    float X0 = x->ox + dx * x->s, Y0 = x->oy + dy * x->s;
    float X1 = X0 + dw * x->s,    Y1 = Y0 + dh * x->s;
    float cx0 = x->ox, cy0 = x->oy, cx1 = x->ox + DS_W * x->s, cy1 = x->oy + DS_H * x->s;
    float u0 = su, u1 = su + sw, v0 = sv, v1 = sv + sh;
    float ow = X1 - X0, oh = Y1 - Y0, du, dv;
    if (flip_v) { float t = v0; v0 = v1; v1 = t; }
    if (ow <= 0 || oh <= 0) return;
    if (X1 <= cx0 || X0 >= cx1 || Y1 <= cy0 || Y0 >= cy1) return;
    du = u1 - u0; dv = v1 - v0;
    if (X0 < cx0) { u0 += du * (cx0 - X0) / ow; X0 = cx0; }
    if (X1 > cx1) { u1 -= du * (X1 - cx1) / ow; X1 = cx1; }
    if (Y0 < cy0) { v0 += dv * (cy0 - Y0) / oh; Y0 = cy0; }
    if (Y1 > cy1) { v1 -= dv * (Y1 - cy1) / oh; Y1 = cy1; }
    be_blit(im->tex, X0, Y0, X1, Y1, u0, v0, u1, v1, tint, alpha128());
}

static void draw_fill(int scr, float x0, float y0, float x1, float y1, uint32_t rgb)
{
    const Xf *x = &g_xf[scr == 1 ? 1 : 0];
    float X0, Y0, X1, Y1, cx1 = x->ox + DS_W * x->s, cy1 = x->oy + DS_H * x->s;
    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; }
    if (y1 < y0) { float t = y0; y0 = y1; y1 = t; }
    X0 = x->ox + x0 * x->s; X1 = x->ox + x1 * x->s;
    Y0 = x->oy + y0 * x->s; Y1 = x->oy + y1 * x->s;
    if (X0 < x->ox) X0 = x->ox;
    if (Y0 < x->oy) Y0 = x->oy;
    if (X1 > cx1) X1 = cx1;
    if (Y1 > cy1) Y1 = cy1;
    if (X1 <= X0 || Y1 <= Y0) return;
    be_fill(X0, Y0, X1, Y1, rgb, alpha128());
}

static void draw_text(int scr, float x, float y, const char *s, uint32_t rgb)
{
    const Img *f;
    if (!g_font) return;
    f = &g_img[g_font - 1];
    for (; *s; s++, x += FONT_W) {
        int c = (unsigned char)*s, i;
        if (c == ' ') continue;
        if (c < 32 || c > 126) c = '?';
        i = c - 32;
        draw_img(scr, f, x, y, FONT_W, FONT_H, (float)((i % 16) * FONT_W), (float)((i / 16) * FONT_H),
                 FONT_W, FONT_H, 0, rgb);
    }
}

/* ------------------------------------------------------------------ screen.* */

static int l_blit(lua_State *L)
{
    int scr = (int)luaL_checkinteger(L, 1);
    float x = (float)luaL_checknumber(L, 2), y = (float)luaL_checknumber(L, 3);
    Img *im = get_img(L, 4);
    float sx = 0, sy = 0, sw = (float)im->w, sh = (float)im->h;
    float dw = (float)im->dw, dh = (float)im->dh;
    if (lua_gettop(L) >= 8) {
        sx = (float)luaL_checknumber(L, 5); sy = (float)luaL_checknumber(L, 6);
        sw = (float)luaL_checknumber(L, 7); sh = (float)luaL_checknumber(L, 8);
        dw = sw * (float)im->dw / (float)im->w;
        dh = sh * (float)im->dh / (float)im->h;
    }
    draw_img(scr, im, x, y, dw, dh, sx, sy, sw, sh, im->mirror_v, im->tint);
    return 0;
}

static int l_print(lua_State *L)
{
    int scr = (int)luaL_checkinteger(L, 1);
    float x = (float)luaL_checknumber(L, 2), y = (float)luaL_checknumber(L, 3);
    const char *s = luaL_checkstring(L, 4);
    draw_text(scr, x, y, s, col_rgb(luaL_optnumber(L, 5, 65535)));
    return 0;
}

static int l_fill(lua_State *L)
{
    draw_fill((int)luaL_checkinteger(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3),
              (float)luaL_checknumber(L, 4), (float)luaL_checknumber(L, 5), col_rgb(luaL_checknumber(L, 6)));
    return 0;
}

static int l_rect(lua_State *L)       /* 1-pixel outline */
{
    int scr = (int)luaL_checkinteger(L, 1);
    float x0 = (float)luaL_checknumber(L, 2), y0 = (float)luaL_checknumber(L, 3);
    float x1 = (float)luaL_checknumber(L, 4), y1 = (float)luaL_checknumber(L, 5);
    uint32_t c = col_rgb(luaL_checknumber(L, 6));
    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; }
    if (y1 < y0) { float t = y0; y0 = y1; y1 = t; }
    draw_fill(scr, x0, y0, x1, y0 + 1, c);
    draw_fill(scr, x0, y1 - 1, x1, y1, c);
    draw_fill(scr, x0, y0, x0 + 1, y1, c);
    draw_fill(scr, x1 - 1, y0, x1, y1, c);
    return 0;
}

static int l_line(lua_State *L)       /* Bresenham, one DS pixel per step */
{
    int scr = (int)luaL_checkinteger(L, 1);
    int x0 = (int)luaL_checknumber(L, 2), y0 = (int)luaL_checknumber(L, 3);
    int x1 = (int)luaL_checknumber(L, 4), y1 = (int)luaL_checknumber(L, 5);
    uint32_t c = col_rgb(luaL_checknumber(L, 6));
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, guard = 2000;
    for (;;) {
        draw_fill(scr, (float)x0, (float)y0, (float)x0 + 1, (float)y0 + 1, c);
        if ((x0 == x1 && y0 == y1) || --guard == 0) break;
        {
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }
    return 0;
}

static int l_setalpha(lua_State *L) { g_alpha = (int)luaL_checknumber(L, 1); return 0; }

static int l_textbox(lua_State *L)    /* simple word-less wrap, used for error messages */
{
    int scr = (int)luaL_checkinteger(L, 1);
    int x0 = (int)luaL_checknumber(L, 2), y0 = (int)luaL_checknumber(L, 3);
    int x1 = (int)luaL_checknumber(L, 4), y1 = (int)luaL_checknumber(L, 5);
    const char *s = luaL_checkstring(L, 6);
    uint32_t c = col_rgb(luaL_optnumber(L, 7, 65535));
    plat_log("drawTextBox: %s\n", s);       /* the game uses it to show Lua errors */
    int per = (x1 - x0) / FONT_W, col = 0, y = y0;
    char line[128];
    if (per < 1) per = 1;
    if (per > 120) per = 120;
    for (;; s++) {
        if (*s == '\n' || *s == 0 || col == per) {
            line[col] = 0;
            if (y + LINE_H <= y1) draw_text(scr, (float)x0, (float)y, line, c);
            y += LINE_H; col = 0;
            if (*s == 0) break;
            if (*s == '\n') continue;
        }
        line[col++] = *s;
    }
    return 0;
}

/* ------------------------------------------------------------------ Image.* */

static int l_image_load(lua_State *L)
{
    const char *path = luaL_checkstring(L, 1);
    int h = image_from_pak(path);
    if (!h) return luaL_error(L, "cannot load image %s", path);
    lua_pushinteger(L, h);
    return 1;
}

static int l_image_destroy(lua_State *L)
{
    int h = (int)luaL_optinteger(L, 1, 0);
    if (h >= 1 && h <= MAX_IMG && g_img[h - 1].used) {
        be_tex_free(g_img[h - 1].tex);
        memset(&g_img[h - 1], 0, sizeof g_img[h - 1]);
    }
    return 0;
}

static int l_image_tint(lua_State *L)  { get_img(L, 1)->tint = col_rgb(luaL_checknumber(L, 2)); return 0; }
static int l_image_mirrorv(lua_State *L) { get_img(L, 1)->mirror_v = lua_toboolean(L, 2); return 0; }
static int l_image_nop(lua_State *L)   { (void)L; return 0; }

static int l_image_scale(lua_State *L)
{
    Img *im = get_img(L, 1);
    im->dw = (int)luaL_checknumber(L, 2);
    im->dh = (int)luaL_checknumber(L, 3);
    return 0;
}

/* ------------------------------------------------------------------ frame, pad, time */

static int l_start(lua_State *L) { (void)L; be_frame_begin(); return 0; }
static int l_stop(lua_State *L)  { (void)L; be_frame_end(); snd_pump(); return 0; }
static int l_render(lua_State *L) { be_frame_end(); snd_pump(); be_frame_begin(); (void)L; return 0; }
static int l_pad(lua_State *L)   { lua_pushnumber(L, (lua_Number)plat_pad_read()); return 1; }
static int l_ms(lua_State *L)    { lua_pushnumber(L, (lua_Number)plat_ms()); return 1; }
static int l_layout(lua_State *L) { bind_set_layout((int)luaL_checknumber(L, 1)); return 0; }
static int l_log(lua_State *L)   { plat_log("%s", luaL_checkstring(L, 1)); return 0; }
static int l_savepath(lua_State *L) { lua_pushstring(L, plat_save_path()); return 1; }

static int l_readscript(lua_State *L)
{
    const PakEntry *e = pak_find(luaL_checkstring(L, 1));
    if (!e || e->kind != PAK_RAW) { lua_pushnil(L); return 1; }
    lua_pushlstring(L, (const char *)pak_data(e), e->size);
    return 1;
}

static int l_imgcount(lua_State *L)
{
    int i, n = 0;
    for (i = 0; i < MAX_IMG; i++) n += g_img[i].used;
    lua_pushinteger(L, n);
    return 1;
}

/* ------------------------------------------------------------------ Sound.* */

static int l_snd_loadbank(lua_State *L)  { (void)L; snd_load_bank(); return 0; }
static int l_snd_unloadbank(lua_State *L){ (void)L; snd_unload_bank(); return 0; }
static int l_snd_load(lua_State *L)      { snd_load((int)luaL_checknumber(L, 1)); return 0; }
static int l_snd_unload(lua_State *L)    { snd_unload((int)luaL_checknumber(L, 1)); return 0; }
static int l_snd_start(lua_State *L)     { lua_pushinteger(L, snd_start((int)luaL_checknumber(L, 1))); return 1; }
static int l_snd_stop(lua_State *L)      { snd_stop((int)luaL_checknumber(L, 1)); return 0; }
static int l_snd_vol(lua_State *L)       { snd_volume((int)luaL_checknumber(L, 1), (int)luaL_checknumber(L, 2)); return 0; }
static int l_snd_pitch(lua_State *L)     { snd_pitch((int)luaL_checknumber(L, 1), (int)luaL_checknumber(L, 2)); return 0; }

/* ------------------------------------------------------------------ registration */

static void reg(lua_State *L, const char *tbl, const char *name, lua_CFunction f)
{
    if (tbl) {
        lua_getglobal(L, tbl);
        if (lua_type(L, -1) != LUA_TTABLE) {
            lua_pop(L, 1);
            lua_newtable(L);
            lua_pushvalue(L, -1);
            lua_setglobal(L, tbl);
        }
        lua_pushcfunction(L, f);
        lua_setfield(L, -2, name);
        lua_pop(L, 1);
    } else {
        lua_pushcfunction(L, f);
        lua_setglobal(L, name);
    }
}

void bind_register(lua_State *L)
{
    bind_set_layout(0);
    g_font = image_from_pak("ps2/font6x11.png");

    reg(L, "screen", "blit", l_blit);
    reg(L, "screen", "print", l_print);
    reg(L, "screen", "drawFillRect", l_fill);
    reg(L, "screen", "drawRect", l_rect);
    reg(L, "screen", "drawLine", l_line);
    reg(L, "screen", "setAlpha", l_setalpha);
    reg(L, "screen", "drawTextBox", l_textbox);

    reg(L, "Image", "load", l_image_load);
    reg(L, "Image", "destroy", l_image_destroy);
    reg(L, "Image", "setTint", l_image_tint);
    reg(L, "Image", "scale", l_image_scale);
    reg(L, "Image", "mirrorV", l_image_mirrorv);
    reg(L, "Image", "mirrorH", l_image_nop);
    reg(L, "Image", "rotate", l_image_nop);

    reg(L, "Sound", "loadBank", l_snd_loadbank);
    reg(L, "Sound", "unloadBank", l_snd_unloadbank);
    reg(L, "Sound", "loadSFX", l_snd_load);
    reg(L, "Sound", "unloadSFX", l_snd_unload);
    reg(L, "Sound", "startSFX", l_snd_start);
    reg(L, "Sound", "stopSFX", l_snd_stop);
    reg(L, "Sound", "setSFXVolume", l_snd_vol);
    reg(L, "Sound", "setSFXPitch", l_snd_pitch);

    reg(L, NULL, "startDrawing", l_start);
    reg(L, NULL, "stopDrawing", l_stop);
    reg(L, NULL, "render", l_render);
    reg(L, NULL, "__pad", l_pad);
    reg(L, NULL, "__ms", l_ms);
    reg(L, NULL, "__layout", l_layout);
    reg(L, NULL, "__log", l_log);
    reg(L, NULL, "__savepath", l_savepath);
    reg(L, NULL, "__readscript", l_readscript);
    reg(L, NULL, "__imgcount", l_imgcount);
    be_frame_begin();                 /* the game draws its first frame before calling startDrawing */
}

void bind_error_screen(const char *msg)
{
    char line[96];
    int y = 8, n = 0;
    be_frame_begin();
    draw_fill(0, 0, 0, DS_W, DS_H, 0x601010);
    draw_fill(1, 0, 0, DS_W, DS_H, 0x601010);
    draw_text(1, 4, 4, "Error (please report):", 0xFFFFFF);
    for (; ; msg++) {
        if (*msg == '\n' || *msg == 0 || n == 40) {
            line[n] = 0;
            draw_text(1, 4, (float)(y += LINE_H + 1), line, 0xFFE0A0);
            n = 0;
            if (*msg == 0 || y > DS_H - 20) break;
            if (*msg == '\n') continue;
        }
        line[n++] = *msg;
    }
    draw_text(0, 4, 4, "Press START to quit", 0xFFFFFF);
    be_frame_end();
}

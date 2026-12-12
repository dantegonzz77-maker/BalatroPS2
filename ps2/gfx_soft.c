/* gfx_soft.c - software back-end for the PC test harness (same gfx.h contract as gfx_gskit.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include "gfx.h"
#include "host.h"

#define W 640
#define H 448
#define MAXTEX 4096

static uint8_t g_fb[W * H * 3];
typedef struct { int used, w, h; uint32_t *px; } STex;
static STex g_tex[MAXTEX];
static int g_frames;

int be_init(void) { return 0; }
void be_shutdown(void) {}
int be_width(void) { return W; }
int be_height(void) { return H; }

void be_frame_begin(void)
{
    int i;
    for (i = 0; i < W * H; i++) { g_fb[i * 3] = 0x22; g_fb[i * 3 + 1] = 0x48; g_fb[i * 3 + 2] = 0x39; }
}

void be_frame_end(void)
{
    g_frames++;
    host_frame_hook(g_frames);
}

int be_tex_new(int w, int h, const uint32_t *rgba)
{
    int i;
    for (i = 1; i < MAXTEX && g_tex[i].used; i++) {}
    if (i == MAXTEX) return 0;
    g_tex[i].px = (uint32_t *)malloc((size_t)w * h * 4);
    if (!g_tex[i].px) return 0;
    memcpy(g_tex[i].px, rgba, (size_t)w * h * 4);
    g_tex[i].w = w; g_tex[i].h = h; g_tex[i].used = 1;
    return i;
}

void be_tex_free(int t)
{
    if (t > 0 && t < MAXTEX && g_tex[t].used) { free(g_tex[t].px); memset(&g_tex[t], 0, sizeof g_tex[t]); }
}

static void put(int x, int y, int r, int g, int b, int a)    /* a = 0..128 */
{
    uint8_t *p;
    if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
    p = &g_fb[(y * W + x) * 3];
    p[0] = (uint8_t)(p[0] + ((r - p[0]) * a) / 128);
    p[1] = (uint8_t)(p[1] + ((g - p[1]) * a) / 128);
    p[2] = (uint8_t)(p[2] + ((b - p[2]) * a) / 128);
}

void be_fill(float x0, float y0, float x1, float y1, uint32_t rgb, int alpha)
{
    int ix0 = (int)floorf(x0 + 0.5f), ix1 = (int)floorf(x1 + 0.5f);
    int iy0 = (int)floorf(y0 + 0.5f), iy1 = (int)floorf(y1 + 0.5f), x, y;
    for (y = iy0; y < iy1; y++)
        for (x = ix0; x < ix1; x++)
            put(x, y, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, alpha);
}

void be_blit(int t, float dx0, float dy0, float dx1, float dy1,
             float u0, float v0, float u1, float v1, uint32_t tint, int alpha)
{
    const STex *tx;
    int ix0 = (int)floorf(dx0 + 0.5f), ix1 = (int)floorf(dx1 + 0.5f);
    int iy0 = (int)floorf(dy0 + 0.5f), iy1 = (int)floorf(dy1 + 0.5f), x, y;
    int tr = (tint >> 16) & 255, tg = (tint >> 8) & 255, tb = tint & 255;
    float su, sv;
    if (t <= 0 || t >= MAXTEX || !g_tex[t].used || dx1 <= dx0 || dy1 <= dy0) return;
    tx = &g_tex[t];
    su = (u1 - u0) / (dx1 - dx0);
    sv = (v1 - v0) / (dy1 - dy0);
    for (y = iy0; y < iy1; y++) {
        int ty = (int)floorf(v0 + ((float)y + 0.5f - dy0) * sv);
        if (ty < 0) ty = 0;
        if (ty >= tx->h) ty = tx->h - 1;
        for (x = ix0; x < ix1; x++) {
            int tcx = (int)floorf(u0 + ((float)x + 0.5f - dx0) * su);
            uint32_t p;
            int a;
            if (tcx < 0) tcx = 0;
            if (tcx >= tx->w) tcx = tx->w - 1;
            p = tx->px[ty * tx->w + tcx];
            a = (int)(((p >> 24) & 255) * alpha / 255);
            put(x, y, (int)(p & 255) * tr / 255, (int)((p >> 8) & 255) * tg / 255, (int)((p >> 16) & 255) * tb / 255, a);
        }
    }
}

int be_soft_save_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(g_fb, 1, sizeof g_fb, f);
    fclose(f);
    return 0;
}

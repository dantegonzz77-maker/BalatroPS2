/* gfx_gskit.c - Graphics Synthesizer back-end (gsKit) for the real PS2.
 *
 * NOT TESTED ON HARDWARE (no PS2 toolchain where this was written): the logic is
 * simple, but the gsKit calls follow its public examples from memory. If the first
 * build or boot fails, this file and main_ps2.c are the two places to look.
 *
 * Design:
 *   - framebuffer 16-bit (RGBA5551, like the DS), no Z buffer, double buffered
 *   - the game's pictures are kept in EE RAM as RGBA8888 padded to power-of-two and
 *     uploaded to VRAM the first time they are drawn; if VRAM fills up, the queue is
 *     flushed, VRAM is cleared and textures simply get re-uploaded on demand
 *   - alpha: texture alpha * vertex alpha (0x80 = 1.0 on the GS), blended with the
 *     frame buffer (standard "source over" blend)                                   */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <kernel.h>
#include <gsKit.h>
#include <dmaKit.h>
#include "gfx.h"

#define MAXTEX 768

typedef struct {
    int       used, w, h, pw, ph;
    uint32_t *pix;          /* pw*ph RGBA8888, alpha in GS scale (0x80 = opaque) */
    GSTEXTURE t;
    unsigned  epoch;        /* VRAM generation this texture was uploaded in (0 = never) */
} Tex;

static GSGLOBAL *gs;
static Tex       g_tex[MAXTEX];
static unsigned  g_epoch = 1;
static u64       g_bg;

int be_init(void)
{
    gs = gsKit_init_global();
    if (!gs) return -1;
    gs->PSM = GS_PSM_CT16;
    gs->PSMZ = GS_PSMZ_16S;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->DoubleBuffering = GS_SETTING_ON;
    gs->PrimAlphaEnable = GS_SETTING_ON;

    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8,
                1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_primalpha(gs, GS_BLEND_BACK2FRONT, 0);
    g_bg = GS_SETREG_RGBAQ(0x22, 0x48, 0x39, 0x80, 0x00);
    return 0;
}

void be_shutdown(void) {}
int  be_width(void)  { return gs->Width; }
int  be_height(void) { return gs->Height; }

void be_frame_begin(void)
{
    gsKit_set_primalpha(gs, GS_BLEND_BACK2FRONT, 0);
    gsKit_clear(gs, g_bg);
}

void be_frame_end(void)
{
    /* If the picture stays black/frozen, try the other order (see README, "Si algo falla"):
     *   gsKit_sync_flip(gs); gsKit_queue_exec(gs);                                        */
    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
}

/* ------------------------------------------------------------------ textures */

int be_tex_new(int w, int h, const uint32_t *rgba)
{
    int id, pw = 8, ph = 8, x, y;
    Tex *t;
    for (id = 1; id < MAXTEX && g_tex[id].used; id++) {}
    if (id == MAXTEX) return 0;
    while (pw < w) pw <<= 1;
    while (ph < h) ph <<= 1;
    t = &g_tex[id];
    memset(t, 0, sizeof *t);
    t->pix = (uint32_t *)memalign(128, (size_t)pw * ph * 4);
    if (!t->pix) return 0;
    memset(t->pix, 0, (size_t)pw * ph * 4);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            uint32_t p = rgba[y * w + x];
            uint32_t a = (((p >> 24) & 255) * 128 + 127) / 255;      /* 0..255 -> 0..0x80 */
            t->pix[y * pw + x] = (a << 24) | (p & 0x00FFFFFF);
        }
    FlushCache(0);                                                  /* write the data cache back before DMA */
    t->used = 1; t->w = w; t->h = h; t->pw = pw; t->ph = ph;
    t->t.Width = pw;
    t->t.Height = ph;
    t->t.PSM = GS_PSM_CT32;
    t->t.Mem = (void *)t->pix;
    t->t.Filter = GS_FILTER_NEAREST;
    return id;
}

void be_tex_free(int id)
{
    if (id > 0 && id < MAXTEX && g_tex[id].used) {
        free(g_tex[id].pix);
        memset(&g_tex[id], 0, sizeof g_tex[id]);
    }
}

static void vram_flush(void)
{
    gsKit_queue_exec(gs);       /* draw what is queued so far ... */
    gsKit_finish();             /* ... wait until the GS is done with it ... */
    gsKit_vram_clear(gs);       /* ... then every texture has to be uploaded again */
    g_epoch++;
}

static int tex_bind(Tex *t)
{
    u32 size, addr;
    if (t->epoch == g_epoch) return 1;
    size = gsKit_texture_size(t->pw, t->ph, GS_PSM_CT32);
    addr = gsKit_vram_alloc(gs, size, GSKIT_ALLOC_USERBUFFER);
    if (addr == GSKIT_ALLOC_ERROR) {
        vram_flush();
        addr = gsKit_vram_alloc(gs, size, GSKIT_ALLOC_USERBUFFER);
        if (addr == GSKIT_ALLOC_ERROR) return 0;
    }
    t->t.Vram = addr;
    gsKit_texture_upload(gs, &t->t);
    t->epoch = g_epoch;
    return 1;
}

/* ------------------------------------------------------------------ drawing */

void be_fill(float x0, float y0, float x1, float y1, uint32_t rgb, int alpha)
{
    gsKit_prim_sprite(gs, x0, y0, x1, y1, 1,
                      GS_SETREG_RGBAQ((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, alpha, 0x00));
}

void be_blit(int id, float dx0, float dy0, float dx1, float dy1,
             float u0, float v0, float u1, float v1, uint32_t tint, int alpha)
{
    Tex *t;
    u64 col;
    if (id <= 0 || id >= MAXTEX || !g_tex[id].used) return;
    t = &g_tex[id];
    if (!tex_bind(t)) return;
    /* modulate: 0x80 = 1.0, so a white tint (255) maps to 0x80 */
    col = GS_SETREG_RGBAQ((((tint >> 16) & 255) * 128) / 255, (((tint >> 8) & 255) * 128) / 255,
                          ((tint & 255) * 128) / 255, alpha, 0x00);
    gsKit_prim_sprite_texture(gs, &t->t, dx0, dy0, u0, v0, dx1, dy1, u1, v1, 1, col);
}

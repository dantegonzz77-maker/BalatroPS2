/* gfx.h - tiny rendering back-end interface.
 *   gfx_gskit.c : PS2 Graphics Synthesizer (gsKit)
 *   gfx_soft.c  : software renderer used by the PC test harness
 * All coordinates are framebuffer pixels (floats), already clipped by bind.c. */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>

int  be_init(void);                 /* 0 = ok */
void be_shutdown(void);
int  be_width(void);
int  be_height(void);
void be_frame_begin(void);          /* clear the background */
void be_frame_end(void);            /* submit + wait for vblank + flip */

/* RGBA8888 pixels (R in the lowest byte), w*h of them. Returns handle > 0, or 0. */
int  be_tex_new(int w, int h, const uint32_t *rgba);
void be_tex_free(int tex);

/* rgb = 0xRRGGBB, alpha = 0..128 (128 = opaque) */
void be_fill(float x0, float y0, float x1, float y1, uint32_t rgb, int alpha);
void be_blit(int tex, float dx0, float dy0, float dx1, float dy1,
             float u0, float v0, float u1, float v1,    /* texel units; v0 > v1 = flipped */
             uint32_t tint_rgb, int alpha);
#endif

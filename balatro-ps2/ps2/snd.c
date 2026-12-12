#include <stdio.h>
#include <string.h>
#include "snd.h"
#include "pak.h"
#include "platform.h"

#define NL 8

typedef struct {
    const int8_t *data;
    int       n;          /* samples */
    int       base;       /* playback rate at pitch 1024 (Hz) */
    int       loaded, active, vol, pitch;
    int64_t   pos16;      /* sample index in 16.16 fixed point */
    int64_t   step16;     /* per output frame */
} Voice;

static Voice    v[NL];
static int      g_audio_ok;
static uint32_t g_last_ms, g_rem, g_prefill;

static void recalc(Voice *s)
{
    /* step = base * pitch/1024 / OUT_RATE samples, in 16.16 */
    s->step16 = ((int64_t)s->base * s->pitch * 64) / SND_OUT_RATE;
}

int snd_load_bank(void)
{
    g_audio_ok = (plat_audio_init(SND_OUT_RATE) == 0);
    g_last_ms = plat_ms();
    g_rem = 0;
    g_prefill = 1;
    return 0;
}

int snd_load(int i)
{
    char name[32];
    const PakEntry *e;
    if (i < 0 || i >= NL) return 0;
    snprintf(name, sizeof name, "music/layer%d.s8", i);
    e = pak_find(name);
    if (!e) return 0;
    memset(&v[i], 0, sizeof v[i]);
    v[i].data = (const int8_t *)pak_data(e);
    v[i].n = (int)e->size;
    v[i].base = e->ncolors ? e->ncolors : 8192;
    v[i].pitch = 1024;
    v[i].loaded = 1;
    recalc(&v[i]);
    return 1;
}

int snd_start(int i)
{
    if (i < 0 || i >= NL || !v[i].loaded) return 0;
    v[i].active = 1;
    v[i].pos16 = 0;
    return i + 1;
}

void snd_volume(int h, int vol)
{
    if (h < 1 || h > NL) return;
    if (vol < 0) vol = 0;
    if (vol > 255) vol = 255;
    v[h - 1].vol = vol;
}

void snd_pitch(int h, int p)
{
    if (h < 1 || h > NL || p < 16) return;
    v[h - 1].pitch = p;
    recalc(&v[h - 1]);
}

void snd_stop(int h) { if (h >= 1 && h <= NL) v[h - 1].active = 0; }
void snd_unload(int i) { if (i >= 0 && i < NL) memset(&v[i], 0, sizeof v[i]); }
void snd_unload_bank(void) { int i; for (i = 0; i < NL; i++) memset(&v[i], 0, sizeof v[i]); }

void snd_render(int16_t *out, int frames)
{
    int i, k;
    for (i = 0; i < frames; i++) {
        int sum = 0;
        for (k = 0; k < NL; k++) {
            Voice *s = &v[k];
            if (!s->active) continue;
            if (s->vol) {                               /* silent layers still advance: they stay in sync */
                int p = (int)(s->pos16 >> 16);
                int frac = (int)(s->pos16 & 0xFFFF);
                int p2 = (p + 1 >= s->n) ? 0 : p + 1;
                int a = s->data[p], b = s->data[p2];
                int smp256 = a * 256 + (((b - a) * frac) >> 8);
                sum += (smp256 * s->vol) >> 8;
            }
            s->pos16 += s->step16;
            if ((s->pos16 >> 16) >= s->n) s->pos16 -= (int64_t)s->n << 16;
        }
        if (sum > 32767) sum = 32767;
        if (sum < -32768) sum = -32768;
        out[i] = (int16_t)sum;
    }
}

void snd_pump(void)
{
    uint32_t now = plat_ms(), dt, total;
    int16_t buf[1024];
    if (!g_audio_ok) { g_last_ms = now; return; }
    dt = now - g_last_ms;
    g_last_ms = now;
    if (dt > 100) dt = 100;                             /* a long hitch must not burst audio */
    total = dt * SND_OUT_RATE + g_rem;
    g_rem = total % 1000;
    total /= 1000;
    if (g_prefill) { total += SND_OUT_RATE / 12; g_prefill = 0; }   /* ~80 ms head start */
    while (total) {
        int n = total > 1024 ? 1024 : (int)total;
        snd_render(buf, n);
        plat_audio_write(buf, n);
        total -= (uint32_t)n;
    }
}

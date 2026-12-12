/* host_main.c - PC test harness: runs the REAL index.lua of the DS port through the
 * same bind.c / pak.c / snd.c that the PS2 build uses, with a software renderer and
 * scripted pad input, and writes screenshots (PPM) at chosen frames.
 *
 *   hostrun --pak BALATRO.PAK --compat host/compat54.lua --frames 600 \
 *           --press 40:A --shot 30:title.ppm --wav music.wav
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "platform.h"
#include "gfx.h"
#include "pak.h"
#include "bind.h"
#include "snd.h"
#include "host.h"

static int g_frame, g_max_frames;
static char g_base[512] = "/tmp/balatro_host/";
typedef struct { int frame; uint32_t mask; } KeyEv;
typedef struct { int frame; char path[256]; } Shot;
static KeyEv g_keys[512]; static int g_nkeys;
static Shot  g_shots[128]; static int g_nshots;
static unsigned g_fuzz;     /* 0 = off */
static FILE *g_wav; static long g_wav_samples; static long g_audio_frames; static int g_peak;

static uint32_t key_mask(const char *names)
{
    static const struct { const char *n; uint32_t m; } tab[] = {
        {"Up", K_UP}, {"Down", K_DOWN}, {"Left", K_LEFT}, {"Right", K_RIGHT},
        {"A", K_A}, {"B", K_B}, {"X", K_X}, {"Y", K_Y}, {"L", K_L}, {"R", K_R},
        {"Start", K_START}, {"Select", K_SELECT}, {"L2", K_L2}, {"R2", K_R2} };
    char buf[128], *tok;
    uint32_t m = 0;
    size_t i;
    strncpy(buf, names, sizeof buf - 1); buf[sizeof buf - 1] = 0;
    for (tok = strtok(buf, "+"); tok; tok = strtok(NULL, "+"))
        for (i = 0; i < sizeof tab / sizeof tab[0]; i++)
            if (!strcmp(tok, tab[i].n)) m |= tab[i].m;
    return m;
}

uint32_t plat_pad_read(void)
{
    uint32_t m = 0;
    int i;
    if (g_fuzz) {                       /* random button mashing, 1 new choice every 4 frames */
        unsigned x = g_fuzz ^ (unsigned)(g_frame / 4) * 2654435761u;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        if (x % 3) {
            static const uint32_t pool[] = { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_A, K_A, K_B,
                                             K_X, K_Y, K_L, K_R, K_SELECT };
            m = pool[(x >> 4) % (sizeof pool / sizeof pool[0])];
        }
        return m;
    }
    for (i = 0; i < g_nkeys; i++)
        if (g_frame >= g_keys[i].frame && g_frame < g_keys[i].frame + 3) m |= g_keys[i].mask;
    return m;
}
uint32_t plat_ms(void) { return (uint32_t)g_frame * 17u; }
const char *plat_save_path(void) { return g_base; }
int plat_headless(void) { return 1; }
void plat_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); }

static void wav_header(FILE *f, long samples)
{
    unsigned rate = SND_OUT_RATE, byte_rate = rate * 2, data = (unsigned)(samples * 2), riff = 36 + data;
    unsigned short fmt = 1, ch = 1, align = 2, bits = 16;
    unsigned fmtlen = 16;
    fseek(f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtlen, 4, 1, f);
    fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f); fwrite(&byte_rate, 4, 1, f);
    fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
}
int plat_audio_init(int rate) { (void)rate; return 0; }
void plat_audio_write(const int16_t *pcm, int frames)
{
    int i;
    g_audio_frames += frames;
    for (i = 0; i < frames; i++) { int a = pcm[i] < 0 ? -pcm[i] : pcm[i]; if (a > g_peak) g_peak = a; }
    if (g_wav) { fwrite(pcm, 2, (size_t)frames, g_wav); g_wav_samples += frames; }
}

void host_frame_hook(int frame)
{
    int i;
    g_frame = frame;
    for (i = 0; i < g_nshots; i++)
        if (g_shots[i].frame == frame) { be_soft_save_ppm(g_shots[i].path); fprintf(stderr, "shot %s (frame %d)\n", g_shots[i].path, frame); }
    if (g_max_frames && frame >= g_max_frames) {
        fprintf(stderr, "stopped after %d frames; audio frames=%ld peak=%d\n", frame, g_audio_frames, g_peak);
        if (g_wav) { wav_header(g_wav, g_wav_samples); fclose(g_wav); }
        exit(0);
    }
}

int main(int argc, char **argv)
{
    const char *pak = "BALATRO.PAK", *compat[4] = {0}, *wav = NULL;
    int ncompat = 0;
    char path[600];
    int i, rc;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--pak") && i + 1 < argc) pak = argv[++i];
        else if (!strcmp(argv[i], "--compat") && i + 1 < argc && ncompat < 4) compat[ncompat++] = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) g_max_frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--base") && i + 1 < argc) { strncpy(g_base, argv[++i], 500); }
        else if (!strcmp(argv[i], "--fuzz") && i + 1 < argc) g_fuzz = (unsigned)atoi(argv[++i]) | 1u;
        else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wav = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc && g_nshots < 128) {
            char *c = strchr(argv[++i], ':');
            if (c) { *c = 0; g_shots[g_nshots].frame = atoi(argv[i]); strncpy(g_shots[g_nshots].path, c + 1, 255); g_nshots++; }
        } else if (!strcmp(argv[i], "--press") && i + 1 < argc && g_nkeys < 512) {
            char *c = strchr(argv[++i], ':');
            if (c) { *c = 0; g_keys[g_nkeys].frame = atoi(argv[i]); g_keys[g_nkeys].mask = key_mask(c + 1); g_nkeys++; }
        }
    }
    snprintf(path, sizeof path, "mkdir -p %s", g_base);
    if (system(path)) {}
    if (wav) { g_wav = fopen(wav, "wb"); if (g_wav) wav_header(g_wav, 0); }
    if (be_init()) { fprintf(stderr, "gfx init failed\n"); return 1; }
    if (pak_open(pak)) { fprintf(stderr, "cannot open %s\n", pak); return 1; }
    rc = run_game(compat, ncompat);
    fprintf(stderr, "run_game returned %d after %d frames\n", rc, g_frame);
    if (g_wav) { wav_header(g_wav, g_wav_samples); fclose(g_wav); }
    return rc;
}

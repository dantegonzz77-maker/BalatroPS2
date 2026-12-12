/* main_ps2.c - PlayStation 2 entry point: IOP drivers, DualShock 2, audio, file paths.
 *
 * NOT TESTED ON HARDWARE. Two ways to get the drivers up:
 *   - default: ps2sdk's "ps2_drivers" helpers (ps2_all_drivers.h), as SDL2-PS2 does
 *   - -DNO_PS2_DRIVERS: only ROM modules (pad + memory card); no USB, no audio
 * Boot modes (decided from argv[0]):
 *   cdrom0:  -> started from the ISO (OPL / burned disc): the IOP is NOT reset, the
 *               PAK is read from the disc, saves go to memory card 0 (mc0:/BALATRO/)
 *   other    -> started as an ELF (OPL "Apps", uLaunchELF, mass:/...): the IOP is reset,
 *               USB + memory card drivers are loaded, PAK and saves sit next to the ELF */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <iopcontrol.h>
#include <sbv_patches.h>
#include <libpad.h>
#include <debug.h>

#include "platform.h"
#include "gfx.h"
#include "pak.h"
#include "bind.h"
#include "snd.h"

#if !defined(NO_PS2_DRIVERS) && defined(__has_include)
#  if __has_include(<ps2_all_drivers.h>)
#    include <ps2_all_drivers.h>
#    define HAVE_PS2_DRIVERS 1
#  endif
#endif
#if defined(__has_include)
#  if __has_include(<audsrv.h>)
#    include <audsrv.h>
#    define HAVE_AUDSRV 1
#  endif
#endif

static char g_pak[256], g_save[256];
static int  g_disc;
static char g_padbuf[256] __attribute__((aligned(64)));
static int  g_pad_ok;
static uint32_t g_last_pad;

/* ------------------------------------------------------------------ platform API */

uint32_t plat_ms(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint32_t)(tv.tv_sec * 1000u + tv.tv_usec / 1000u);
}

const char *plat_save_path(void) { return g_save; }
int plat_headless(void) { return 0; }
void plat_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vprintf(fmt, ap); va_end(ap); }

uint32_t plat_pad_read(void)
{
    struct padButtonStatus b;
    uint32_t p, m = 0;
    int st;
    if (!g_pad_ok) return 0;
    st = padGetState(0, 0);
    if (st != PAD_STATE_STABLE && st != PAD_STATE_FINDCTP1) return g_last_pad;
    if (padRead(0, 0, &b) == 0) return g_last_pad;
    p = 0xFFFFu ^ b.btns;                                   /* libpad: 0 = pressed */
    if (p & PAD_UP) m |= K_UP;
    if (p & PAD_DOWN) m |= K_DOWN;
    if (p & PAD_LEFT) m |= K_LEFT;
    if (p & PAD_RIGHT) m |= K_RIGHT;
    if (p & PAD_CROSS) m |= K_A;                            /* Cross = A */
    if (p & PAD_CIRCLE) m |= K_B;                           /* Circle = B */
    if (p & PAD_TRIANGLE) m |= K_X;                         /* Triangle = X */
    if (p & PAD_SQUARE) m |= K_Y;                           /* Square = Y */
    if (p & PAD_L1) m |= K_L;
    if (p & PAD_R1) m |= K_R;
    if (p & PAD_START) m |= K_START;
    if (p & PAD_SELECT) m |= K_SELECT;
    if (p & PAD_L2) m |= K_L2;
    if (p & PAD_R2) m |= K_R2;
    if ((b.mode >> 4) == 0x07) {                            /* analog mode: left stick -> arrows */
        if (b.ljoy_h < 64) m |= K_LEFT;
        if (b.ljoy_h > 192) m |= K_RIGHT;
        if (b.ljoy_v < 64) m |= K_UP;
        if (b.ljoy_v > 192) m |= K_DOWN;
    }
    g_last_pad = m;
    return m;
}

int plat_audio_init(int rate)
{
#ifdef HAVE_AUDSRV
    audsrv_fmt_t fmt;
    if (audsrv_init() != 0) return -1;
    memset(&fmt, 0, sizeof fmt);
    fmt.bits = 16;
    fmt.freq = rate;
    fmt.channels = 1;
    if (audsrv_set_format(&fmt) != 0) return -1;
    audsrv_set_volume(MAX_VOLUME);
    return 0;
#else
    (void)rate;
    return -1;
#endif
}

void plat_audio_write(const int16_t *pcm, int frames)
{
#ifdef HAVE_AUDSRV
    const char *p = (const char *)pcm;
    int bytes = frames * 2;
    while (bytes > 0) {
        int n = audsrv_play_audio(p, bytes);
        if (n < 0) break;
        p += n;
        bytes -= n;
        if (bytes > 0) audsrv_wait_audio(bytes > 2048 ? 2048 : bytes);
    }
#else
    (void)pcm; (void)frames;
#endif
}

/* ------------------------------------------------------------------ start-up */

static void load_rom_module(const char *a, const char *b)
{
    if (SifLoadModule(a, 0, NULL) < 0) SifLoadModule(b, 0, NULL);
}

static void init_system(void)
{
    SifInitRpc(0);
    if (!g_disc) {                                /* ELF launch: start from a clean IOP */
        while (!SifIopReset("", 0)) {}
        while (!SifIopSync()) {}
        SifInitRpc(0);
        sbv_patch_enable_lmb();
        sbv_patch_disable_prefix_check();
    }
#ifdef HAVE_PS2_DRIVERS
    init_memcard_driver(true);
    if (!g_disc) init_usb_driver(true);
    init_joystick_driver(true);
#ifdef HAVE_AUDSRV
    init_audio_driver();
#endif
#else
    load_rom_module("rom0:XSIO2MAN", "rom0:SIO2MAN");
    load_rom_module("rom0:XPADMAN", "rom0:PADMAN");
    load_rom_module("rom0:XMCMAN", "rom0:MCMAN");
    load_rom_module("rom0:XMCSERV", "rom0:MCSERV");
#endif
}

static void init_pad(void)
{
    int i;
    padInit(0);
    if (!padPortOpen(0, 0, g_padbuf)) return;
    for (i = 0; i < 300; i++) {                   /* wait (max ~5 s) until the pad answers */
        int st = padGetState(0, 0);
        if (st == PAD_STATE_STABLE || st == PAD_STATE_FINDCTP1) break;
        { volatile int j; for (j = 0; j < 1000000; j++) {} }
    }
    padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
    g_pad_ok = 1;
}

/* "mass:/APPS/BALATRO/BALATRO.ELF" -> "mass:/APPS/BALATRO/" */
static void dir_of(const char *path, char *out, size_t n)
{
    const char *s = strrchr(path, '/');
    const char *b = strrchr(path, '\\');
    const char *c = strrchr(path, ':');
    const char *cut = s;
    if (b && (!cut || b > cut)) cut = b;
    if (!cut) cut = c;
    if (!cut) { out[0] = 0; return; }
    if ((size_t)(cut - path + 2) > n) { out[0] = 0; return; }
    memcpy(out, path, (size_t)(cut - path + 1));
    out[cut - path + 1] = 0;
}

/* Decide boot mode and where the PAK / saves live (from argv[0]). */
static void detect_paths(int argc, char **argv)
{
    char dir[256];
    const char *a0 = argc > 0 ? argv[0] : "";
    g_disc = (strncmp(a0, "cdrom0:", 7) == 0);
    if (g_disc) {
        strcpy(g_pak, "cdrom0:\\BALATRO.PAK;1");
        strcpy(g_save, "mc0:/BALATRO/");
        return;
    }
    dir_of(a0, dir, sizeof dir);
    strcpy(g_save, dir);
    snprintf(g_pak, sizeof g_pak, "%sBALATRO.PAK", dir);
}

static void die(const char *msg)
{
    init_scr();
    scr_printf("\n  BALATRO PS2\n\n  %s\n\n  (see README, \"Si algo falla\")\n", msg);
    SleepThread();
}

int main(int argc, char **argv)
{
    static const char *tries[] = { "mass:/BALATRO/", "mass:/APPS/BALATRO/", "mc0:/BALATRO/", "mc1:/BALATRO/", "host:" };
    char path[300];
    size_t i;
    int rc;

    detect_paths(argc, argv);
    init_system();
    init_pad();
    if (g_disc) mkdir("mc0:/BALATRO", 0777);

    if (pak_open(g_pak) != 0) {                   /* not next to the ELF: try the usual folders */
        int ok = 0;
        for (i = 0; i < sizeof tries / sizeof tries[0] && !ok; i++) {
            snprintf(path, sizeof path, "%sBALATRO.PAK", tries[i]);
            if (pak_open(path) == 0) { ok = 1; strcpy(g_pak, path); strncpy(g_save, tries[i], sizeof g_save - 1); }
        }
        if (!ok) die("BALATRO.PAK not found (next to the ELF, mass:/BALATRO/ or mc0:/BALATRO/)");
    }
    if (be_init() != 0) die("graphics init failed");
    rc = run_game(NULL, 0);
    be_shutdown();
    return rc;
}

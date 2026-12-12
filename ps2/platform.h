/* platform.h - the few things the portable code needs from the machine.
 * Implemented by main_ps2.c (real PS2) and host_main.c (PC test harness). */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>

/* Key bits returned by plat_pad_read() (left stick is folded into the D-pad). */
enum {
    K_UP = 1 << 0, K_DOWN = 1 << 1, K_LEFT = 1 << 2, K_RIGHT = 1 << 3,
    K_A = 1 << 4,  K_B = 1 << 5,    K_X = 1 << 6,    K_Y = 1 << 7,
    K_L = 1 << 8,  K_R = 1 << 9,    K_START = 1 << 10, K_SELECT = 1 << 11,
    K_L2 = 1 << 12, K_R2 = 1 << 13
};

uint32_t    plat_pad_read(void);
uint32_t    plat_ms(void);
const char *plat_save_path(void);               /* writable folder for save.dat / memlog.txt (ends with '/') */
void        plat_log(const char *fmt, ...);
int         plat_headless(void);                /* 1 in the PC harness: never wait for a human */
int         plat_audio_init(int rate_hz);       /* 0 = ok, mono 16-bit */
void        plat_audio_write(const int16_t *pcm, int frames);
#endif

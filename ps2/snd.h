/* snd.h - tiny software mixer for Balatro's five looping music layers.
 * Mirrors the Sound.* calls the DS game makes (src/music.lua). Integer-only
 * maths on purpose: the EE has no hardware double-precision FPU. */
#ifndef SND_H
#define SND_H
#include <stdint.h>

#define SND_OUT_RATE 22050

int  snd_load_bank(void);               /* opens the audio device */
int  snd_load(int idx);                 /* 1 = layer found in the pak */
int  snd_start(int idx);                /* handle (idx+1) or 0 */
void snd_volume(int handle, int v);     /* 0..255 */
void snd_pitch(int handle, int p);      /* 1024 = normal speed */
void snd_stop(int handle);
void snd_unload(int idx);
void snd_unload_bank(void);
void snd_pump(void);                    /* call once per frame */
void snd_render(int16_t *out, int frames);
#endif

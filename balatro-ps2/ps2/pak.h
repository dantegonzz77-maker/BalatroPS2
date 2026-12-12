/* pak.h - reader for BALATRO.PAK (see tools/pack_assets.py) */
#ifndef PAK_H
#define PAK_H
#include <stdint.h>

enum { PAK_RAW = 0, PAK_PAL = 1, PAK_RGBA = 2 };

typedef struct {
    char     name[56];
    uint32_t off, size;
    uint16_t w, h;
    uint8_t  kind, pad;
    uint16_t ncolors;     /* images: palette size. music layers: base playback rate (Hz) */
} PakEntry;               /* 72 bytes, little endian, same layout on disk */

int              pak_open(const char *path);   /* loads the whole file into RAM; 0 = ok */
void             pak_close(void);
const PakEntry  *pak_find(const char *name);
const uint8_t   *pak_data(const PakEntry *e);
uint32_t         pak_size_bytes(void);
#endif

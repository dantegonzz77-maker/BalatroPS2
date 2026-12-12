#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pak.h"

static uint8_t *g_buf;
static uint32_t g_len, g_count;
static const PakEntry *g_tab;

int pak_open(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint32_t toff;
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    g_len = (uint32_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    g_buf = (uint8_t *)malloc(g_len);
    if (!g_buf || fread(g_buf, 1, g_len, f) != g_len) { fclose(f); free(g_buf); g_buf = NULL; return -2; }
    fclose(f);
    if (g_len < 12 || memcmp(g_buf, "BPK1", 4) != 0) return -3;
    memcpy(&g_count, g_buf + 4, 4);
    memcpy(&toff, g_buf + 8, 4);
    if (toff + g_count * sizeof(PakEntry) > g_len) return -4;
    g_tab = (const PakEntry *)(g_buf + toff);
    return 0;
}

void pak_close(void) { free(g_buf); g_buf = NULL; g_tab = NULL; g_count = 0; }

const PakEntry *pak_find(const char *name)
{
    int lo = 0, hi = (int)g_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = strncmp(name, g_tab[mid].name, sizeof g_tab[mid].name);
        if (c == 0) return &g_tab[mid];
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return NULL;
}

const uint8_t *pak_data(const PakEntry *e) { return g_buf + e->off; }
uint32_t pak_size_bytes(void) { return g_len; }

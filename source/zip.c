#include <stdio.h>
#include <string.h>
#include "zip.h"

static uint32_t crc32_of(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++) c = (c >> 1) ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}
static void le16(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void le32(uint8_t *p, uint32_t v) { le16(p, v); le16(p + 2, v >> 16); }

int zip_write(const char *path, const ZipEntry *e, int count, const struct tm *t) {
    unsigned time = t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2;
    unsigned date = (t->tm_year < 80 ? 0 : t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday;
    uint32_t offset[8], crc[8], at = 0, dir = 0;
    if (count > 8) return -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int bad = 0;
    for (int i = 0; i < count; i++) {
        uint8_t h[30] = { 'P', 'K', 3, 4 };
        size_t len = strlen(e[i].name);
        crc[i] = crc32_of(e[i].data, e[i].size);
        offset[i] = at;
        le16(h + 4, 20); le16(h + 10, time); le16(h + 12, date);
        le32(h + 14, crc[i]); le32(h + 18, e[i].size); le32(h + 22, e[i].size); le16(h + 26, len);
        bad |= fwrite(h, 1, 30, f) != 30 || fwrite(e[i].name, 1, len, f) != len ||
               fwrite(e[i].data, 1, e[i].size, f) != e[i].size;
        at += 30 + len + e[i].size;
    }
    for (int i = 0; i < count; i++) {
        uint8_t h[46] = { 'P', 'K', 1, 2 };
        size_t len = strlen(e[i].name);
        le16(h + 4, 20); le16(h + 6, 20); le16(h + 12, time); le16(h + 14, date);
        le32(h + 16, crc[i]); le32(h + 20, e[i].size); le32(h + 24, e[i].size); le16(h + 28, len);
        le32(h + 42, offset[i]);
        bad |= fwrite(h, 1, 46, f) != 46 || fwrite(e[i].name, 1, len, f) != len;
        dir += 46 + len;
    }
    uint8_t end[22] = { 'P', 'K', 5, 6 };
    le16(end + 8, count); le16(end + 10, count); le32(end + 12, dir); le32(end + 16, at);
    bad |= fwrite(end, 1, 22, f) != 22;
    bad |= fclose(f) != 0;
    if (bad) remove(path);
    return bad ? -1 : 0;
}

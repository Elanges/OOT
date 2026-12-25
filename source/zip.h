/* Minimal stored (uncompressed) ZIP writer. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <time.h>

typedef struct { const char *name; const uint8_t *data; size_t size; } ZipEntry;
/* At most 8 entries. Returns 0 on success. */
int zip_write(const char *path, const ZipEntry *entries, int count, const struct tm *when);

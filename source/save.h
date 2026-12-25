/* Save format logic, ported from editor.html of OOT SW2SE 1.1.0 (MIT). */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PROGRESS_HEADER 0x175D8u
#define CAPTION_HEADER  0x2A0u
#define SAVE_MAX_BYTES  (2u * 1024 * 1024)

typedef struct { uint8_t *data; size_t size; uint32_t header_end; } Save;

typedef enum { F_RUPEES, F_HEARTS, F_MAX_HEARTS, F_MAGIC, F_SEEDS, F_NUTS, F_STICKS,
    F_ARROWS, F_BOMBS, F_BOMBCHU, F_BEANS, F_SCRUB, F_SKULLTULAS, F_HEART_PIECES,
    F_KEY_WELL, F_KEY_FOREST, F_KEY_FIRE, F_KEY_WATER, F_KEY_SHADOW, F_KEY_SPIRIT,
    F_KEY_FORTRESS, F_KEY_TRAINING, F_KEY_CASTLE, F_COUNT } Field;

typedef struct {
    int value[F_COUNT];   /* hearts are in quarters, magic in tenths */
    int max[F_COUNT];
    bool locked[F_COUNT];
} Values;

/* Read-only details for the overview screen. */
typedef struct {
    bool valid, autosave;
    int year, month, day, hour, minute, second;
    int hearts, max_hearts, rupees, rewards;
    char area[64];
} SlotInfo;

void slot_info(const Save *progress, const Save *caption, SlotInfo *out);
/* The screenshot stored in caption.sav, or NULL. */
const uint8_t *caption_jpeg(const Save *caption, size_t *size);
int newest_slot(const SlotInfo info[6], const bool present[6]);
const char *field_name(Field f);
int field_step(Field f);
bool save_get(const Save *s, uint32_t hash, int *out);
bool save_put(Save *s, uint32_t hash, int v);
/* All of these return NULL on success, otherwise the reason. */
const char *save_check(const Save *s);
const char *values_read(const Save *progress, const Save *caption, Values *out);
/* Writes only the fields that differ between before and after. */
const char *values_write(Save *progress, Save *caption, const Values *before, const Values *after);

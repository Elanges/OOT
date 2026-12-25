/* Wallet, bags, bottles, gauntlets and voice language, ported from editor.html. */
#pragma once
#include "edits.h"

typedef enum { GEAR_WALLET, GEAR_SEEDS, GEAR_NUTS, GEAR_STICKS, GEAR_BOMBS, GEAR_ARROWS,
    GEAR_BOTTLES, GEAR_GAUNTLETS, GEAR_LANGUAGE, GEAR_COUNT } GearRow;

typedef struct {
    int value[GEAR_COUNT];    /* wallet index, bag capacity, bottle count, gauntlet 0=keep, language index */
    bool locked[GEAR_COUNT];
    int wallet_limit;         /* the saved limit, which may be a custom one */
    uint8_t bottle_owned[5];
    uint32_t bottle_content[5];
    bool seeds_tier_owned[3]; /* a seed bag can be lowered to a tier already owned */
} Gear;

/* option may be NULL, which locks the language. */
void gear_read(const Save *progress, const Save *option, Gear *out);
/* Moves one row to the next or previous allowed choice. */
void gear_step(const Gear *before, Gear *after, const Extras *extras, int row, int dir);
/* Sets the limits that depend on the gear and keeps values and checklist in step. */
void gear_apply(const Gear *before, const Gear *after, const Values *values_before, Values *values,
                const Extras *extras_before, Extras *extras);
const char *gear_write(Save *progress, Save *option, const Gear *before, const Gear *after,
                       const Extras *extras_before, const Extras *extras_after);
const char *gear_name(int row);
void gear_text(const Gear *gear, int row, char *out, size_t n);
const char *bottle_content_name(uint32_t id);

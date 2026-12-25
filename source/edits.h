/* Inventory items, story flags and the checklist, ported from editor.html. */
#pragma once
#include "counts.h"
#include "save.h"

#define LOCKED 2

typedef struct {
    uint8_t item[ITEM_COUNT];   /* 0 missing, 1 owned, LOCKED */
    uint8_t flag[FLAG_COUNT];   /* 0 off, 1 on, LOCKED */
    uint8_t goal[GOAL_COUNT];   /* saved value of a checklist source without its own entry above */
    bool equipped[ITEM_COUNT];
    int magic_level;            /* 0, 24 or 48 */
} Extras;

void extras_read(const Save *progress, Extras *out);
/* Call after values_write. Returns NULL on success, otherwise the reason. */
const char *extras_write(Save *progress, const Extras *before, const Extras *after);

/* Sets the acquired flags for a newly owned stock; false on a flag conflict. */
bool extras_register(Save *progress, uint32_t stock, const Extras *before, const Extras *after);
/* Records a pending ownership change for the checklist. */
void goal_stock(Extras *extras, uint32_t stock, bool owned);

uint32_t item_hash(int i);
const char *item_title(int i);
int item_kind(int i);                 /* 0 equipment, 1 item, 2 key item */
bool item_removable(int i, const Extras *before);
const char *flag_name(int i);
const char *category_name(int c);
int category_first(int c);
int category_size(int c);

const char *group_name(int g);
const char *goal_label(int i);
int goal_group(int i);
/* Value and maximum of one objective; false when the save lacks it. */
bool goal_value(int i, const Values *values, const Extras *extras, int *value, int *max);
/* Summary of a group, or of everything when group is -1. */
void goal_summary(int group, const Values *values, const Extras *extras, int *done, int *total, int *percent);

#include "edits.h"
#include <string.h>

enum { G_ITEM, G_STOCK, G_FLAG, G_TOKENS, G_HEARTS, G_MAGIC };
#include "data.h"

/* PouchData fields naming what each era has equipped. */
static const uint32_t equipped_fields[] = { 0xA95A3521u, 0xEE463235u, 0xA1F7EE2Bu, 0x2342B619u };

static int flag_index(uint32_t hash) {
    int lo = 0, hi = FLAG_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (flag_by_hash[mid].hash == hash) return flag_by_hash[mid].index;
        if (flag_by_hash[mid].hash < hash) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

static uint8_t state(const Save *p, uint32_t hash) {
    int v;
    return save_get(p, hash, &v) && (v == 0 || v == 1) ? v : LOCKED;
}

void extras_read(const Save *p, Extras *out) {
    memset(out, 0, sizeof *out);
    memset(out->flag, LOCKED, sizeof out->flag);
    /* One pass over the header: it holds every flag, so no repeated searches. */
    for (size_t o = 40; o + 8 <= p->header_end; o += 8) {
        const uint8_t *d = p->data + o;
        int i = flag_index(d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24);
        if (i < 0) continue;
        uint32_t v = d[4] | (uint32_t)d[5] << 8 | (uint32_t)d[6] << 16 | (uint32_t)d[7] << 24;
        out->flag[i] = v <= 1 ? v : LOCKED;
    }
    int off[4];
    bool have = true;
    for (int f = 0; f < 4; f++)
        have &= save_get(p, equipped_fields[f], &off[f]) && off[f] >= (int)p->header_end &&
                (size_t)off[f] + 64 <= p->size;
    for (int i = 0; i < ITEM_COUNT; i++) {
        out->item[i] = state(p, item_table[i].hash);
        /* If the equipment cannot be checked, nothing may be removed. */
        out->equipped[i] = !have;
        size_t n = strlen(item_table[i].id);
        for (int f = 0; have && f < 4; f++)
            if (n < 64 && !memcmp(p->data + off[f], item_table[i].id, n + 1)) out->equipped[i] = true;
    }
    for (int i = 0; i < GOAL_COUNT; i++) {
        int v = 0;
        if (goal_table[i].kind == G_STOCK)
            out->goal[i] = save_get(p, goal_table[i].ref, &v) ? v > 0 : LOCKED;
        else if (goal_table[i].kind == G_FLAG) out->goal[i] = state(p, goal_table[i].ref);
        else if (goal_table[i].kind == G_ITEM)
            out->goal[i] = save_get(p, item_table[goal_table[i].ref].hash, &v) ? v > 0 : LOCKED;
    }
    int m = 0;
    save_get(p, 0x12D63A97u, &m);
    out->magic_level = m == 24 || m == 48 ? m : m / 10;
}

bool extras_register(Save *p, uint32_t stock, const Extras *before, const Extras *after) {
    for (int r = 0; r < REG_COUNT; r++) {
        int done;
        if (reg_table[r].stock != stock) continue;
        if (!save_get(p, reg_table[r].acquired, &done) || done) continue;
        uint32_t both[2] = { reg_table[r].acquired, reg_table[r].related };
        for (int k = 0; k < 2; k++) {
            if (!both[k]) continue;
            int f = flag_index(both[k]);
            if (f >= 0 && after->flag[f] != before->flag[f] && after->flag[f] == 0) return false;
            save_put(p, both[k], 1);
        }
    }
    return true;
}

void goal_stock(Extras *e, uint32_t stock, bool owned) {
    for (int i = 0; i < GOAL_COUNT; i++)
        if (goal_table[i].kind == G_STOCK && goal_table[i].ref == stock) e->goal[i] = owned;
}

uint32_t item_hash(int i) { return item_table[i].hash; }

const char *extras_write(Save *p, const Extras *before, const Extras *after) {
    for (int i = 0; i < ITEM_COUNT; i++) {
        if (after->item[i] == before->item[i]) continue;
        if (before->item[i] == LOCKED || after->item[i] > 1) return "This item cannot be edited";
        if (!after->item[i] && !item_removable(i, before)) return "Unequip an item before removing it";
        if (!save_put(p, item_table[i].hash, after->item[i])) return "An item field is missing";
    }
    for (int i = 0; i < ITEM_COUNT; i++)
        if (after->item[i] == 1 && before->item[i] != 1 &&
            !extras_register(p, item_table[i].hash, before, after))
            return "An added item conflicts with a flag you switched off";
    for (int i = 0; i < FLAG_COUNT; i++) {
        if (after->flag[i] == before->flag[i]) continue;
        if (before->flag[i] == LOCKED || after->flag[i] > 1) return "This flag cannot be edited";
        if (!save_put(p, flag_table[i].hash, after->flag[i])) return "A flag field is missing";
    }
    return NULL;
}

const char *item_title(int i) { return item_table[i].title; }
int item_kind(int i) { return item_table[i].kind; }
bool item_removable(int i, const Extras *before) {
    return item_table[i].removable && !before->equipped[i];
}
const char *flag_name(int i) { return flag_table[i].name; }
const char *category_name(int c) { return category_table[c].name; }
int category_first(int c) { return category_table[c].first; }
int category_size(int c) { return category_table[c].count; }
const char *group_name(int g) { return group_names[g]; }
const char *goal_label(int i) { return goal_table[i].label; }
int goal_group(int i) { return goal_table[i].group; }

bool goal_value(int i, const Values *v, const Extras *e, int *value, int *max) {
    int kind = goal_table[i].kind, x = 0;
    uint32_t ref = goal_table[i].ref;
    *max = goal_table[i].max;
    if (kind == G_ITEM) x = e->item[ref] != LOCKED ? e->item[ref] : e->goal[i];
    else if (kind == G_STOCK) x = e->goal[i];
    else if (kind == G_FLAG) {
        int f = flag_index(ref);
        x = f >= 0 ? e->flag[f] : e->goal[i];
    } else if (kind == G_TOKENS) x = v->value[F_SKULLTULAS];
    else if (kind == G_HEARTS) x = v->value[F_MAX_HEARTS] / 4;
    else x = e->magic_level >= (int)ref;
    if ((kind == G_ITEM || kind == G_STOCK || kind == G_FLAG) && x == LOCKED) return false;
    *value = x < 0 ? 0 : x > *max ? *max : x;
    return true;
}

void goal_summary(int group, const Values *v, const Extras *e, int *done, int *total, int *percent) {
    double share = 0;
    *done = *total = 0;
    for (int i = 0; i < GOAL_COUNT; i++) {
        int value, max;
        if ((group >= 0 && goal_table[i].group != group) || !goal_value(i, v, e, &value, &max)) continue;
        ++*total;
        *done += value == max;
        share += (double)value / max;
    }
    *percent = *total ? (int)(share / *total * 100) : 0;
}

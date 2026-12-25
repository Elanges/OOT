#include <stdio.h>
#include <string.h>
#include "gear.h"

static const struct { const char *id, *label; uint32_t stock; int limit; } wallets[3] = {
    { "Item_Wallet_Small", "Kokiri Wallet", 0x1D74617Eu, 200 },
    { "Item_Wallet_Medium", "Adult's Wallet", 0x2D2C874Bu, 500 },
    { "Item_Wallet_Large", "Giant's Wallet", 0xAFA4BB52u, 1000 },
};
static const struct { const char *label; uint32_t hash, name_hash; const char *actor;
                      int limit[3]; uint32_t stock[3]; int field[2]; } bags[5] = {
    { "Deku Seed Bag", 0xAE8CC742u, 0xD732DD7Fu, "Item_BulletBag", { 30, 40, 50 },
      { 0xDC52ACAFu, 0x9A30A9E5u, 0x7B9673F5u }, { F_SEEDS, -1 } },
    { "Deku Nut Bag", 0x735B00F7u, 0x0DA3A7A7u, "Item_NutBag", { 20, 30, 40 },
      { 0x19B80DBCu, 0xEAA1785Eu, 0xD60E4B23u }, { F_NUTS, -1 } },
    { "Deku Stick Bag", 0x457616B0u, 0x2808EE1Cu, "Item_StickBag", { 10, 20, 30 },
      { 0x2FE6AB1Au, 0x41DB7AB5u, 0x48E53698u }, { F_STICKS, -1 } },
    { "Bomb Bag", 0xE753508Bu, 0, NULL, { 20, 30, 40 },
      { 0xB0A1BF51u, 0xE5FF45AAu, 0xBD3CA2C6u }, { F_BOMBS, F_BOMBCHU } },
    { "Quiver", 0x418DB791u, 0, NULL, { 30, 40, 50 },
      { 0xA8C3E1FBu, 0x3BB370E1u, 0xD331C7DAu }, { F_ARROWS, -1 } },
};
static const uint32_t bottles[5][3] = {  /* stock, valid, content */
    { 0xD53CE3A7u, 0xF39CE410u, 0x7D48DF76u }, { 0xFCA29A04u, 0x000FF6EAu, 0x1EDD164Au },
    { 0x893216A1u, 0xF63B1194u, 0xB80C70A8u }, { 0x5324F9D3u, 0xB7F052CEu, 0xE4C1B1FCu },
    { 0xC92B16BEu, 0xE27B136Du, 0x365E1953u },
};
#define EMPTY_BOTTLE 0xBE69DE49u
static const struct { uint32_t id; const char *name; } contents[] = {
    { EMPTY_BOTTLE, "empty" }, { 0xEABA6067u, "red potion" }, { 0x049D37C1u, "green potion" },
    { 0xF383D6E5u, "blue potion" }, { 0x1C293517u, "blue fire" }, { 0x1E834EF8u, "fish" },
    { 0x0F24E808u, "letter" }, { 0xCDC21471u, "Big Poe" }, { 0x02084F9Eu, "Poe" },
    { 0x74D62ECBu, "bug" }, { 0x6F49E357u, "fairy" }, { 0x73356827u, "milk" }, { 0xEEF6E4B0u, "half milk" },
};
#define HAND_ARMOR 0x7CE1CB81u
static const struct { const char *id, *label; uint32_t stock; } gauntlets[2] = {
    { "Armor_Adult_Gauntlet_Silver", "Silver Gauntlets", 0x0012B8C0u },
    { "Armor_Adult_Gauntlet_Gold", "Golden Gauntlets", 0x40AE1183u },
};
#define VOICE 0xA2DCDC9Du
static const struct { uint32_t id; const char *name; } languages[] = {
    { 0x69B014CEu, "Japanese" }, { 0x82591FA9u, "English" }, { 0x2498C397u, "French (France)" },
    { 0x7D30FC45u, "French (Canada)" }, { 0x515B9EEBu, "German" }, { 0x33C26987u, "Spanish (Spain)" },
    { 0xA683B1FDu, "Spanish (Latin America)" }, { 0x8D62C251u, "Italian" },
    { 0x1C3498EBu, "Portuguese (Brazil)" },
};
#define LANGUAGES ((int)(sizeof languages / sizeof languages[0]))

/* The data block a header entry points to, or NULL. */
static uint8_t *block(const Save *s, uint32_t hash, size_t n) {
    int off;
    if (!save_get(s, hash, &off) || off < (int)s->header_end || (size_t)off + n > s->size) return NULL;
    return s->data + off;
}

static bool put_string(Save *s, uint32_t hash, const char *text) {
    uint8_t *at = block(s, hash, 64);
    if (!at || strlen(text) >= 64) return false;
    memset(at, 0, 64);
    memcpy(at, text, strlen(text));
    return true;
}

const char *bottle_content_name(uint32_t id) {
    for (size_t i = 0; i < sizeof contents / sizeof contents[0]; i++)
        if (contents[i].id == id) return contents[i].name;
    return "unknown";
}

void gear_read(const Save *p, const Save *option, Gear *g) {
    memset(g, 0, sizeof *g);
    int v;
    const uint8_t *name = block(p, 0x3E42AFFAu, 64);
    g->locked[GEAR_WALLET] = true;
    for (int i = 0; name && i < 3; i++)
        if (!strncmp((const char *)name, wallets[i].id, 64) && save_get(p, 0xE0010A50u, &g->wallet_limit)) {
            g->value[GEAR_WALLET] = i;
            g->locked[GEAR_WALLET] = false;
        }
    for (int b = 0; b < 5; b++) {
        bool ok = save_get(p, bags[b].hash, &g->value[GEAR_SEEDS + b]);
        for (int t = 0; t < 3; t++) ok &= save_get(p, bags[b].stock[t], &v);
        if (bags[b].name_hash) ok &= block(p, bags[b].name_hash, 64) != NULL;
        g->locked[GEAR_SEEDS + b] = !ok;
    }
    for (int t = 0; t < 3; t++) g->seeds_tier_owned[t] = save_get(p, bags[0].stock[t], &v) && v == 1;
    for (int i = 0; i < 5; i++) {
        int stock, valid, content;
        if (!save_get(p, bottles[i][0], &stock) || !save_get(p, bottles[i][1], &valid) ||
            !save_get(p, bottles[i][2], &content) || (stock != 0 && stock != 1) || stock != valid) {
            g->locked[GEAR_BOTTLES] = true;
            continue;
        }
        g->bottle_owned[i] = stock;
        g->bottle_content[i] = content;
        g->value[GEAR_BOTTLES] += stock;
    }
    g->locked[GEAR_GAUNTLETS] = !block(p, HAND_ARMOR, 64);
    g->locked[GEAR_LANGUAGE] = true;
    if (option && !save_check(option) && save_get(option, VOICE, &v))
        for (int i = 0; i < LANGUAGES; i++)
            if (languages[i].id == (uint32_t)v) {
                g->value[GEAR_LANGUAGE] = i;
                g->locked[GEAR_LANGUAGE] = false;
            }
}

/* Whether the gauntlets are owned once the pending inventory edits apply. */
static bool owns(const Extras *e, int which) {
    for (int i = 0; i < ITEM_COUNT; i++)
        if (item_hash(i) == gauntlets[which].stock) return e->item[i] == 1;
    return false;
}

static bool allowed(const Gear *before, int row, int value) {
    if (row != GEAR_SEEDS || value >= before->value[row]) return value >= before->value[row];
    for (int t = 0; t < 3; t++)
        if (bags[0].limit[t] == value) return before->seeds_tier_owned[t];
    return false;
}

void gear_step(const Gear *before, Gear *after, const Extras *extras, int row, int dir) {
    if (before->locked[row]) return;
    int v = after->value[row];
    if (row == GEAR_WALLET) v += dir;
    else if (row >= GEAR_SEEDS && row <= GEAR_ARROWS) {
        /* Choices are the saved capacity and every selectable tier. */
        const int *limit = bags[row - GEAR_SEEDS].limit;
        int best = v;
        for (int t = -1; t < 3; t++) {
            int c = t < 0 ? before->value[row] : limit[t];
            if (c != before->value[row] && !allowed(before, row, c)) continue;
            if (dir > 0 ? c > v && (best == v || c < best) : c < v && (best == v || c > best)) best = c;
        }
        v = best;
    } else if (row == GEAR_GAUNTLETS) {
        do v += dir; while (v > 0 && v <= 2 && !owns(extras, v - 1));
    } else v += dir;
    int top = row == GEAR_WALLET ? 2 : row == GEAR_BOTTLES ? 5 : row == GEAR_GAUNTLETS ? 2 :
              row == GEAR_LANGUAGE ? LANGUAGES - 1 : 1000;
    if (v >= 0 && v <= top) after->value[row] = v;
}

void gear_apply(const Gear *before, const Gear *after, const Values *vb, Values *v,
                const Extras *eb, Extras *e) {
    int w = after->value[GEAR_WALLET];
    v->max[F_RUPEES] = w == before->value[GEAR_WALLET] ? vb->max[F_RUPEES] : wallets[w].limit;
    memcpy(e->goal, eb->goal, sizeof e->goal);
    if (w != before->value[GEAR_WALLET])
        for (int i = 0; i < 3; i++) goal_stock(e, wallets[i].stock, i == w);
    for (int b = 0; b < 5; b++) {
        int now = after->value[GEAR_SEEDS + b], old = before->value[GEAR_SEEDS + b];
        for (int k = 0; k < 2; k++) {
            int f = bags[b].field[k];
            if (f >= 0) v->max[f] = now == old ? vb->max[f] : now;
        }
        for (int t = 0; now > old && t < 3 && bags[b].limit[t] <= now; t++) goal_stock(e, bags[b].stock[t], true);
    }
    for (int f = 0; f < F_COUNT; f++) {
        bool limited = f == F_RUPEES || (f >= F_SEEDS && f <= F_BOMBCHU);
        if (limited && v->value[f] > v->max[f] && (v->max[f] != vb->max[f] || v->value[f] != vb->value[f]))
            v->value[f] = v->max[f];
    }
}

static bool add_owned(Save *p, uint32_t stock, const Extras *eb, const Extras *ea) {
    return save_put(p, stock, 1) && extras_register(p, stock, eb, ea);
}

const char *gear_write(Save *p, Save *option, const Gear *before, const Gear *after,
                       const Extras *eb, const Extras *ea) {
    static const char *missing = "A gear field is missing", *clash = "An item conflicts with a flag you switched off";
    int w = after->value[GEAR_WALLET];
    if (w != before->value[GEAR_WALLET]) {
        if (!put_string(p, 0x3E42AFFAu, wallets[w].id) || !save_put(p, 0xE0010A50u, wallets[w].limit))
            return missing;
        for (int i = 0; i < 3; i++)
            if (!save_put(p, wallets[i].stock, i == w)) return missing;
        if (!extras_register(p, wallets[w].stock, eb, ea)) return clash;
    }
    for (int b = 0; b < 5; b++) {
        int now = after->value[GEAR_SEEDS + b], old = before->value[GEAR_SEEDS + b], tier = -1;
        if (now == old) continue;
        for (int t = 0; t < 3; t++)
            if (bags[b].limit[t] == now) tier = t;
        if (tier < 0 || !allowed(before, GEAR_SEEDS + b, now)) return "That bag size is not allowed";
        if (!save_put(p, bags[b].hash, now)) return missing;
        for (int t = 0; now > old && t <= tier; t++)
            if (!add_owned(p, bags[b].stock[t], eb, ea)) return clash;
        if (bags[b].name_hash) {
            static const char *sizes[3] = { "Small", "Medium", "Large" };
            char id[64];
            snprintf(id, sizeof id, "%s_%s", bags[b].actor, sizes[tier]);
            if (!put_string(p, bags[b].name_hash, id)) return missing;
        }
    }
    /* New bottles take the first free places; removal starts from the last. */
    int want = after->value[GEAR_BOTTLES], have = before->value[GEAR_BOTTLES], owned = 0;
    for (int i = 0, added = 0; want != have && i < 5; i++) {
        bool add = want > have && !before->bottle_owned[i] && added < want - have;
        bool drop = want < have && before->bottle_owned[i] && owned++ >= want;
        if (!add && !drop) continue;
        added += add;
        if (!save_put(p, bottles[i][0], add) || !save_put(p, bottles[i][1], add) ||
            !save_put(p, bottles[i][2], (int)EMPTY_BOTTLE)) return missing;
        if (add && !extras_register(p, bottles[i][0], eb, ea)) return clash;
    }
    int armor = after->value[GEAR_GAUNTLETS];
    if (armor) {
        /* Judged on the pending inventory, which is written after the gear. */
        if (!owns(ea, armor - 1))
            return "Add the selected gauntlets in Inventory first";
        if (!put_string(p, HAND_ARMOR, gauntlets[armor - 1].id)) return missing;
    }
    if (after->value[GEAR_LANGUAGE] != before->value[GEAR_LANGUAGE]) {
        if (!option || !save_put(option, VOICE, (int)languages[after->value[GEAR_LANGUAGE]].id))
            return "The language file could not be changed";
    }
    return NULL;
}

const char *gear_name(int row) {
    if (row >= GEAR_SEEDS && row <= GEAR_ARROWS) return bags[row - GEAR_SEEDS].label;
    return row == GEAR_WALLET ? "Wallet" : row == GEAR_BOTTLES ? "Bottles" :
           row == GEAR_GAUNTLETS ? "Gauntlets worn" : "Voice language";
}

void gear_text(const Gear *g, int row, char *out, size_t n) {
    int v = g->value[row];
    if (g->locked[row]) snprintf(out, n, "Not available");
    else if (row == GEAR_WALLET) snprintf(out, n, "%s", wallets[v].label);
    else if (row == GEAR_GAUNTLETS) snprintf(out, n, "%s", v ? gauntlets[v - 1].label : "Keep as saved");
    else if (row == GEAR_LANGUAGE) snprintf(out, n, "%s", languages[v].name);
    else if (row == GEAR_BOTTLES) snprintf(out, n, "%d of 5", v);
    else if (v) snprintf(out, n, "Holds %d", v);
    else snprintf(out, n, "None");
}

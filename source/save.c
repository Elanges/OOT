#include "save.h"
#include <string.h>

static uint32_t rd32(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}
/* Offset of the 4-byte value belonging to hash, or 0 when absent. */
static size_t find(const Save *s, uint32_t hash) {
    for (size_t o = 40; o + 8 <= s->header_end; o += 8)
        if (rd32(s->data + o) == hash) return o + 4;
    return 0;
}
static bool get(const Save *s, uint32_t hash, int *out) {
    size_t o = find(s, hash);
    if (!o) return false;
    *out = (int32_t)rd32(s->data + o);
    return true;
}
static bool put(Save *s, uint32_t hash, int v) {
    size_t o = find(s, hash);
    if (!o) return false;
    wr32(s->data + o, (uint32_t)v);
    return true;
}

const char *save_check(const Save *s) {
    if (s->size < s->header_end || rd32(s->data) != 0x01020304u ||
        rd32(s->data + 4) != 0x002D80EBu || rd32(s->data + 8) != s->header_end)
        return "Unsupported save format";
    return NULL;
}

typedef struct {
    const char *name;
    uint32_t progress, caption;  /* caption 0: not mirrored */
    uint32_t capacity;           /* bag or quiver that limits the count */
    int max;
} Info;

static const Info info[F_COUNT] = {
    [F_RUPEES]       = { "Rupees",              0xA77921D7, 0xA9557547, 0, 0 },
    [F_HEARTS]       = { "Hearts",              0x31AB5580, 0x1E55ECC5, 0, 0 },
    [F_MAX_HEARTS]   = { "Max hearts",          0xFBE01DA1, 0x74BD05D0, 0, 80 },
    [F_MAGIC]        = { "Magic",               0x76B18200, 0x19F26B6A, 0, 0 },
    [F_SEEDS]        = { "Deku Seeds",          0x5FADF7FC, 0, 0xAE8CC742, 0 },
    [F_NUTS]         = { "Deku Nuts",           0xF30D9F54, 0, 0x735B00F7, 0 },
    [F_STICKS]       = { "Deku Sticks",         0xB9494411, 0, 0x457616B0, 0 },
    [F_ARROWS]       = { "Arrows",              0x518EC74B, 0, 0x418DB791, 0 },
    [F_BOMBS]        = { "Bombs",               0xDB1BCD4F, 0, 0xE753508B, 0 },
    [F_BOMBCHU]      = { "Bombchus",            0xDF7C517A, 0, 0xE753508B, 0 },
    [F_BEANS]        = { "Magic Beans",         0xB003124D, 0, 0, 10 },
    [F_SCRUB]        = { "Business Scrub Seeds",0x600E29EB, 0, 0, 30 },
    [F_SKULLTULAS]   = { "Skulltula Tokens",    0x04735978, 0, 0, 100 },
    [F_HEART_PIECES] = { "Pieces of Heart",     0x51EC97B3, 0, 0, 3 },
    [F_KEY_WELL]     = { "Keys: Well",          0x7DD79D10, 0, 0, 2 },
    [F_KEY_FOREST]   = { "Keys: Forest",        0x90237092, 0, 0, 5 },
    [F_KEY_FIRE]     = { "Keys: Fire",          0x1DF11487, 0, 0, 7 },
    [F_KEY_WATER]    = { "Keys: Water",         0x877BDCEE, 0, 0, 4 },
    [F_KEY_SHADOW]   = { "Keys: Shadow",        0x5EDDA9E3, 0, 0, 5 },
    [F_KEY_SPIRIT]   = { "Keys: Spirit",        0x79EEEC8E, 0, 0, 5 },
    [F_KEY_FORTRESS] = { "Keys: Fortress",      0x3A28B6A4, 0, 0, 4 },
    [F_KEY_TRAINING] = { "Keys: Proving Gr.",   0xEA9786F5, 0, 0, 8 },
    [F_KEY_CASTLE]   = { "Keys: Ganon Castle",  0xFBFD2910, 0, 0, 1 },
};

/* Acquisition flags from the editor catalog: stock, acquired, related. */
static const uint32_t acquired_flags[][3] = {
    { 0x5FADF7FC, 0x29888E1E, 0x76DB97AB }, /* Item_DekuSeed */
    { 0xF30D9F54, 0x00C2EE37, 0x752F8B38 }, /* Item_DekuNut */
    { 0xB9494411, 0xC4E21AC2, 0xC803C1EC }, /* Item_DekuStick */
    { 0x518EC74B, 0x572701EA, 0xE60ECB10 }, /* Item_Arrow_Normal */
    { 0xDB1BCD4F, 0x2BB00768, 0xA795BC63 }, /* Item_Bomb */
    { 0xDF7C517A, 0x5AB49C8E, 0x61CE13A3 }, /* Item_Bombchu */
    { 0xB003124D, 0x6D39C600, 0x9E6784E5 }, /* Item_MagicBean */
    { 0x600E29EB, 0xCFBB16F6, 0x7007B925 }, /* Item_ScrubBusinessSeed */
    { 0x04735978, 0x6BA394FE, 0xD947F4DF }, /* Item_Token_Gold */
    { 0x51EC97B3, 0xE6AAAB65, 0x92D069A0 }, /* Obj_Heart_Piece */
};

const char *field_name(Field f) { return info[f].name; }
int field_step(Field f) { return f == F_MAGIC ? 10 : 1; }

const char *values_read(const Save *p, const Save *c, Values *out) {
    const char *err;
    if ((err = save_check(p)) || (err = save_check(c))) return err;
    memset(out, 0, sizeof *out);
    for (int f = 0; f < F_COUNT; f++) {
        if (!get(p, info[f].progress, &out->value[f])) return "A required field is missing";
        if (info[f].caption && !find(c, info[f].caption)) return "A caption field is missing";
        out->max[f] = info[f].max;
        if (info[f].capacity && !get(p, info[f].capacity, &out->max[f]))
            return "A capacity field is missing";
        if (out->value[f] < 0) return "Negative value in save";
    }
    if (!get(p, 0xE0010A50u, &out->max[F_RUPEES]) || out->max[F_RUPEES] < 1)
        return "No valid rupee limit";
    int max_magic;
    if (!get(p, 0x12D63A97u, &max_magic) || max_magic < 0) return "No magic meter field";
    /* Older editor builds stored magic unscaled. Leave such saves alone. */
    out->locked[F_MAGIC] = max_magic == 24 || max_magic == 48;
    out->max[F_MAGIC] = out->locked[F_MAGIC] ? out->value[F_MAGIC] : max_magic;
    out->max[F_HEARTS] = out->value[F_MAX_HEARTS];
    return NULL;
}

const char *values_write(Save *p, Save *c, const Values *before, const Values *after) {
    bool hearts = after->value[F_HEARTS] != before->value[F_HEARTS] ||
                  after->value[F_MAX_HEARTS] != before->value[F_MAX_HEARTS];
    if (hearts) {
        int m = after->value[F_MAX_HEARTS], h = after->value[F_HEARTS];
        if (m % 4 || m < 12 || m > 80) return "Max hearts must be 3 to 20";
        if (h < 0 || h > m) return "Hearts exceed the maximum";
    }
    for (int f = 0; f < F_COUNT; f++) {
        int v = after->value[f];
        if (v == before->value[f]) continue;
        int max = f == F_HEARTS ? after->value[F_MAX_HEARTS] : before->max[f];
        if (before->locked[f]) return "Field is locked for this save";
        if (v < 0 || v > max) return "Value out of range";
        if (!put(p, info[f].progress, v)) return "A required field is missing";
        if (info[f].caption && !put(c, info[f].caption, v)) return "A caption field is missing";
    }
    /* An owned item must also be marked as acquired, as the original editor does. */
    for (size_t i = 0; i < sizeof acquired_flags / sizeof acquired_flags[0]; i++) {
        int count, done;
        if (!get(p, acquired_flags[i][0], &count) || count <= 0) continue;
        bool changed = false;
        for (int f = 0; f < F_COUNT; f++)
            if (info[f].progress == acquired_flags[i][0])
                changed = after->value[f] != before->value[f];
        if (!changed || !get(p, acquired_flags[i][1], &done) || done) continue;
        put(p, acquired_flags[i][1], 1);
        if (acquired_flags[i][2]) put(p, acquired_flags[i][2], 1);
    }
    return NULL;
}

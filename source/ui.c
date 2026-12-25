/* Software-drawn interface, styled after the OOT SW2SE web editor. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef UI_PREVIEW
#include <jpeglib.h>
#endif
#include "font.h"
#include "ui.h"

#define RGB(r, g, b) (0xFF000000u | (uint32_t)(b) << 16 | (uint32_t)(g) << 8 | (r))
#define BG      RGB(17, 27, 24)
#define HEADER  RGB(29, 52, 40)
#define CARD    RGB(23, 40, 33)
#define ROW     RGB(31, 52, 43)
#define EDGE    RGB(58, 88, 74)
#define TEXT    RGB(235, 241, 232)
#define MUTED   RGB(168, 188, 176)
#define GOLD    RGB(228, 199, 131)
#define INK     RGB(20, 26, 20)
#define HEART   RGB(214, 78, 84)
#define CHANGED RGB(122, 208, 150)

static uint32_t *fb;
static struct { int x, y, w, h; Hit hit; } hits[96];
static int nhits;

static void add_hit(int x, int y, int w, int h, HitKind kind, int arg) {
    if (nhits < (int)(sizeof hits / sizeof hits[0]))
        hits[nhits++] = (typeof(hits[0])){ x, y, w, h, { kind, arg } };
}

static void blend(int x, int y, uint32_t c, int a) {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H || a <= 0) return;
    if (a >= 255) { fb[y * SCREEN_W + x] = c; return; }
    uint32_t *p = &fb[y * SCREEN_W + x], d = *p, out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8)
        out |= ((((c >> s) & 255) * a + ((d >> s) & 255) * (255 - a)) / 255) << s;
    *p = out;
}

/* Filled rectangle with rounded corners. */
static void box(int x, int y, int w, int h, int r, uint32_t c) {
    for (int j = 0; j < h; j++) {
        int inset = 0, dy = j < r ? r - j : j >= h - r ? j - (h - r - 1) : 0;
        if (dy) while (inset < r && (r - inset) * (r - inset) + dy * dy > r * r + r) inset++;
        for (int i = inset; i < w - inset; i++) blend(x + i, y + j, c, 255);
    }
}

static void panel(int x, int y, int w, int h, int r, uint32_t fill, uint32_t edge, int line) {
    box(x, y, w, h, r, edge);
    box(x + line, y + line, w - 2 * line, h - 2 * line, r - line, fill);
}

static int text_width(int font, const char *s) {
    int w = 0;
    for (; *s; s++) w += glyphs[font][(*s < 32 || *s > 126 ? '?' : *s) - 32].adv;
    return w;
}

/* y is the top of the line. */
static void text(int x, int y, int font, uint32_t c, const char *s) {
    for (; *s; s++) {
        const Glyph *g = &glyphs[font][(*s < 32 || *s > 126 ? '?' : *s) - 32];
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++)
                blend(x + g->x + i, y + g->y + j, c, glyph_data[g->off + j * g->w + i]);
        x += g->adv;
    }
}

static void button(int x, int y, int w, int h, const char *label, bool primary, HitKind kind, int arg) {
    panel(x, y, w, h, 12, primary ? GOLD : CARD, primary ? GOLD : EDGE, 2);
    text(x + (w - text_width(FONT_BODY, label)) / 2, y + h / 2 - 15, FONT_BODY, primary ? INK : TEXT, label);
    add_hit(x, y, w, h, kind, arg);
}

static void heart(int x, int y, int quarters) {
    /* 22x20 pixels: two circles and a triangle, filled from the left by quarter. */
    for (int j = 0; j < 20; j++)
        for (int i = 0; i < 22; i++) {
            int dy = j - 6, l = (i - 6) * (i - 6) + dy * dy, r = (i - 15) * (i - 15) + dy * dy;
            bool low = j >= 8 && abs(2 * i - 21) <= (19 - j) * 2;
            if (l <= 36 || r <= 36 || low)
                blend(x + i, y + j, i < quarters * 22 / 4 ? HEART : EDGE, 255);
        }
}

static void hearts(int x, int y, int value, int max) {
    for (int i = 0; i < max / 4 && i < 20; i++) {
        int q = value - 4 * i;
        heart(x + (i % 10) * 26, y + (i / 10) * 24, q < 0 ? 0 : q > 4 ? 4 : q);
    }
}

int tab_first(Tab t) { return t == TAB_SUPPLIES ? F_SEEDS : t == TAB_KEYS ? F_KEY_WELL : F_RUPEES; }
int tab_count(Tab t) {
    return t == TAB_STATS ? F_SEEDS : t == TAB_SUPPLIES ? F_KEY_WELL - F_SEEDS :
           t == TAB_KEYS ? F_COUNT - F_KEY_WELL : 0;
}

int app_changes(const App *a) {
    int n = 0;
    if (!a->loaded) return 0;
    for (int i = 0; i < F_COUNT; i++) n += a->after.value[i] != a->before.value[i];
    for (int i = 0; i < ITEM_COUNT; i++) n += a->extra_after.item[i] != a->extra_before.item[i];
    for (int i = 0; i < FLAG_COUNT; i++) n += a->extra_after.flag[i] != a->extra_before.flag[i];
    for (int i = 0; i < GEAR_COUNT; i++) n += a->gear_after.value[i] != a->gear_before.value[i];
    return n;
}

int goal_list(const App *a, int out[GOAL_COUNT]) {
    int n = 0;
    for (int i = 0; i < GOAL_COUNT; i++) {
        int value = 0, max = 1;
        if (a->group && goal_group(i) != a->group - 1) continue;
        bool known = goal_value(i, &a->after, &a->extra_after, &value, &max);
        if (a->incomplete_only && known && value == max) continue;
        out[n++] = i;
    }
    return n;
}

static void format(char *out, size_t n, int f, int v) {
    if (f == F_HEARTS || f == F_MAX_HEARTS) snprintf(out, n, "%g", v / 4.0);
    else if (f == F_MAGIC) snprintf(out, n, "%g", v / 10.0);
    else snprintf(out, n, "%d", v);
}

static void field_card(const App *a, int f, int x, int y, int w, int h) {
    bool sel = a->cursor == f, locked = a->before.locked[f];
    bool changed = a->after.value[f] != a->before.value[f];
    panel(x, y, w, h, 14, ROW, sel ? GOLD : EDGE, sel ? 3 : 1);
    add_hit(x, y, w, h, HIT_SELECT, f);
    int mid = y + h / 2;
    char now[16], max[16], line[48];
    format(now, sizeof now, f, a->after.value[f]);
    format(max, sizeof max, f, f == F_HEARTS ? a->after.value[F_MAX_HEARTS] : a->after.max[f]);
    text(x + 20, mid - 30, FONT_BODY, sel ? GOLD : TEXT, field_name(f));
    if (locked) snprintf(line, sizeof line, "%s  (locked)", now);
    else snprintf(line, sizeof line, "%s / %s", now, max);
    text(x + 20, mid + 2, FONT_BODY, changed ? CHANGED : MUTED, line);
    if (f == F_HEARTS && w > 700) hearts(x + 300, mid - 22, a->after.value[F_HEARTS], a->after.value[F_MAX_HEARTS]);
    if (locked) return;
    int bh = h - 24 > 52 ? 52 : h - 24, by = mid - bh / 2;
    button(x + w - 236, by, 60, bh, "-", false, HIT_MINUS, f);
    button(x + w - 166, by, 60, bh, "+", false, HIT_PLUS, f);
    button(x + w - 96, by, 82, bh, "Max", false, HIT_MAX, f);
}

static void row(int y, const char *label, const char *value) {
    text(72, y, FONT_BODY, MUTED, label);
    text(340, y, FONT_BODY, TEXT, value);
}

static void overview(const App *a) {
    const SlotInfo *s = &a->info[a->slot];
    for (int i = 0; i < 6; i++) {
        char name[16];
        snprintf(name, sizeof name, i == a->newest ? "slot_%02d *" : "slot_%02d", i);
        int x = 72 + i * 150;
        if (a->present[i]) button(x, 196, 138, 48, name, i == a->slot, HIT_SLOT, i);
        else text(x + 30, 208, FONT_BODY, EDGE, name);
    }
    text(980, 210, FONT_SMALL, MUTED, "* newest save");
    if (!a->loaded) return;
    char v[96];
    if (s->valid) snprintf(v, sizeof v, "%02d.%02d.%04d  %02d:%02d  %s", s->day, s->month, s->year,
                           s->hour, s->minute, s->autosave ? "autosave" : "manual");
    else snprintf(v, sizeof v, "unknown");
    row(282, "Saved", v);
    row(330, "Area", s->area[0] ? s->area : "unknown");
    snprintf(v, sizeof v, "%d / %d", a->after.value[F_RUPEES], a->after.max[F_RUPEES]);
    row(378, "Rupees", v);
    snprintf(v, sizeof v, "%g / %g", a->after.value[F_MAGIC] / 10.0, a->after.max[F_MAGIC] / 10.0);
    row(426, "Magic", v);
    snprintf(v, sizeof v, "%d / 100", a->after.value[F_SKULLTULAS]);
    row(474, "Gold Skulltulas", v);
    snprintf(v, sizeof v, "%d / 9", s->rewards);
    row(522, "Stones & Medallions", v);
    text(72, 570, FONT_BODY, MUTED, "Hearts");
    hearts(340, 576, a->after.value[F_HEARTS], a->after.value[F_MAX_HEARTS]);

    panel(726, 278, THUMB_W + 4, THUMB_H + 4, 4, BG, EDGE, 2);
    if (a->has_thumb)
        for (int j = 0; j < THUMB_H; j++)
            memcpy(&fb[(280 + j) * SCREEN_W + 728], &a->thumb[j * THUMB_W], THUMB_W * 4);
    else text(894, 402, FONT_BODY, MUTED, "No screenshot");
}

/* "< label >" pager. */
static void pager(int x, int y, int page, int pages) {
    char s[32];
    snprintf(s, sizeof s, "Page %d / %d", page + 1, pages);
    button(x, y, 60, 40, "<", false, HIT_PAGE, -1);
    text(x + 76, y + 6, FONT_BODY, TEXT, s);
    button(x + 236, y, 60, 40, ">", false, HIT_PAGE, 1);
}

/* Text cut to fit a width. */
static void clipped(int x, int y, int w, int font, uint32_t c, const char *s) {
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s);
    for (size_t n = strlen(buf); n > 3 && text_width(font, buf) > w; n--)
        snprintf(buf + n - 3, 4, "..");
    text(x, y, font, c, buf);
}

static void inventory(const App *a) {
    static const char *kinds[] = { "Equipment", "Items", "Key items" };
    int page = a->item_cursor / ITEMS_PER_PAGE;
    int pages = (ITEM_COUNT + ITEMS_PER_PAGE - 1) / ITEMS_PER_PAGE;
    text(72, 196, FONT_BODY, GOLD, kinds[item_kind(a->item_cursor)]);
    text(300, 200, FONT_SMALL, MUTED, "Tap or press Y to add or remove");
    pager(912, 190, page, pages);
    for (int n = 0; n < ITEMS_PER_PAGE; n++) {
        int i = page * ITEMS_PER_PAGE + n;
        if (i >= ITEM_COUNT) break;
        int x = 72 + (n % 3) * 382, y = 244 + (n / 3) * 59;
        int now = a->extra_after.item[i];
        bool sel = i == a->item_cursor, changed = now != a->extra_before.item[i];
        panel(x, y, 372, 52, 12, now == 1 ? HEADER : BG, sel ? GOLD : EDGE, sel ? 3 : 1);
        add_hit(x, y, 372, 52, HIT_ITEM, i);
        clipped(x + 16, y + 12, 250, FONT_BODY, now == 1 ? TEXT : MUTED, item_title(i));
        const char *tag = now == LOCKED ? "n/a" : now == 0 ? (changed ? "Remove" : "-") :
            changed ? "Add" : a->extra_before.equipped[i] ? "Equipped" : "Owned";
        text(x + 356 - text_width(FONT_SMALL, tag), y + 16, FONT_SMALL,
             changed ? CHANGED : now == 1 ? GOLD : MUTED, tag);
    }
}

static void checklist(const App *a) {
    for (int c = 0; c <= GROUP_COUNT; c++) {
        int x = 72 + (c % 4) * 286, y = 190 + (c / 4) * 70, done, total, percent;
        goal_summary(c - 1, &a->after, &a->extra_after, &done, &total, &percent);
        panel(x, y, 278, 64, 12, ROW, a->group == c ? GOLD : EDGE, a->group == c ? 3 : 1);
        add_hit(x, y, 278, 64, HIT_GROUP, c);
        clipped(x + 14, y + 8, 180, FONT_SMALL, a->group == c ? GOLD : TEXT,
                c ? group_name(c - 1) : "All objectives");
        char s[32];
        snprintf(s, sizeof s, "%d%%", percent);
        text(x + 264 - text_width(FONT_BODY, s), y + 6, FONT_BODY, TEXT, s);
        snprintf(s, sizeof s, "%d of %d done", done, total);
        text(x + 14, y + 30, FONT_SMALL, MUTED, s);
        box(x + 14, y + 54, 250, 4, 1, EDGE);
        if (percent) box(x + 14, y + 54, 250 * percent / 100, 4, 1, CHANGED);
    }
    int list[GOAL_COUNT], n = goal_list(a, list);
    int pages = n ? (n + GOALS_PER_PAGE - 1) / GOALS_PER_PAGE : 1;
    int page = a->goal_page < pages ? a->goal_page : pages - 1;
    for (int k = 0; k < GOALS_PER_PAGE && page * GOALS_PER_PAGE + k < n; k++) {
        int i = list[page * GOALS_PER_PAGE + k], value = 0, max = 1;
        int x = 72 + (k / 8) * 574, y = 336 + (k % 8) * 34;
        bool known = goal_value(i, &a->after, &a->extra_after, &value, &max);
        clipped(x + 4, y + 5, 440, FONT_SMALL, TEXT, goal_label(i));
        char s[32];
        if (!known) snprintf(s, sizeof s, "n/a");
        else if (value == max) snprintf(s, sizeof s, "Done");
        else if (max > 1) snprintf(s, sizeof s, "%d / %d", value, max);
        else snprintf(s, sizeof s, "Missing");
        text(x + 556 - text_width(FONT_SMALL, s), y + 5, FONT_SMALL,
             known && value == max ? CHANGED : MUTED, s);
        box(x, y + 31, 562, 1, 0, EDGE);
    }
    if (!n) text(72, 350, FONT_BODY, CHANGED, "Everything here is done.");
    button(72, 618, 260, 40, a->incomplete_only ? "Showing: missing" : "Showing: all", a->incomplete_only,
           HIT_FILTER, 0);
    pager(912, 618, page, pages);
}

static void progress_flags(const App *a) {
    int first = category_first(a->category), n = category_size(a->category);
    int page = a->flag_cursor / FLAGS_PER_PAGE, pages = (n + FLAGS_PER_PAGE - 1) / FLAGS_PER_PAGE;
    char s[96];
    button(72, 190, 60, 40, "<", false, HIT_CATEGORY, -1);
    button(820, 190, 60, 40, ">", false, HIT_CATEGORY, 1);
    snprintf(s, sizeof s, "%s  (%d of %d)", category_name(a->category), a->category + 1, CATEGORY_COUNT);
    clipped(150, 196, 650, FONT_BODY, GOLD, s);
    pager(912, 190, page, pages);
    for (int k = 0; k < FLAGS_PER_PAGE && page * FLAGS_PER_PAGE + k < n; k++) {
        int c = page * FLAGS_PER_PAGE + k, i = first + c, y = 240 + k * 42;
        int now = a->extra_after.flag[i];
        bool sel = c == a->flag_cursor, changed = now != a->extra_before.flag[i];
        panel(72, y, 1136, 38, 8, ROW, sel ? GOLD : EDGE, sel ? 2 : 1);
        add_hit(72, y, 1136, 38, HIT_FLAG, c);
        clipped(88, y + 9, 1000, FONT_SMALL, changed ? CHANGED : TEXT, flag_name(i));
        const char *tag = now == LOCKED ? "n/a" : now ? "ON" : "OFF";
        text(1190 - text_width(FONT_BODY, tag), y + 4, FONT_BODY, now == 1 ? GOLD : MUTED, tag);
    }
    text(72, 628, FONT_SMALL, HEART, "Story flags can break progress if set wrongly. Keep a full save backup.");
}

static void gear_tab(const App *a) {
    for (int i = 0; i < GEAR_COUNT; i++) {
        int y = 186 + i * 53;
        bool sel = a->gear_cursor == i, changed = a->gear_after.value[i] != a->gear_before.value[i];
        panel(72, y, 1136, 49, 10, ROW, sel ? GOLD : EDGE, sel ? 3 : 1);
        add_hit(72, y, 1136, 49, HIT_GEAR, i);
        text(92, y + 10, FONT_BODY, sel ? GOLD : TEXT, gear_name(i));
        char s[48];
        gear_text(&a->gear_after, i, s, sizeof s);
        text(510 - text_width(FONT_BODY, s) / 2, y + 10, FONT_BODY, changed ? CHANGED : TEXT, s);
        if (!a->gear_before.locked[i]) {
            button(310, y + 5, 52, 39, "<", false, HIT_GEAR_PREV, i);
            button(660, y + 5, 52, 39, ">", false, HIT_GEAR_NEXT, i);
        }
        const char *note = "";
        char held[128] = "";
        if (i == GEAR_BOTTLES && !a->gear_before.locked[i]) {
            size_t n = 0;
            for (int b = 0; b < 5; b++)
                if (a->gear_before.bottle_owned[b] && n < sizeof held)
                    n += snprintf(held + n, sizeof held - n, "%s%s", n ? ", " : "",
                                  bottle_content_name(a->gear_before.bottle_content[b]));
            note = a->gear_after.value[i] < a->gear_before.value[i] ? "Removed bottles lose their contents" : held;
        } else if (i == GEAR_GAUNTLETS) note = "Add them in Inventory first";
        else if (i == GEAR_LANGUAGE) note = "Applies to every slot";
        clipped(734, y + 15, 460, FONT_SMALL, MUTED, note);
    }
}

void ui_draw(const App *a, uint32_t *pixels) {
    fb = pixels;
    nhits = 0;
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fb[i] = BG;

    panel(48, 14, 1184, 90, 20, HEADER, EDGE, 1);
    text(76, 22, FONT_SMALL, GOLD, "NINTENDO SWITCH 2");
    text(74, 44, FONT_TITLE, TEXT, "OOT SW2SE");
    text(1204 - text_width(FONT_SMALL, a->status), 78, FONT_SMALL, MUTED, a->status);

    static const char *names[TAB_COUNT] = { "Overview", "Checklist", "Stats", "Inventory", "Supplies",
                                            "Keys", "Progress", "Gear" };
    for (int t = 0; t < TAB_COUNT; t++)
        button(48 + t * 149, 116, 141, 48, names[t], a->tab == (Tab)t, HIT_TAB, t);
    bool dirty = app_changes(a) > 0;
    button(852, 28, 180, 46, "Export ZIP", false, HIT_EXPORT, 0);
    button(1044, 28, 160, 46, dirty ? "Save *" : "Save", dirty, HIT_SAVE, 0);

    panel(48, 176, 1184, 492, 20, CARD, EDGE, 1);
    static const char *const help[TAB_COUNT] = {
        "L/R tabs    Left/Right slot    A save    - export ZIP    + quit",
        "L/R tabs    Left/Right category    ZL/ZR page    Y missing only    A save    + quit",
        "L/R tabs    Up/Down select    Left/Right -/+1    ZL/ZR -/+10    Y max    X reset    A save    + quit",
        "L/R tabs    D-pad move    Y add/remove    X reset    ZL/ZR page    A save    + quit",
        "L/R tabs    Up/Down select    Left/Right -/+1    ZL/ZR -/+10    Y max    X reset    A save    + quit",
        "L/R tabs    Up/Down select    Left/Right -/+1    Y max    X reset    A save    + quit",
        "L/R tabs    Left/Right group    Up/Down select    ZL/ZR page    Y on/off    X reset    A save    + quit",
        "L/R tabs    Up/Down select    Left/Right change    X reset    A save    - export ZIP    + quit",
    };
    if (a->tab == TAB_OVERVIEW) overview(a);
    else if (!a->loaded) {}
    else if (a->tab == TAB_CHECKLIST) checklist(a);
    else if (a->tab == TAB_INVENTORY) inventory(a);
    else if (a->tab == TAB_PROGRESS) progress_flags(a);
    else if (a->tab == TAB_GEAR) gear_tab(a);
    else if (a->tab == TAB_STATS)
        for (int i = 0; i < tab_count(a->tab); i++) field_card(a, i, 72, 196 + i * 116, 1136, 104);
    else
        for (int i = 0; i < tab_count(a->tab); i++)
            field_card(a, tab_first(a->tab) + i, 72 + (i % 2) * 574, 190 + (i / 2) * 95, 562, 86);

    text(56, 682, FONT_SMALL, MUTED, help[a->tab]);

    if (a->dialog == DLG_NONE) return;
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++) blend(x, y, RGB(0, 0, 0), 170);
    nhits = 0;  /* only the dialog can be tapped */
    panel(290, 200, 700, 300, 20, HEADER, GOLD, 2);
    text(322, 224, FONT_HEAD, TEXT, a->title);
    /* Word wrap. */
    char buf[sizeof a->message], line[sizeof a->message] = "";
    snprintf(buf, sizeof buf, "%s", a->message);
    int y = 280;
    for (char *w = strtok(buf, " "); w; w = strtok(NULL, " ")) {
        char next[sizeof a->message * 2];
        snprintf(next, sizeof next, "%s%s%s", line, line[0] ? " " : "", w);
        if (line[0] && text_width(FONT_BODY, next) > 636) {
            text(322, y, FONT_BODY, MUTED, line);
            y += 36;
            snprintf(line, sizeof line, "%s", w);
        } else snprintf(line, sizeof line, "%.*s", (int)sizeof line - 1, next);
    }
    text(322, y, FONT_BODY, MUTED, line);
    if (a->dialog == DLG_MESSAGE) button(790, 420, 168, 56, "A  OK", true, HIT_OK, 0);
    else {
        const char *ok = a->dialog == DLG_SAVE ? "A  Save" : a->dialog == DLG_USER ? "A  Use" : "A  Discard";
        button(790, 420, 168, 56, ok, true, HIT_OK, 0);
        button(606, 420, 168, 56, a->dialog == DLG_USER ? "B  Next" : "B  Cancel", false, HIT_CANCEL, 0);
    }
}

Hit ui_hit(const App *a, int x, int y) {
    (void)a;
    /* Later entries are drawn on top. */
    for (int i = nhits - 1; i >= 0; i--)
        if (x >= hits[i].x && y >= hits[i].y && x < hits[i].x + hits[i].w && y < hits[i].y + hits[i].h)
            return hits[i].hit;
    return (Hit){ HIT_NONE, 0 };
}

#ifndef UI_PREVIEW
typedef struct { struct jpeg_error_mgr base; jmp_buf jump; } JpegError;
static void jpeg_fail(j_common_ptr c) { longjmp(((JpegError *)c->err)->jump, 1); }
static void jpeg_quiet(j_common_ptr c) { (void)c; }

bool ui_load_thumb(App *a, const uint8_t *jpeg, size_t size) {
    struct jpeg_decompress_struct d;
    JpegError err;
    uint8_t *volatile rgb = NULL;
    a->has_thumb = false;
    d.err = jpeg_std_error(&err.base);
    err.base.error_exit = jpeg_fail;
    err.base.output_message = jpeg_quiet;
    if (setjmp(err.jump)) {
        jpeg_destroy_decompress(&d);
        free(rgb);
        return false;
    }
    jpeg_create_decompress(&d);
    jpeg_mem_src(&d, (unsigned char *)jpeg, size);
    jpeg_read_header(&d, TRUE);
    d.out_color_space = JCS_RGB;
    if (d.image_width > 4096 || d.image_height > 4096) jpeg_fail((j_common_ptr)&d);
    jpeg_start_decompress(&d);
    int w = d.output_width, h = d.output_height;
    rgb = malloc((size_t)w * h * 3);
    if (!rgb) jpeg_fail((j_common_ptr)&d);
    while (d.output_scanline < d.output_height) {
        JSAMPROW line = rgb + (size_t)d.output_scanline * w * 3;
        jpeg_read_scanlines(&d, &line, 1);
    }
    jpeg_finish_decompress(&d);
    jpeg_destroy_decompress(&d);
    for (int y = 0; y < THUMB_H; y++)
        for (int x = 0; x < THUMB_W; x++) {
            const uint8_t *p = rgb + ((size_t)(y * h / THUMB_H) * w + x * w / THUMB_W) * 3;
            a->thumb[y * THUMB_W + x] = RGB(p[0], p[1], p[2]);
        }
    free(rgb);
    return a->has_thumb = true;
}
#endif

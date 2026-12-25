/* OOT save editor for Switch 2 (kaiHEN, libounce). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <switch.h>
#include "save.h"
#include "ui.h"
#include "zip.h"

#define TITLE_ID 0x0400486024DEC000ULL
#define SAVE_DEV "save"
#define BACKUP_DIR "sdmc:/switch/oot-editor/backup"

static App app;
static Save progress, caption;   /* the loaded slot */
static Save option;              /* profile-wide; may be absent */
#define OPTION_PATH SAVE_DEV ":/option.sav"
#define EXPORT_DIR "sdmc:/switch/oot-editor/export"
static AccountUid uids[ACC_USER_LIST_SIZE];
static s32 users, user = -1;
static bool mounted, quit;
/* Where to go once unsaved changes are discarded: a slot, or -1 to quit. */
static int pending_slot;

static bool load(const char *path, Save *s, u32 header_end) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    s->data = NULL;
    if (n >= (long)header_end && n <= (long)SAVE_MAX_BYTES) s->data = malloc(n);
    bool ok = s->data && fread(s->data, 1, n, f) == (size_t)n;
    fclose(f);
    if (!ok) { free(s->data); s->data = NULL; return false; }
    s->size = n;
    s->header_end = header_end;
    return true;
}

static bool store(const char *path, const char *mode, const Save *s) {
    FILE *f = fopen(path, mode);
    if (!f) return false;
    bool ok = fwrite(s->data, 1, s->size, f) == s->size;
    return (fclose(f) == 0) && ok;
}

/* Copies the untouched files to the SD card before anything is changed. */
static bool backup(char *dir, size_t len) {
    time_t now = time(NULL);
    char stamp[32], path[256];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", localtime(&now));
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/oot-editor", 0777);
    mkdir(BACKUP_DIR, 0777);
    snprintf(dir, len, BACKUP_DIR "/%s_slot_%02d", stamp, app.slot);
    if (mkdir(dir, 0777) != 0) return false;
    snprintf(path, sizeof path, "%s/progress.sav", dir);
    if (!store(path, "wb", &progress)) return false;
    snprintf(path, sizeof path, "%s/caption.sav", dir);
    if (!store(path, "wb", &caption)) return false;
    if (!option.data) return true;
    snprintf(path, sizeof path, "%s/option.sav", dir);
    return store(path, "wb", &option);
}

static void paths(int slot, char *p, char *c, size_t n) {
    snprintf(p, n, SAVE_DEV ":/slot_%02d/progress.sav", slot);
    snprintf(c, n, SAVE_DEV ":/slot_%02d/caption.sav", slot);
}

static void message(const char *title, const char *body) {
    app.dialog = DLG_MESSAGE;
    snprintf(app.title, sizeof app.title, "%s", title);
    snprintf(app.message, sizeof app.message, "%s", body);
}

static void open_slot(int slot) {
    char pp[64], cp[64];
    paths(slot, pp, cp, sizeof pp);
    free(progress.data);
    free(caption.data);
    progress = caption = (Save){0};
    free(option.data);
    option = (Save){0};
    app.slot = slot;
    app.loaded = app.has_thumb = false;
    const char *err = "Cannot read this slot";
    if (load(pp, &progress, PROGRESS_HEADER) && load(cp, &caption, CAPTION_HEADER))
        err = values_read(&progress, &caption, &app.before);
    if (err) {
        message("Cannot open slot", err);
        return;
    }
    app.after = app.before;
    extras_read(&progress, &app.extra_before);
    app.extra_after = app.extra_before;
    if (!load(OPTION_PATH, &option, CAPTION_HEADER)) option = (Save){0};
    gear_read(&progress, option.data ? &option : NULL, &app.gear_before);
    app.gear_after = app.gear_before;
    app.loaded = true;
    size_t n;
    const uint8_t *jpeg = caption_jpeg(&caption, &n);
    if (jpeg) ui_load_thumb(&app, jpeg, n);
    snprintf(app.status, sizeof app.status, "User %d  |  slot_%02d loaded", user + 1, slot);
}

static void scan_slots(void) {
    for (int i = 0; i < 6; i++) {
        char pp[64], cp[64];
        Save p = {0}, c = {0};
        paths(i, pp, cp, sizeof pp);
        app.present[i] = load(pp, &p, PROGRESS_HEADER) && load(cp, &c, CAPTION_HEADER);
        if (app.present[i]) slot_info(&p, &c, &app.info[i]);
        free(p.data);
        free(c.data);
    }
    app.newest = newest_slot(app.info, app.present);
}

/* Offers the next console user that has a save of the game. */
static void offer_user(void) {
    if (mounted) fsdevUnmountDevice(SAVE_DEV);
    mounted = false;
    for (int tried = 0; tried < users; tried++) {
        user = (user + 1) % users;
        if (R_FAILED(fsdevMountSaveData(SAVE_DEV, TITLE_ID, uids[user]))) continue;
        mounted = true;
        app.dialog = DLG_USER;
        snprintf(app.title, sizeof app.title, "Save found");
        snprintf(app.message, sizeof app.message,
                 "User %d of %d. Close Ocarina of Time before editing.", user + 1, users);
        return;
    }
    message("No save opened", "Is the game's save on this console? Press + to quit.");
}

static bool copy_save(const Save *from, Save *to) {
    *to = *from;
    if (!from->data) return true;
    to->data = malloc(from->size);
    if (to->data) memcpy(to->data, from->data, from->size);
    return to->data != NULL;
}

/* Applies the pending edits to copies, leaving the loaded files untouched. */
static const char *build(Save *p, Save *c, Save *o) {
    *p = *c = *o = (Save){0};
    if (!copy_save(&progress, p) || !copy_save(&caption, c) || !copy_save(&option, o))
        return "Out of memory";
    const char *err = values_write(p, c, &app.before, &app.after);
    if (!err) err = gear_write(p, o->data ? o : NULL, &app.gear_before, &app.gear_after,
                               &app.extra_before, &app.extra_after);
    if (!err) err = extras_write(p, &app.extra_before, &app.extra_after);
    return err;
}

static bool language_changed(void) {
    return app.gear_after.value[GEAR_LANGUAGE] != app.gear_before.value[GEAR_LANGUAGE];
}

static void write_save(void) {
    char dir[192], pp[64], cp[64];
    Save p, c, o;
    const char *err = build(&p, &c, &o);
    if (!err && !backup(dir, sizeof dir)) err = "The backup to the SD card failed, so the save was not touched.";
    if (!err) {
        paths(app.slot, pp, cp, sizeof pp);
        if (!store(pp, "r+b", &p) || !store(cp, "r+b", &c) ||
            (language_changed() && !store(OPTION_PATH, "r+b", &o))) err = "Write failed";
        if (!err && R_FAILED(fsdevCommitDevice(SAVE_DEV))) err = "Commit failed";
        if (err) {
            /* Remounting drops uncommitted writes. */
            fsdevUnmountDevice(SAVE_DEV);
            mounted = R_SUCCEEDED(fsdevMountSaveData(SAVE_DEV, TITLE_ID, uids[user]));
            open_slot(app.slot);
        }
    }
    free(p.data);
    free(c.data);
    free(o.data);
    if (err) {
        message("Not saved", err);
        return;
    }
    scan_slots();
    open_slot(app.slot);
    char body[sizeof app.message];
    snprintf(body, sizeof body, "Backup of the old files: %.150s", dir);
    message("Saved", body);
}

/* Writes the slot, with any pending edits, to a ZIP. The game save is not changed. */
static void export_zip(void) {
    if (!app.loaded) return;
    Save p, c, o;
    const char *err = build(&p, &c, &o);
    char path[192], stamp[32], pn[32], cn[32];
    time_t now = time(NULL);
    struct tm when = *localtime(&now);
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &when);
    snprintf(path, sizeof path, EXPORT_DIR "/slot_%02d_%s.zip", app.slot, stamp);
    snprintf(pn, sizeof pn, "slot_%02d/progress.sav", app.slot);
    snprintf(cn, sizeof cn, "slot_%02d/caption.sav", app.slot);
    if (!err) {
        ZipEntry entries[3] = { { pn, p.data, p.size }, { cn, c.data, c.size }, { "option.sav", o.data, o.size } };
        mkdir("sdmc:/switch", 0777);
        mkdir("sdmc:/switch/oot-editor", 0777);
        mkdir(EXPORT_DIR, 0777);
        if (zip_write(path, entries, language_changed() ? 3 : 2, &when)) err = "Could not write the SD card.";
    }
    free(p.data);
    free(c.data);
    free(o.data);
    if (err) message("Not exported", err);
    else message("Exported", path);
}

static bool dirty(void) { return app_changes(&app) > 0; }

/* Switches slot (or quits when slot is -1), asking first if edits would be lost. */
static void leave(int slot) {
    pending_slot = slot;
    if (dirty()) {
        app.dialog = DLG_DISCARD;
        snprintf(app.title, sizeof app.title, "Discard changes?");
        snprintf(app.message, sizeof app.message, "Your edits to this slot have not been saved.");
    } else if (slot < 0) quit = true;
    else open_slot(slot);
}

static void ask_save(void) {
    if (!dirty()) { message("Nothing to save", "No values have been changed."); return; }
    app.dialog = DLG_SAVE;
    snprintf(app.title, sizeof app.title, "Save changes?");
    snprintf(app.message, sizeof app.message,
             "%d change(s). slot_%02d will be backed up to the SD card, then overwritten.",
             app_changes(&app), app.slot);
}

static void change(int f, int delta, bool max) {
    if (!app.loaded || app.before.locked[f]) return;
    int step = f == F_MAX_HEARTS ? 4 : field_step(f);
    int top = f == F_HEARTS ? app.after.value[F_MAX_HEARTS] : app.after.max[f];
    int low = f == F_MAX_HEARTS ? 12 : 0;
    long v = max ? top : app.after.value[f] + (long)delta * step;
    if (v > top) v = top;
    if (v < low) v = low;
    app.after.value[f] = v;
    if (app.after.value[F_HEARTS] > app.after.value[F_MAX_HEARTS])
        app.after.value[F_HEARTS] = app.after.value[F_MAX_HEARTS];
}

/* Keeps limits, amounts and the checklist in step with the gear choices. */
static void sync_gear(void) {
    gear_apply(&app.gear_before, &app.gear_after, &app.before, &app.after,
               &app.extra_before, &app.extra_after);
}

static void toggle_item(int i) {
    app.item_cursor = i;
    if (!app.loaded || app.extra_before.item[i] == LOCKED) return;
    uint8_t *now = &app.extra_after.item[i];
    if (*now == 1 && app.extra_before.item[i] == 1 && !item_removable(i, &app.extra_before)) {
        message("Cannot remove", "Unequip this item in the game first, in both child and adult form. "
                "The everyday tunics cannot be removed.");
        return;
    }
    *now = !*now;
    app.gear_after.value[GEAR_GAUNTLETS] = 0;
    sync_gear();
}

static void toggle_flag(int c) {
    app.flag_cursor = c;
    int i = category_first(app.category) + c;
    if (app.loaded && app.extra_before.flag[i] != LOCKED) app.extra_after.flag[i] ^= 1;
}

static void set_category(int c) {
    app.category = (c + CATEGORY_COUNT) % CATEGORY_COUNT;
    app.flag_cursor = 0;
}

static void set_group(int g) {
    app.group = (g + GROUP_COUNT + 1) % (GROUP_COUNT + 1);
    app.goal_page = 0;
}

/* Moves one page in whichever list the tab shows, wrapping around. */
static void turn_page(int dir) {
    int *cursor, size, per;
    if (app.tab == TAB_INVENTORY) { cursor = &app.item_cursor; size = ITEM_COUNT; per = ITEMS_PER_PAGE; }
    else if (app.tab == TAB_PROGRESS) {
        cursor = &app.flag_cursor; size = category_size(app.category); per = FLAGS_PER_PAGE;
    } else {
        int list[GOAL_COUNT], n = goal_list(&app, list);
        int pages = n ? (n + GOALS_PER_PAGE - 1) / GOALS_PER_PAGE : 1;
        app.goal_page = (app.goal_page + dir + pages) % pages;
        return;
    }
    int pages = (size + per - 1) / per;
    *cursor = (*cursor / per + dir + pages) % pages * per;
}

static void change_gear(int row, int dir) {
    app.gear_cursor = row;
    if (!app.loaded) return;
    gear_step(&app.gear_before, &app.gear_after, &app.extra_after, row, dir);
    sync_gear();
}

static void set_tab(int t) {
    app.tab = (t + TAB_COUNT) % TAB_COUNT;
    app.cursor = tab_first(app.tab);
}

static void next_slot(int dir) {
    for (int i = 1; i < 6; i++) {
        int s = (app.slot + dir * i + 12) % 6;
        if (app.present[s]) { leave(s); return; }
    }
}

static void dialog_answer(bool ok) {
    Dialog d = app.dialog;
    app.dialog = DLG_NONE;
    if (d == DLG_USER) {
        if (!ok) { offer_user(); return; }
        scan_slots();
        if (app.newest < 0) message("No save slots", "This user's save has no readable slot.");
        else open_slot(app.newest);
    } else if (ok && d == DLG_SAVE) write_save();
    else if (ok && d == DLG_DISCARD) {
        if (pending_slot < 0) quit = true;
        else open_slot(pending_slot);
    }
}

static void press(u64 k) {
    if (app.dialog != DLG_NONE) {
        if (k & HidNpadButton_A) dialog_answer(true);
        else if (k & HidNpadButton_B) dialog_answer(false);
        else if (k & HidNpadButton_Plus) quit = true;
        return;
    }
    if (k & HidNpadButton_Plus) leave(-1);
    else if (k & HidNpadButton_A) ask_save();
    else if (k & HidNpadButton_Minus) export_zip();
    else if (k & HidNpadButton_L) set_tab(app.tab - 1);
    else if (k & HidNpadButton_R) set_tab(app.tab + 1);
    else if (app.tab == TAB_OVERVIEW) {
        if (k & HidNpadButton_AnyLeft) next_slot(-1);
        if (k & HidNpadButton_AnyRight) next_slot(1);
    } else if (app.tab == TAB_GEAR) {
        if (k & HidNpadButton_AnyUp) app.gear_cursor = (app.gear_cursor + GEAR_COUNT - 1) % GEAR_COUNT;
        if (k & HidNpadButton_AnyDown) app.gear_cursor = (app.gear_cursor + 1) % GEAR_COUNT;
        if (k & HidNpadButton_AnyLeft) change_gear(app.gear_cursor, -1);
        if (k & HidNpadButton_AnyRight) change_gear(app.gear_cursor, 1);
        if ((k & HidNpadButton_X) && app.loaded) {
            app.gear_after.value[app.gear_cursor] = app.gear_before.value[app.gear_cursor];
            sync_gear();
        }
    } else if (app.tab == TAB_CHECKLIST) {
        if (k & HidNpadButton_AnyLeft) set_group(app.group - 1);
        if (k & HidNpadButton_AnyRight) set_group(app.group + 1);
        if (k & (HidNpadButton_ZL | HidNpadButton_AnyUp)) turn_page(-1);
        if (k & (HidNpadButton_ZR | HidNpadButton_AnyDown)) turn_page(1);
        if (k & HidNpadButton_Y) { app.incomplete_only = !app.incomplete_only; app.goal_page = 0; }
    } else if (app.tab == TAB_INVENTORY) {
        int step = (k & HidNpadButton_AnyLeft) ? -1 : (k & HidNpadButton_AnyRight) ? 1 :
                   (k & HidNpadButton_AnyUp) ? -3 : (k & HidNpadButton_AnyDown) ? 3 : 0;
        app.item_cursor = (app.item_cursor + step + ITEM_COUNT) % ITEM_COUNT;
        if (k & HidNpadButton_ZL) turn_page(-1);
        if (k & HidNpadButton_ZR) turn_page(1);
        if (k & HidNpadButton_Y) toggle_item(app.item_cursor);
        if (k & HidNpadButton_X) {
            app.extra_after.item[app.item_cursor] = app.extra_before.item[app.item_cursor];
            app.gear_after.value[GEAR_GAUNTLETS] = 0;
        }
    } else if (app.tab == TAB_PROGRESS) {
        int n = category_size(app.category);
        if (k & HidNpadButton_AnyLeft) set_category(app.category - 1);
        else if (k & HidNpadButton_AnyRight) set_category(app.category + 1);
        else if (k & HidNpadButton_AnyUp) app.flag_cursor = (app.flag_cursor + n - 1) % n;
        else if (k & HidNpadButton_AnyDown) app.flag_cursor = (app.flag_cursor + 1) % n;
        if (k & HidNpadButton_ZL) turn_page(-1);
        if (k & HidNpadButton_ZR) turn_page(1);
        if (k & HidNpadButton_Y) toggle_flag(app.flag_cursor);
        if (k & HidNpadButton_X) {
            int i = category_first(app.category) + app.flag_cursor;
            app.extra_after.flag[i] = app.extra_before.flag[i];
        }
    } else {
        int first = tab_first(app.tab), n = tab_count(app.tab);
        if (k & HidNpadButton_AnyUp) app.cursor = first + (app.cursor - first + n - 1) % n;
        if (k & HidNpadButton_AnyDown) app.cursor = first + (app.cursor - first + 1) % n;
        if (k & HidNpadButton_AnyLeft) change(app.cursor, -1, false);
        if (k & HidNpadButton_AnyRight) change(app.cursor, 1, false);
        if (k & HidNpadButton_ZL) change(app.cursor, -10, false);
        if (k & HidNpadButton_ZR) change(app.cursor, 10, false);
        if (k & HidNpadButton_Y) change(app.cursor, 0, true);
        if ((k & HidNpadButton_X) && app.loaded) {
            app.after.value[app.cursor] = app.before.value[app.cursor];
            if (app.after.value[F_HEARTS] > app.after.value[F_MAX_HEARTS])
                app.after.value[F_HEARTS] = app.after.value[F_MAX_HEARTS];
        }
    }
}

static void tap(int x, int y) {
    Hit h = ui_hit(&app, x, y);
    switch (h.kind) {
    case HIT_TAB:    set_tab(h.arg); break;
    case HIT_ITEM:   toggle_item(h.arg); break;
    case HIT_FLAG:   toggle_flag(h.arg); break;
    case HIT_GROUP:  set_group(h.arg); break;
    case HIT_FILTER: app.incomplete_only = !app.incomplete_only; app.goal_page = 0; break;
    case HIT_PAGE:   turn_page(h.arg); break;
    case HIT_CATEGORY: set_category(app.category + h.arg); break;
    case HIT_SLOT:   if (h.arg != app.slot) leave(h.arg); break;
    case HIT_SAVE:   ask_save(); break;
    case HIT_EXPORT: export_zip(); break;
    case HIT_GEAR:   app.gear_cursor = h.arg; break;
    case HIT_GEAR_PREV: change_gear(h.arg, -1); break;
    case HIT_GEAR_NEXT: change_gear(h.arg, 1); break;
    case HIT_SELECT: app.cursor = h.arg; break;
    case HIT_MINUS:  app.cursor = h.arg; change(h.arg, -1, false); break;
    case HIT_PLUS:   app.cursor = h.arg; change(h.arg, 1, false); break;
    case HIT_MAX:    app.cursor = h.arg; change(h.arg, 0, true); break;
    case HIT_OK:     dialog_answer(true); break;
    case HIT_CANCEL: dialog_answer(false); break;
    default: break;
    }
}

int main(void) {
    static u32 canvas[SCREEN_W * SCREEN_H];
    Framebuffer fb;
    if (R_FAILED(framebufferCreate(&fb, nwindowGetDefault(), SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2)))
        return 1;
    if (R_FAILED(framebufferMakeLinear(&fb))) {
        framebufferClose(&fb);
        return 1;
    }
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    hidSetTouchScreenOutputRanges(SCREEN_W, SCREEN_H);  /* ignored if unsupported */
    hidInitializeTouchScreen();

    bool account = R_SUCCEEDED(accountInitialize(AccountServiceType_System));
    app.newest = -1;
    app.cursor = F_RUPEES;
    if (account && R_SUCCEEDED(accountListAllUsers(uids, ACC_USER_LIST_SIZE, &users))) offer_user();
    else message("No save opened", "The console's user list is unavailable. Press + to quit.");

    bool touching = false;
    int redraw = 2;  /* one for each framebuffer */
    while (!quit && appletMainLoop()) {
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad);
        if (down) { press(down); redraw = 2; }

        HidTouchScreenState touch = {0};
        hidGetTouchScreenStates(&touch, 1);
        if (touch.count && !touching) {
            tap(touch.touches[0].x, touch.touches[0].y);
            redraw = 2;
        }
        touching = touch.count > 0;

        if (!redraw) {
            svcSleepThread(16000000);
            continue;
        }
        redraw--;
        ui_draw(&app, canvas);
        u32 stride;
        u8 *out = framebufferBegin(&fb, &stride);
        if (out) {
            for (int y = 0; y < SCREEN_H; y++)
                memcpy(out + y * stride, &canvas[y * SCREEN_W], SCREEN_W * 4);
            framebufferEnd(&fb);
        }
    }

    free(progress.data);
    free(caption.data);
    free(option.data);
    if (mounted) fsdevUnmountDevice(SAVE_DEV);
    if (account) accountExit();
    framebufferClose(&fb);
    return 0;
}

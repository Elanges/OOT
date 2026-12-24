/* OOT save editor for Switch 2 (kaiHEN, libounce). */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <switch.h>
#include "save.h"

#define TITLE_ID 0x0400486024DEC000ULL
#define SAVE_DEV "save"
#define BACKUP_DIR "sdmc:/switch/oot-editor/backup"

static PadState pad;

static u64 wait_key(void) {
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad);
        consoleUpdate(NULL);
        if (down) return down;
    }
    return HidNpadButton_Plus;
}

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
static bool backup(int slot, const Save *p, const Save *c, char *dir, size_t len) {
    time_t now = time(NULL);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", localtime(&now));
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/oot-editor", 0777);
    mkdir(BACKUP_DIR, 0777);
    snprintf(dir, len, BACKUP_DIR "/%s_slot_%02d", stamp, slot);
    if (mkdir(dir, 0777) != 0) return false;
    char path[256];
    snprintf(path, sizeof path, "%s/progress.sav", dir);
    if (!store(path, "wb", p)) return false;
    snprintf(path, sizeof path, "%s/caption.sav", dir);
    return store(path, "wb", c);
}

static void show(const Values *v, int cursor, int slot, const char *msg) {
    consoleClear();
    printf("OOT save editor - slot_%02d\n\n", slot);
    for (int f = 0; f < F_COUNT; f++) {
        printf("%c %-22s ", f == cursor ? '>' : ' ', field_name(f));
        if (f == F_HEARTS || f == F_MAX_HEARTS) printf("%.2f", v->value[f] / 4.0);
        else if (f == F_MAGIC) printf("%.1f", v->value[f] / 10.0);
        else printf("%d", v->value[f]);
        printf("%s\n", v->locked[f] ? "  (locked)" : "");
    }
    printf("\nUp/Down select  Left/Right -/+1  L/R -/+10  Y max\n");
    printf("A save  B back  + quit\n%s\n", msg);
    consoleUpdate(NULL);
}

/* Returns true when the user wants to quit the program. */
static bool edit_slot(int slot) {
    char pp[64], cp[64], msg[320] = "";
    snprintf(pp, sizeof pp, SAVE_DEV ":/slot_%02d/progress.sav", slot);
    snprintf(cp, sizeof cp, SAVE_DEV ":/slot_%02d/caption.sav", slot);
    Save p = {0}, c = {0};
    Values before, after;
    const char *err = NULL;
    bool quit = false;
    if (!load(pp, &p, PROGRESS_HEADER) || !load(cp, &c, CAPTION_HEADER)) err = "Cannot read this slot";
    else err = values_read(&p, &c, &before);
    if (err) {
        printf("\n%s. Press a button.\n", err);
        wait_key();
        goto done;
    }
    after = before;
    int cursor = 0;
    while (appletMainLoop()) {
        show(&after, cursor, slot, msg);
        u64 k = wait_key();
        if (k & HidNpadButton_Plus) { quit = true; break; }
        if (k & HidNpadButton_B) break;
        if (k & HidNpadButton_AnyUp) cursor = (cursor + F_COUNT - 1) % F_COUNT;
        if (k & HidNpadButton_AnyDown) cursor = (cursor + 1) % F_COUNT;

        int delta = 0;
        if (k & HidNpadButton_AnyLeft) delta = -1;
        if (k & HidNpadButton_AnyRight) delta = 1;
        if (k & HidNpadButton_L) delta = -10;
        if (k & HidNpadButton_R) delta = 10;
        if (!after.locked[cursor] && (delta || (k & HidNpadButton_Y))) {
            int step = cursor == F_MAX_HEARTS ? 4 : field_step(cursor);
            int max = cursor == F_HEARTS ? after.value[F_MAX_HEARTS] : before.max[cursor];
            int min = cursor == F_MAX_HEARTS ? 12 : 0;
            long v = (k & HidNpadButton_Y) ? max : after.value[cursor] + (long)delta * step;
            if (v > max) v = max;
            if (v < min) v = min;
            after.value[cursor] = v;
            if (after.value[F_HEARTS] > after.value[F_MAX_HEARTS])
                after.value[F_HEARTS] = after.value[F_MAX_HEARTS];
            msg[0] = 0;
        }

        if (k & HidNpadButton_A) {
            if (!memcmp(before.value, after.value, sizeof before.value)) {
                snprintf(msg, sizeof msg, "Nothing changed.");
                continue;
            }
            char dir[192];
            if (!backup(slot, &p, &c, dir, sizeof dir)) {
                snprintf(msg, sizeof msg, "Backup failed. Save NOT written.");
                continue;
            }
            err = values_write(&p, &c, &before, &after);
            if (!err && (!store(pp, "r+b", &p) || !store(cp, "r+b", &c))) err = "Write failed";
            if (!err && R_FAILED(fsdevCommitDevice(SAVE_DEV))) err = "Commit failed";
            if (err) {
                /* Uncommitted writes are dropped when the save is unmounted. */
                printf("\n%s. Nothing committed. Press a button.\n", err);
                wait_key();
                break;
            }
            before = after;
            snprintf(msg, sizeof msg, "Saved. Backup: %s", dir);
        }
    }
done:
    free(p.data);
    free(c.data);
    return quit;
}

/* Mounts the game's save for the first console user that has one. */
static bool mount_save(void) {
    AccountUid uids[ACC_USER_LIST_SIZE];
    s32 count = 0;
    if (R_FAILED(accountListAllUsers(uids, ACC_USER_LIST_SIZE, &count))) return false;
    for (s32 i = 0; i < count; i++) {
        if (R_FAILED(fsdevMountSaveData(SAVE_DEV, TITLE_ID, uids[i]))) continue;
        printf("Save found for user %d of %d. A: use it   B: next\n", i + 1, count);
        if (wait_key() & HidNpadButton_A) return true;
        fsdevUnmountDevice(SAVE_DEV);
    }
    return false;
}

int main(void) {
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);

    bool account = R_SUCCEEDED(accountInitialize(AccountServiceType_System));
    if (!account || !mount_save()) {
        printf("\nNo save opened. Is the game's save on this console?\nPress a button.\n");
        wait_key();
    } else {
        int slot = 0;
        while (appletMainLoop()) {
            consoleClear();
            printf("Close the game first.\n\nSlot: < slot_%02d >\n\n", slot);
            printf("Left/Right choose  A open  + quit\n");
            u64 k = wait_key();
            if (k & HidNpadButton_Plus) break;
            if (k & HidNpadButton_AnyLeft) slot = (slot + 5) % 6;
            if (k & HidNpadButton_AnyRight) slot = (slot + 1) % 6;
            if ((k & HidNpadButton_A) && edit_slot(slot)) break;
        }
        fsdevUnmountDevice(SAVE_DEV);
    }
    if (account) accountExit();
    consoleExit(NULL);
    return 0;
}

#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "save.h"

#define SCREEN_W 1280
#define SCREEN_H 720
#define THUMB_W 480
#define THUMB_H 270

typedef enum { TAB_OVERVIEW, TAB_STATS, TAB_ITEMS, TAB_KEYS, TAB_COUNT } Tab;
typedef enum { DLG_NONE, DLG_MESSAGE, DLG_SAVE, DLG_DISCARD, DLG_USER } Dialog;

/* What a tap means. */
typedef enum { HIT_NONE, HIT_TAB, HIT_SLOT, HIT_SAVE, HIT_SELECT, HIT_MINUS, HIT_PLUS,
    HIT_MAX, HIT_OK, HIT_CANCEL } HitKind;
typedef struct { HitKind kind; int arg; } Hit;

typedef struct {
    Tab tab;
    Dialog dialog;
    char status[96], title[64], message[192];
    bool loaded, has_thumb, present[6];
    int slot, newest, cursor;
    Values before, after;
    SlotInfo info[6];
    uint32_t thumb[THUMB_W * THUMB_H];
} App;

void ui_draw(const App *app, uint32_t *pixels);   /* SCREEN_W x SCREEN_H, RGBA */
Hit ui_hit(const App *app, int x, int y);         /* uses the last drawn frame */
int tab_first(Tab tab);                            /* first field on a tab */
int tab_count(Tab tab);                            /* number of fields on a tab */
/* Decodes a JPEG into app->thumb. */
bool ui_load_thumb(App *app, const uint8_t *jpeg, size_t size);

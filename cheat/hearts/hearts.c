// SPDX-License-Identifier: GPL-2.0-only
// Infinite hearts for The Legend of Zelda: Ocarina of Time (Switch 2),
// update v131072 only, loaded into the game by kaiHEN's LayeredFS.
//
// A low-priority thread refills Link's health whenever it drops. It changes no
// game code and no save file. Every pointer is checked before it is followed,
// and nothing is written unless both of Link's C++ type tables match, so on any
// other version of the game it does nothing.
//
// The addresses come from PracticeROM's sloperinaGZ
// (https://github.com/PracticeROM/sloperina).
#ifdef HOST_TEST
#include "test_stubs.h"
#else
#include <switch/types.h>
#include <switch/result.h>
#include <switch/kernel/svc.h>
/// rtld keeps its record of this module here; MOD0 points at it.
__attribute__((visibility("hidden"), aligned(16))) u8 heartsModuleObject[0x400];
#endif

// Offsets in the game's main module (build ID E0F3CCFAF50065AE...).
#define VT_LINK  0x4B25E18u
#define VT_PARAM 0x4B63438u
static const struct { u32 global, member; } linkPaths[] = {
    { 0x4E371D0u, 0x480 }, { 0x4E94858u, 0x2E0 }, { 0x4E935B8u, 0xEF8 },
    { 0x4E94860u, 0x328 }, { 0x4E94368u, 0xD70 },
};

// Health is counted in quarter hearts: 3 to 20 hearts.
#define HEALTH_MIN_MAX 12
#define HEALTH_MAX_MAX 80

static bool allowed(u64 addr, u64 size, u32 perm) {
    MemoryInfo info;
    u32 page;
    if (addr < 0x1000 || R_FAILED(svcQueryMemory(&info, &page, addr)))
        return false;
    return (info.perm & perm) == perm && addr >= info.addr &&
           addr + size <= info.addr + info.size;
}

/// The pointer stored at addr, or 0 if it can't be read.
static u64 readPtr(u64 addr) {
    if ((addr & 7) || !allowed(addr, 8, Perm_R))
        return 0;
    return *(const volatile u64*)addr;
}

/// Link's actor, given where the game's main module starts.
static u64 findLink(u64 base) {
    for (unsigned i = 0; i < sizeof linkPaths / sizeof linkPaths[0]; i++) {
        const u64 holder = readPtr(base + linkPaths[i].global);
        const u64 actor = holder ? readPtr(holder + linkPaths[i].member) : 0;
        if (actor && readPtr(actor) == base + VT_LINK)
            return actor;
    }
    return 0;
}

/// Looks through the process's code modules for the one Link's type belongs to.
static u64 findMain(void) {
    u64 addr = 0;
    for (;;) {
        MemoryInfo info;
        u32 page;
        if (R_FAILED(svcQueryMemory(&info, &page, addr)))
            return 0;
        if ((info.type & 0xFF) == MemType_CodeStatic && (info.perm & Perm_X) &&
            findLink(info.addr))
            return info.addr;
        const u64 next = info.addr + info.size;
        if (next <= addr)
            return 0;
        addr = next;
    }
}

/// Fills Link's health to his maximum. Leaves it alone at zero, so a death
/// that has already happened plays out normally.
static void refill(u64 base, u64 actor) {
    const u64 state = readPtr(actor + 8);
    const u64 params = state ? readPtr(state + 0x6A0) : 0;
    const u64 cur = params ? readPtr(params + 0x1C10) : 0;
    const u64 max = params ? readPtr(params + 0x1C18) : 0;
    if (!cur || !max || readPtr(cur) != base + VT_PARAM || readPtr(max) != base + VT_PARAM)
        return;
    if (!allowed(cur + 8, 4, Perm_Rw) || !allowed(max + 8, 4, Perm_R))
        return;
    volatile s32* health = (volatile s32*)(cur + 8);
    const s32 full = *(const volatile s32*)(max + 8);
    if (full >= HEALTH_MIN_MAX && full <= HEALTH_MAX_MAX && *health > 0 && *health < full)
        *health = full;
}

static void tick(u64* base) {
    if (!*base)
        *base = findMain();
    if (*base) {
        const u64 actor = findLink(*base);
        if (actor)
            refill(*base, actor);
    }
}

#ifndef HOST_TEST
static __attribute__((aligned(0x1000))) u8 s_stack[0x4000];

static void run(void* arg) {
    (void)arg;
    u64 base = 0;
    for (;;) {
        tick(&base);
        // Often while playing; rarely while looking for Link (title screen).
        svcSleepThread(base ? 10000000LL : 1000000000LL);
    }
}

/// rtld runs this (DT_INIT) before the game's main.
__attribute__((visibility("hidden"))) void heartsInit(void) {
    u64 priorities = 0;
    if (R_FAILED(svcGetInfo(&priorities, InfoType_PriorityMask, CUR_PROCESS_HANDLE, 0)) ||
        !priorities)
        return;
    int lowest = 63; // the highest number is the lowest priority
    while (lowest > 0 && !(priorities & (1ull << lowest)))
        lowest--;
    Handle thread = INVALID_HANDLE;
    if (R_SUCCEEDED(svcCreateThread(&thread, (void*)run, NULL, s_stack + sizeof s_stack,
                                    lowest, -2))) {
        svcStartThread(thread);
        svcCloseHandle(thread); // a started thread runs on
    }
}
#endif

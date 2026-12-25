# OOT save editor for Switch 2 (NRO source)

A partial C port of OOT SW2SE 1.1.0 (MIT, see LICENSE). It compiles, but has
**not been run on a console**. The save logic was tested on a PC with synthetic saves only.

## Download

Get `oot-editor.nro` from this repository's Releases page. Each push to `main`
builds and publishes a new pre-release.

## Run

1. Back up your save with another tool first.
2. Copy `oot-editor.nro` to `/switch/` on the microSD card.
3. With kaiHEN running, open hbmenu through a game other than Ocarina of Time.
4. Pick the user. The newest save slot opens. Edit, then press A to save.

Controls: L/R tabs, Up/Down select, Left/Right -/+1, ZL/ZR -/+10, Y max, X reset,
A save, + quit. Buttons can also be tapped.

Before writing, the original files are copied to `/switch/oot-editor/backup/`.

## Included

Overview with screenshot, checklist, rupees, hearts, magic, adding and removing
inventory items and equipment, supplies, small keys, progress (story) flags.

Checklist: Left/Right category, Y missing only. Inventory and Progress: Y toggles,
ZL/ZR pages. Equipped items must be unequipped in the game before removal.

The Gear tab sets the wallet, bag sizes, bottle count, worn gauntlets and voice
language. Export ZIP (or the - button) writes the slot with pending edits to
`/switch/oot-editor/export/` without changing the game save. The ZIP holds the
save files only, with no backup manifest.

## Not included

Changing what is inside a bottle. The original editor does not do this either.

To use your own icon, replace `icon.jpg` with a 256x256 JPEG and push.

## Infinite hearts (experimental)

A separate in-game module for kaiHEN: see [cheat/hearts](cheat/hearts/README.md).

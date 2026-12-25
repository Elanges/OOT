# Infinite hearts (experimental)

For Ocarina of Time on Switch 2, **version 131072 only**, on a console running
kaiHEN with mods (LayeredFS) turned on. Not yet confirmed on a console.

Link's health refills as soon as it drops. A single hit that takes all of it
can still defeat him. No game code or save file is changed by the module.

## Install

1. Close the game.
2. Unzip `oot-infinite-hearts.zip` to the root of the SD card. It adds
   `kaihen/contents/0400486024DEC000/exefs/subsdk9`.
   If that file already exists, another mod is using it: don't overwrite it.
3. Start the game, load a save and take a hit.

## Remove

Close the game and delete
`sdmc:/kaihen/contents/0400486024DEC000/exefs/subsdk9`.

## If it doesn't work

`sdmc:/kaihen/layeredfs/status.txt` says whether mods are on and which folder
the last game's mods were read from.

## Credits and licence

GPL-2.0-only (see `LICENSE`), unlike the rest of this repository. The module
layout is adapted from [kaiHEN](https://github.com/ouncebrew/kaihen); the game
addresses come from [sloperinaGZ](https://github.com/PracticeROM/sloperina).

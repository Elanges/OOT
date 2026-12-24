# OOT save editor for Switch 2 (NRO source)

A partial C port of OOT SW2SE 1.1.0 (MIT, see LICENSE). **Not yet compiled for the
console or run on one.** The save logic was tested on a PC with synthetic saves only.

## Build (pick one)

GitHub, nothing to install: create a repository, upload these files (including
`.github`), open Actions, run "Build NRO", download the `oot-editor-nro` artifact.

Docker on your PC:

    git clone https://github.com/ouncebrew/ounce-devkit
    docker build -t ounce-devkit ounce-devkit
    docker run --rm -v "$PWD:/build/oot" -w /build/oot ounce-devkit make

## Run

1. Back up your save with another tool first.
2. Copy `oot-editor.nro` to `/switch/` on the microSD card.
3. With kaiHEN running, open hbmenu through a game other than Ocarina of Time.
4. Pick the user and slot, edit, press A to save.

Before writing, the original files are copied to `/switch/oot-editor/backup/`.

## Included

Rupees, hearts, max hearts, magic, ammo and other counts, small keys.

## Not included

Adding or removing items, bottles, bag and wallet upgrades, flags, language,
checklist, ZIP export, newest-slot detection. Use the original editor for these.

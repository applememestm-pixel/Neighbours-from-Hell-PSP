# Neighbours from Hell PSP v60 — CeZeOs
Source-only PSP fan port checkpoint, based on the tested local v59 runtime and the public v46 history. Maintainer: VPST from CeZeOs™ (https://t.me/ShadowIn_TheNight).

**No commercial game resources or soundtrack are supplied or downloaded by this repository.** Use your own authorized original local game resources and the privately assembled v59 data.

## Build
Install PSPSDK and export PSPDEV, PATH as required by your local toolchain:
```sh
export PSPDEV=/opt/pspdev
export PATH="$PSPDEV/bin:$PATH"
make -C source -j2
```
This builds the code-only EBOOT. Keep it alongside your existing authorized local v59 data. Generate four newly required WC animation pages from your own extracted original graphics/XML:
```sh
python tools/import-wc-v60.py /path/to/authorized/local/original-reference source /path/to/private-overlay
```
The original reference root contains gamedata and gfxdata. Copy the four generated actions_v44/a0451..a0454.p44 files into the private game folder. The importer checks existing generated metadata and will not change a matching v60 source header. Requires Python and Pillow. It does not download assets. Apply only to a separate local game copy and preserve saves; never put the asset overlay into a public repository.

## v60 fixes
- Laxative reaction interrupts the normal Sofa seating loop, follows the WC route at source run speed using authored WC clips, resumes routine.
- Authoritative rating capped at 100; internal raw rating tracked separately for debugging, animation and score presentation are allowed to settle.
- Floor contacts retain actual NPC position and source hotspot; no teleport onto trap origin.
- Thought icon alpha bounds are fit to fixed HUD dimensions without distorting icon aspect.
- House tiles share exact endpoints; nearest only for house tiles. Source layer-2 furniture draws before side-door composite, preserving layer-3 ownership.

See docs/QA-v60.md for evidence and remaining limitations. Original commercial HAL exact timing and all conditional paths are not claimed equivalent. Public source does not include game binaries, imported art, original audio, game-data bundles, game saves, or private QA captures. Existing older releases/branches remain untouched.

## Credits / license
See LICENSE and THIRD_PARTY_NOTICES.md. Original Neighbours from Hell rights belong to their respective owners; this project is unaffiliated.

# Neighbours from Hell — PSP fan port v46 hotfix / CeZeOs

Unofficial PSP homebrew engine, **VPST from CeZeOs™**, based on the MIT work by dntrnk. See [credits and licenses](THIRD_PARTY_NOTICES.md). The original game's rights remain with their holders.

## Download and install privately

This package contains C source, an asset-free prebuilt PSP executable, offline tools and checksums. No commercial artwork, audio, screenshots, saves, disc images or extracted game-data bundles are included. It is not a standalone full game.

The verified upgrade path requires **your own prepared v40** PSP folder, and the `gamedata` and `gfxdata` directories extracted from your authorized original PC copy. This release does not fetch those resources. Install Python 3, Pillow and NumPy (`requirements.txt`), then run:

```sh
python3 -m pip install -r requirements.txt
python3 tools/assemble_v46_from_local.py /path/to/local-v40/NFH /path/to/private-v46/NFH --gamedata /path/to/gamedata --gfxdata /path/to/gfxdata
```

The input stays unchanged. The tool locally rebuilds animation textures, checks the original frame packing and every generated file against the tested SHA-256 manifest, and preserves the locally supplied XMB assets, saves and audio. It refuses incompatible inputs and creates the new output folder only after verification. No PSPSDK required for this upgrade. Back up your current PSP folder, copy the private output under `PSP/GAME/` on a homebrew-capable PSP and safely eject. Do not upload or distribute the private assembled output.

If you have an older prepared version: use the historical **v40 main branch** and its installer first. A fresh installer from a bare PC disc is not complete; the intermediate local importer is in `tools/import-pc/`. No one-click fresh installation or original game artwork is included here.

## Build source

Install PSPSDK/PSPDEV with libpng, zlib and VRAM library, put `psp-config` on PATH and run `make -C source`. The generated headers contain only functional atlas coordinates/timings and memory-size metadata, not source artwork or audio. The executable has no bundled image/audio sections. `make -C source test-menu-nav` can run independently; full native tests require your own prepared local runtime data. See [QA-v46](docs/QA-v46.md).

## По-русски

Это хотфикс v46 с исходниками, готовым EBOOT **без оригинальных ресурсов** и офлайн-сборщиком. Для обновления нужна собственная подготовленная v40 и извлечённые `gamedata` / `gfxdata` из своей копии оригинальной PC-игры (не скачиваются скриптом). Команда выше создаёт новую папку, проверяет все 412 изменённых файлов и сохраняет исходную папку нетронутой. Собирать PSPSDK не надо. Резервную копию PSP/GAME/NFH сделай перед заменой; собранные личные игровые ресурсы не выкладывай. Проверены реальная победа, пакость с шариками, обнаружение, лай/оглушение и корректная дверь после восстановления; подробности и ограничения в QA-v46.

# Neighbours from Hell — PSP fan port v40 / CeZeOs

Unofficial PSP homebrew runtime, **VPST from CeZeOs™**, based on the MIT base by dntrnk. All rights to the original game remain with its rights holders. See [credits and licenses](THIRD_PARTY_NOTICES.md).

## What you download

This package includes the v40 PSP runtime (`binary/EBOOT.PBP`), its C source, local resource-preparation tools and QA notes. It contains no original textures, music, effects, commercial game data, screenshots or disc image. **It is not a standalone full game**. Do not redistribute any private output with original resources.

### Existing v37/v38/v39 prepared local resources (verified upgrade path)

Install Python 3, [Pillow](https://pypi.org/project/Pillow/), NumPy and Noto Sans fonts (Regular and Bold; Linux defaults to `/usr/share/fonts/noto`). From this directory:

```sh
python3 -m pip install -r requirements.txt
python3 tools/assemble_from_local.py /path/to/your/local/NFH /path/to/private-output/NFH --font-dir /path/to/noto
```

The compatible base folder must contain the owner's own prepared `EBOOT.PBP`, `assets_converted/`, `runtime_data/`, and optional `audio/`. The script checks known hashes, rebuilds selector graphics and credits from the supplied local images, preserves the base's local XMB resources, replaces only executable code, verifies all 13 changed files and creates a new output folder. It never modifies the source. Place the **private** output folder under `PSP/GAME/` on a homebrew-capable PSP; keep your own backups. Do not put it in a publicly shared archive.

### Starting from your own original PC game copy (new local importer)

Use the original PC disc image you already possess, or the installed data directory containing `gamedata.bnd`, `gfxdata.bnd` and `sfxdata.bnd`. This **offline** installer never runs any PC installer or fetches game resources. Install Python 3, requirements (`python3 -m pip install -r requirements.txt`), Noto Sans Regular/Bold, 7-Zip CLI for ISO input and FFmpeg for local audio conversion.

```sh
python3 tools/install_from_pc.py /path/to/your/NFH.iso /path/to/private/NFH --font-dir /path/to/noto
```

If you have installed PC data, replace the ISO path with the directory containing the original BND archives. To intentionally omit audio, add `--no-audio`. The installer performs validated ZIP extraction of XML/TGA, generates 17 source-derived scenes and gameplay manifests, converts original RGB565/ARGB4444 textures, prepares the alternate menu/HUD, selector thumbnails, genuine character/door/pet/inventory atlas art, and optionally converts the exact 13 original tracks and 7 effects from **your** `sfxdata.bnd` to local runtime PCM. It does not fetch, synthesize or recreate missing music. If any requested audio is missing, it stops without installing a partial folder. No game assets enter the repository.

**Important:** the PC-only importer uses a regenerated alternate UI (not pixel-identical to the previous legacy fan-port UI; English briefing text is a short generic instruction, and the studio intro is optional/omitted). Data and mechanics come from the original files. Initial emulator smoke tests passed; not every episode has been played through and physical PSP startup/perf still require testing. The original-only alternative is experimental and separate from the verified v37→v40 upgrade. Generated output is private and may contain copyrighted game resources; do NOT put it on Telegram/GitHub.

## Build the executable

Install PSPSDK/PSPDEV with libpng, zlib and the VRAM library, put `psp-config` on PATH, then `make -C source`. No assets are embedded. `make -C source test-menu-nav` is an independent native test. The wider native game tests require compatible local prepared `runtime_data` and assets; they are not distributed here.

See [QA evidence and limitations](docs/QA-v40.md). Code-only binary SHA256: `fa499a22347c9eb6edf3ea3de3ccdc98f48a6e483e502f357414f6bab89912c9`.

## Кратко по-русски

В архиве — исходники и готовый EBOOT.PBP **только с кодом** v40. Оригинальных картинок, музыки, звуков, ресурсов и образа игры нет. Чтобы обновить личную подготовленную копию v37–v39, установи Python/Pillow/NumPy и шрифты Noto Sans, затем запусти `tools/assemble_from_local.py <папка-твоей-копии-NFH> <новая-папка-NFH>`. Скрипт проверит все 13 файлов, сохранит исходник и подготовит новую локальную папку. Для собственной PC-копии появилась отдельная экспериментальная установка: `python3 tools/install_from_pc.py <твой-ISO-или-папка-с-BND> <новая-личная-папка-NFH>`. Она готовит 17 уровней, альтернативный интерфейс, подлинные локальные текстуры/анимации и при наличии оригинального sfxdata.bnd — звук. Ничего не скачивает. Первая проверка запуска в эмуляторе пройдена; UI отличается от старой версии и полная физическая проверка ещё не выполнена. Не выкладывай личную собранную папку с оригинальными ресурсами: свободно распространять предназначен этот архив кода.

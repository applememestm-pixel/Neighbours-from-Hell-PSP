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

### Starting from your own original PC game copy (import stages, not yet a complete installer)

`tools/import-pc/` contains the existing converter for extracted gameplay XML and graphics. It accepts local files only. After extracting the `gamedata` and `gfxdata` bundles from your own authorized game copy (bundle extraction not included), run:

```sh
python3 tools/import-pc/pc_xml_import.py /path/to/gamedata work/season1-ir.json
python3 tools/import-pc/asset_import.py /path/to/gamedata /path/to/gfxdata work/assets
python3 tools/import-pc/pack_runtime_data.py work/season1-ir.json work/assets/graphics-manifest.json work/runtime_data
```

The importer is an intermediate pipeline. `scene_gameplay_import.py` also requires local generic object definitions. Additional conversion of exact v40 parity graphics/animation tables, credits and input layouts is necessary before a fresh PC copy is playable. This release does **not** include or download those resources and does not promise a one-click fresh installation; the verified path is the local prepared base upgrade above. The audio content is optional to the importer and must originate from the owner's own copy.

## Build the executable

Install PSPSDK/PSPDEV with libpng, zlib and the VRAM library, put `psp-config` on PATH, then `make -C source`. No assets are embedded. `make -C source test-menu-nav` is an independent native test. The wider native game tests require compatible local prepared `runtime_data` and assets; they are not distributed here.

See [QA evidence and limitations](docs/QA-v40.md). Code-only binary SHA256: `fa499a22347c9eb6edf3ea3de3ccdc98f48a6e483e502f357414f6bab89912c9`.

## Кратко по-русски

В архиве — исходники и готовый EBOOT.PBP **только с кодом** v40. Оригинальных картинок, музыки, звуков, ресурсов и образа игры нет. Чтобы обновить личную подготовленную копию v37–v39, установи Python/Pillow/NumPy и шрифты Noto Sans, затем запусти `tools/assemble_from_local.py <папка-твоей-копии-NFH> <новая-папка-NFH>`. Скрипт проверит все 13 файлов, сохранит исходник и подготовит новую локальную папку. Для запуска с чистого PC-диска пока требуется дополнительная подготовка ресурсов; импорт XML/графики в отдельном каталоге `tools/import-pc` — не готовый однокнопочный установщик. Не выкладывай личную собранную папку с оригинальными ресурсами: свободно распространять предназначен этот архив кода.

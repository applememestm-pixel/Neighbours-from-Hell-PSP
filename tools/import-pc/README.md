# Native level intake prototype

This is the first isolated importer stage for the PSP port. It validates and stages JSON level definitions that already match the MIT PSP recreation's native schema. It checks required fields and room/door references, emits deterministic UTF-8 JSON and a SHA-256 manifest, and does not copy assets or audio.

Usage:

```sh
./nfh_import.py ../silent-demo/build/data/levels ./out
```

Scope limits: the available upstream checkout contains only `tutorial_1` and `level_peep` JSON. It does not contain the PC game's original script/container format, an authoritative PC-to-PSP converter, or a legally supplied PC installation. This tool therefore does **not** claim to decode original PC scripts or to produce a complete season. A dedicated source adapter can be added when format documentation or user-supplied authorized files become available. Referenced THQ asset paths are retained, not bundled; music and other audio are deliberately omitted.

## PC XML adapter

`pc_xml_import.py` reads the user-provided `gamedata.bnd` extraction and writes a normalized intermediate representation (IR):

```sh
./pc_xml_import.py /path/to/gamedata-xml out/season1-ir.json
```

It recognizes the UTF-16 and Windows-1252 source encodings, tolerates XML fragments with multiple top-level elements, records source hashes and preserves each parsed tag/attribute/text/child in order. It includes the campaign index, per-episode XML and briefing XML. It omits `sfxdata.xml` and never reads the separate sound archive. The IR is an intermediate format, not yet a PSP runtime loader; object behavior and coordinate projection still require a native runtime adapter.

The IR also includes a typed `scene_layout` for each level: PC world size, rooms, paths, floors, doors, objects, actors, and neighbor routes. Coordinate values remain in the source PC coordinate basis so the PSP camera projection can be calibrated independently.

## Texture conversion and PSP package

```sh
./asset_import.py /path/to/gamedata-xml /path/to/gfxdata-extracted out/assets
./pack_runtime_data.py out-pc/season1-ir.json out/assets/graphics-manifest.json /path/to/psp/runtime_data
```

The current user's data resolved 3,395 unique TGA files across all 17 episodes. The graphics manifest maps the 9,111 animation frame slots to PNG files. `pack_runtime_data.py` splits the scene IR by episode and graphics metadata by object; it explicitly warns that object metadata is not a request to decode all frames at once. Load the active episode and needed textures on demand, then free them. The C loader in `season1-runtime/src/engine/pc_import/pc_scene.c` reads the per-episode PC room geometry/routes and verifies reciprocal door links. It does not yet implement actor behavior or the PSP screen-space projection.

Large referenced TGA frames are split into no-larger-than-512×512 PNG tiles with `source_rect_pc` coordinates. The current data makes 3,510 PNG tiles from 3,395 source TGAs. PPSSPP Headless loaded all six tiles for the oversized tutorial house asset when the probe switched and freed textures sequentially.

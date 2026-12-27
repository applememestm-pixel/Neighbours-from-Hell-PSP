#!/usr/bin/env python3
"""Convert referenced PC TGA frames to PSP-readable PNG and build scene manifests."""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path, PurePosixPath
from PIL import Image
from pc_xml_import import ImportFailure, pair, parse_xml

LEVEL_DIR = re.compile(r"(?:tutorial_[1-9]|level_[A-Za-z0-9_]+)\Z")

def safe_parts(value: str) -> tuple[str, ...]:
    p = PurePosixPath(value.replace("\\", "/"))
    if p.is_absolute() or any(x in ("..", "") for x in p.parts):
        raise ImportFailure(f"unsafe source asset path: {value!r}")
    return p.parts

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("xml_root", type=Path, help="unpacked gameplay XML root")
    ap.add_argument("asset_root", type=Path, help="unpacked graphics archive root")
    ap.add_argument("output", type=Path, help="new output directory for PNGs and manifests")
    args = ap.parse_args()
    if args.output.exists() and any(args.output.iterdir()):
        print(f"refusing non-empty output: {args.output}", file=sys.stderr)
        return 2
    index = {p.relative_to(args.asset_root).as_posix().casefold(): p for p in args.asset_root.rglob("*") if p.is_file()}
    levels = sorted(p for p in args.xml_root.iterdir() if p.is_dir() and LEVEL_DIR.fullmatch(p.name))
    if not levels:
        print("no episode directories", file=sys.stderr)
        return 2
    cache: dict[tuple[str, str], dict] = {}
    result = {"schema": "nfh-pc-graphics-ir", "version": 1, "episodes": [], "source_format": "PC TGA + gfxdata.xml/anims.xml", "audio": "omitted"}
    try:
        for level in levels:
            gfx_path = level / "gfxdata.xml"
            anim_path = level / "anims.xml"
            if not gfx_path.is_file() or not anim_path.is_file():
                raise ImportFailure(f"{level.name}: missing gfxdata.xml or anims.xml")
            gfx_root, _, _ = parse_xml(gfx_path)
            anim_root, _, _ = parse_xml(anim_path)
            objects = []
            obj_images: dict[str, dict[str, dict]] = {}
            for obj in gfx_root.findall("object"):
                obj_name = obj.get("name", "")
                if not obj_name:
                    raise ImportFailure(f"{gfx_path}: object without name")
                entries = []
                image_map = {}
                for f in obj.findall(".//file"):
                    image = f.get("image", "")
                    if not image:
                        raise ImportFailure(f"{gfx_path}: file entry without image in {obj_name}")
                    rel = PurePosixPath(*safe_parts(obj_name), *safe_parts(image)).as_posix()
                    source = index.get(rel.casefold())
                    if source is None:
                        raise ImportFailure(f"{level.name}: unresolved TGA {rel}")
                    key = (level.name, rel.casefold())
                    record = cache.get(key)
                    if record is None:
                        out_path = args.output.joinpath(level.name, *safe_parts(obj_name))
                        tiles = []
                        with Image.open(source) as im:
                            im.load()
                            width, height = im.size
                            out_path.mkdir(parents=True, exist_ok=True)
                            rgba = im.convert("RGBA")
                            if width <= 512 and height <= 512:
                                out_rel = PurePosixPath(level.name, *safe_parts(obj_name), Path(image).with_suffix(".png").name).as_posix()
                                rgba.save(args.output.joinpath(*PurePosixPath(out_rel).parts), "PNG", optimize=True)
                                tiles.append({"png": out_rel, "source_rect_pc": [0, 0, width, height], "width": width, "height": height})
                            else:
                                for tile_y, top in enumerate(range(0, height, 512)):
                                    for tile_x, left in enumerate(range(0, width, 512)):
                                        tile = rgba.crop((left, top, min(left + 512, width), min(top + 512, height)))
                                        tile_name = f"{Path(image).stem}.tile-{tile_x:03d}-{tile_y:03d}.png"
                                        tile_rel = PurePosixPath(level.name, *safe_parts(obj_name), tile_name).as_posix()
                                        tile.save(args.output.joinpath(*PurePosixPath(tile_rel).parts), "PNG", optimize=True)
                                        tiles.append({"png": tile_rel, "source_rect_pc": [left, top, tile.width, tile.height], "width": tile.width, "height": tile.height})
                        source_hash = hashlib.sha256(source.read_bytes()).hexdigest()
                        record = {"source_tga": source.relative_to(args.asset_root).as_posix(), "source_sha256": source_hash, "png": tiles[0]["png"] if len(tiles) == 1 else None, "tiles": tiles, "width": width, "height": height}
                        cache[key] = record
                    entry = dict(record)
                    if f.get("offset") is not None:
                        entry["offset_pc"] = pair(f.get("offset"), f"{level.name}/{obj_name}/{image}/offset")
                    entries.append(entry)
                    image_map[Path(image).name.casefold()] = entry
                objects.append({"name": obj_name, "frames": entries})
                obj_images[obj_name] = image_map
            animations = []
            for obj in anim_root.findall("object"):
                obj_name = obj.get("name", "")
                regions = [{"attributes": dict(r.attrib)} for r in obj.findall("region")]
                for anim in obj.findall("animation"):
                    frames = []
                    for frame in anim.findall("frame"):
                        gfx = frame.get("gfx")
                        attrs = {k: v for k, v in frame.attrib.items() if k.casefold() not in {"sfx", "sound", "audio"}}
                        if not gfx:
                            frames.append({"png": None, "frame_kind": "empty_or_hold", "attributes": attrs})
                            continue
                        found = obj_images.get(obj_name, {}).get(Path(gfx).name.casefold())
                        if found is None:
                            raise ImportFailure(f"{level.name}: animation {obj_name}/{anim.get('name')} refers to unmapped frame {gfx!r}")
                        frames.append({"png": found["png"], "tiles": found["tiles"], "source_tga": found["source_tga"], "attributes": attrs})
                    animations.append({"object": obj_name, "name": anim.get("name", ""), "type": anim.get("type", ""), "regions_pc": regions, "frames": frames, "attributes": dict(anim.attrib)})
            result["episodes"].append({"id": level.name, "objects": objects, "animations": animations})
    except (OSError, UnicodeError, ValueError, ImportFailure, ET.ParseError) as exc:
        print(f"graphics import failed: {exc}", file=sys.stderr)
        return 1
    result["unique_tga_count"] = len(cache)
    result["max_png_tile_dimension"] = 512
    args.output.mkdir(parents=True, exist_ok=True)
    manifest = args.output / "graphics-manifest.json"
    manifest.write_text(json.dumps(result, ensure_ascii=False, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"converted {len(cache)} unique TGA frames across {len(levels)} episodes; manifest={manifest}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Import the user's PC NFH gameplay XML into a portable JSON IR.

This is a data converter only. It never launches or extracts executable files,
never reads the separate sound-data archive, and does not claim the IR is yet
consumed by the PSP runtime.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

SCHEMA = "nfh-pc-xml-ir"
EPISODE_DIR = re.compile(r"(?:tutorial_[1-9]|level_[A-Za-z0-9_]+)\Z")
EXCLUDED = {"sfxdata.xml"}  # references to original audio are intentionally omitted

class ImportFailure(Exception):
    pass

def parse_xml(path: Path) -> tuple[ET.Element, str, bytes]:
    raw = path.read_bytes()
    if raw.startswith((b"\xff\xfe", b"\xfe\xff")):
        encoding = "utf-16"
        source = raw.decode("utf-16")
    else:
        encoding = "windows-1252"
        source = raw.decode("cp1252")
    source = re.sub(r"^\s*<\?xml[^?]*\?>", "", source, count=1)
    try:
        wrapper = ET.fromstring("<nfh_document>" + source + "</nfh_document>")
    except ET.ParseError as exc:
        raise ImportFailure(f"{path}: {exc}") from exc
    children = list(wrapper)
    root = children[0] if len(children) == 1 else wrapper
    return root, encoding, raw

def pair(value: str | None, where: str) -> list[int | float] | None:
    if value is None:
        return None
    match = re.fullmatch(r"\s*(-?\d+(?:\.\d+)?)/(-?\d+(?:\.\d+)?)\s*", value)
    if not match:
        raise ImportFailure(f"{where}: expected x/y pair, got {value!r}")
    def number(raw: str) -> int | float:
        value = float(raw)
        return int(value) if value.is_integer() else value
    return [number(match.group(1)), number(match.group(2))]

def level_layout(root: ET.Element, episode: str) -> dict:
    attrs = root.attrib
    rooms = []
    for room in root.findall("room"):
        ra = room.attrib
        entry = {
            "id": ra.get("name"),
            "offset_pc": pair(ra.get("offset"), f"{episode}/{ra.get('name')}/offset"),
            "walk_path_pc": [pair(ra.get("path1"), f"{episode}/{ra.get('name')}/path1"), pair(ra.get("path2"), f"{episode}/{ra.get('name')}/path2")],
            "source_attributes": dict(sorted(ra.items())),
        }
        groups = {"floors": [], "doors": [], "objects": [], "actors": [], "neighbors": [], "other": []}
        for child in list(room):
            ca = dict(sorted(child.attrib.items()))
            for key in ("offset", "size", "position", "hotspot"):
                if key in ca:
                    ca[key + "_pc"] = pair(ca[key], f"{episode}/{ra.get('name')}/{child.tag}.{key}")
            target = {"floor": "floors", "door": "doors", "object": "objects", "actor": "actors", "neighbor": "neighbors"}.get(child.tag, "other")
            groups[target].append({"source_tag": child.tag, "attributes": ca})
        entry.update(groups)
        rooms.append(entry)
    world_size = pair(attrs.get("size"), f"{episode}/level.size")
    if not rooms:
        raise ImportFailure(f"{episode}: level.xml has no rooms")
    return {
        "coordinate_basis": "original PC world coordinates; no PSP projection applied",
        "world_size_pc": world_size,
        "angry_time": int(attrs["angrytime"]) if attrs.get("angrytime", "").isdigit() else attrs.get("angrytime"),
        "global_objects": [{"name": c.get("name"), "layer": c.get("layer")} for c in root.findall("object")],
        "rooms": rooms,
    }

def to_ir(element: ET.Element) -> dict:
    item = {"tag": element.tag}
    if element.attrib:
        item["attributes"] = dict(sorted(element.attrib.items()))
    value = (element.text or "").strip()
    if value:
        item["text"] = value
    children = [to_ir(child) for child in list(element)]
    if children:
        item["children"] = children
    return item

def convert(source: Path) -> dict:
    campaign = source / "leveldata.xml"
    if not campaign.is_file():
        raise ImportFailure(f"missing campaign index: {campaign}")
    campaign_root, campaign_encoding, campaign_raw = parse_xml(campaign)
    episodes = []
    for directory in sorted(p for p in source.iterdir() if p.is_dir() and EPISODE_DIR.fullmatch(p.name)):
        files = {}
        for xml_path in sorted(directory.glob("*.xml")):
            if xml_path.name.lower() in EXCLUDED:
                continue
            root, encoding, raw = parse_xml(xml_path)
            record = {
                "encoding": encoding,
                "source_bytes": len(raw),
                "sha256": hashlib.sha256(raw).hexdigest(),
                "document": to_ir(root),
            }
            if xml_path.name == "level.xml":
                record["scene_layout"] = level_layout(root, directory.name)
            files[xml_path.name] = record
        if "level.xml" not in files:
            raise ImportFailure(f"{directory.name}: missing level.xml")
        episodes.append({"id": directory.name, "files": files})
    if not episodes:
        raise ImportFailure(f"no tutorial_*/level_* directories in {source}")
    briefings = {}
    briefing_dir = source / "dialogs" / "briefing"
    if briefing_dir.is_dir():
        for path in sorted(briefing_dir.glob("*.xml")):
            root, encoding, raw = parse_xml(path)
            briefings[path.name] = {"encoding": encoding, "source_bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest(), "document": to_ir(root)}
    return {
        "schema": SCHEMA,
        "schema_version": 1,
        "input": {"kind": "gamedata.bnd XML files", "campaign_file": "leveldata.xml", "sound_data": "omitted"},
        "campaign": {"encoding": campaign_encoding, "source_bytes": len(campaign_raw), "sha256": hashlib.sha256(campaign_raw).hexdigest(), "document": to_ir(campaign_root)},
        "episode_count": len(episodes),
        "episodes": episodes,
        "briefings": briefings,
        "limitations": [
            "This intermediate representation preserves parsed XML tags, attributes, text, and order.",
            "It is not yet adapted to the PSP runtime's scene/object API or coordinate system.",
            "External graphics and all sound/audio payloads are not included.",
        ],
    }

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="extracted gamedata XML directory")
    parser.add_argument("output", type=Path, help="destination JSON file")
    args = parser.parse_args()
    try:
        data = convert(args.source)
        payload = json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True) + "\n"
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(payload, encoding="utf-8")
    except (OSError, UnicodeError, ImportFailure) as exc:
        print(f"import failed: {exc}", file=sys.stderr)
        return 1
    print(f"converted {data['episode_count']} episode XML groups; {len(data['briefings'])} briefings; audio omitted")
    print(f"output: {args.output} ({args.output.stat().st_size} bytes)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

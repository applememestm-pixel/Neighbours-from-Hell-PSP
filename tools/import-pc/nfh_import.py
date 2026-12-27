#!/usr/bin/env python3
"""Validate and stage NFH JSON level payloads for the native PSP runtime.

This intake adapter handles only the open PSP recreation's JSON schema. It is
not an extractor for the commercial PC game's proprietary script containers.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import sys
from pathlib import Path

REQUIRED = {
    "rooms": list,
    "hDoors": list,
    "vDoors": list,
    "woody_start_x": (int, float),
    "woody_start_y": (int, float),
    "min_quota": (int, float),
    "total_tricks": int,
    "camera_limit_x": (int, float),
    "camera_limit_y": (int, float),
}
ROOM_KEYS = {"room", "x1", "x2", "floor"}
HDOOR_KEYS = {"room", "side", "collision_x", "exit_x", "dest_door_room", "dest_door_id"}
VDOOR_KEYS = {"room", "collision_x", "collision_y", "dest_door_room", "dest_door_id"}

class ImportErrorDetail(Exception):
    pass

def validate(path: Path) -> tuple[dict, list[str]]:
    try:
        raw = path.read_bytes()
        obj = json.loads(raw)
    except (OSError, json.JSONDecodeError) as exc:
        raise ImportErrorDetail(f"{path.name}: cannot read valid UTF-8 JSON: {exc}") from exc
    if not isinstance(obj, dict):
        raise ImportErrorDetail(f"{path.name}: root must be an object")
    errors = []
    for key, kind in REQUIRED.items():
        if key not in obj:
            errors.append(f"missing {key}")
        elif not isinstance(obj[key], kind) or isinstance(obj[key], bool):
            errors.append(f"{key} must be {kind}")
    for key in ("houseBg1", "houseBg2"):
        if key not in obj or not isinstance(obj[key], str) or not obj[key]:
            errors.append(f"{key} must be a non-empty asset path")
        elif Path(obj[key]).is_absolute() or ".." in Path(obj[key]).parts:
            errors.append(f"{key} must be a relative path inside the game package")
    rooms = obj.get("rooms", [])
    room_ids = set()
    if isinstance(rooms, list):
        for i, room in enumerate(rooms):
            if not isinstance(room, dict) or not ROOM_KEYS <= room.keys():
                errors.append(f"rooms[{i}] lacks {sorted(ROOM_KEYS)}")
                continue
            rid = room["room"]
            if not isinstance(rid, str) or not rid:
                errors.append(f"rooms[{i}].room must be a non-empty string")
            elif rid in room_ids:
                errors.append(f"duplicate room id {rid}")
            else:
                room_ids.add(rid)
            for k in ("x1", "x2", "floor"):
                if not isinstance(room[k], (int, float)) or isinstance(room[k], bool):
                    errors.append(f"rooms[{i}].{k} must be numeric")
            if all(isinstance(room.get(k), (int, float)) for k in ("x1", "x2")) and room["x1"] > room["x2"]:
                errors.append(f"rooms[{i}].x1 exceeds x2")
    for key, must in (("hDoors", HDOOR_KEYS), ("vDoors", VDOOR_KEYS)):
        doors = obj.get(key, [])
        if not isinstance(doors, list):
            continue
        for i, door in enumerate(doors):
            if not isinstance(door, dict) or not must <= door.keys():
                errors.append(f"{key}[{i}] lacks {sorted(must)}")
                continue
            if room_ids and door["room"] not in room_ids:
                errors.append(f"{key}[{i}] refers to unknown room {door['room']}")
    if errors:
        raise ImportErrorDetail(f"{path.name}: " + "; ".join(errors))
    return obj, ["sound/audio not imported", "asset files not copied; references retained"]

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("source", type=Path, help="directory containing compatible level JSON files")
    ap.add_argument("output", type=Path, help="new output directory for staged JSON and manifest")
    args = ap.parse_args()
    if args.output.exists() and any(args.output.iterdir()):
        print(f"refusing non-empty output directory: {args.output}", file=sys.stderr)
        return 2
    files = sorted(args.source.glob("*.json"))
    if not files:
        print(f"no .json level files in {args.source}", file=sys.stderr)
        return 2
    staged = []
    try:
        for p in files:
            data, notes = validate(p)
            payload = json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True).encode("utf-8") + b"\n"
            staged.append((p.name, payload, notes))
    except ImportErrorDetail as exc:
        print(str(exc), file=sys.stderr)
        return 1
    args.output.mkdir(parents=True, exist_ok=True)
    records = []
    for name, payload, notes in staged:
        (args.output / name).write_bytes(payload)
        records.append({"file": name, "sha256": hashlib.sha256(payload).hexdigest(), "bytes": len(payload), "notes": notes})
    manifest = {"format": "nfh-native-level-intake", "version": 1, "source_schema": "Neighbours-from-Hell-PSP legacy-recreation JSON", "levels": records}
    (args.output / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"staged {len(records)} level JSON files in {args.output}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

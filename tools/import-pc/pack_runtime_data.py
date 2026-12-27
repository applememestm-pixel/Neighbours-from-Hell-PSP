#!/usr/bin/env python3
"""Split season IR and graphics into per-level/object pages for PSP streaming."""
from __future__ import annotations
import argparse
import hashlib
import json
import sys
from pathlib import Path

SOUND_KEYS = {"sfx", "sound", "audio", "snd"}
def strip_sound_refs(value):
    if isinstance(value, dict):
        return {k: strip_sound_refs(v) for k, v in value.items() if k.casefold() not in SOUND_KEYS}
    if isinstance(value, list):
        return [strip_sound_refs(v) for v in value]
    return value

def write_json(path: Path, obj) -> dict:
    raw = (json.dumps(obj, ensure_ascii=False, indent=2, sort_keys=True) + "\n").encode("utf-8")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(raw)
    return {"file": path.as_posix(), "bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}

def next_pow2(n: int) -> int:
    return 1 << (max(1, n) - 1).bit_length()

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("season_ir", type=Path)
    ap.add_argument("graphics_ir", type=Path)
    ap.add_argument("output", type=Path, help="new package directory")
    args = ap.parse_args()
    if args.output.exists() and any(args.output.iterdir()):
        print(f"refusing non-empty output: {args.output}", file=sys.stderr)
        return 2
    try:
        season = json.loads(args.season_ir.read_text(encoding="utf-8"))
        graphics = json.loads(args.graphics_ir.read_text(encoding="utf-8"))
        gmap = {e["id"]: e for e in graphics["episodes"]}
        levels = []
        for episode in season["episodes"]:
            eid = episode["id"]
            if eid not in gmap:
                raise ValueError(f"graphics IR missing {eid}")
            clean_episode = strip_sound_refs(episode)
            scene_rel = Path("episodes") / eid / "scene.json"
            scene_record = write_json(args.output / scene_rel, clean_episode)
            page_records = []
            g_episode = gmap[eid]
            for n, obj in enumerate(g_episode["objects"]):
                page = {"episode": eid, "object_id": n, "object": obj["name"], "frames": obj["frames"]}
                rel = Path("episodes") / eid / "graphics" / f"object_{n:03d}.json"
                rec = write_json(args.output / rel, page)
                pages = obj["frames"]
                rec.update({"object": obj["name"], "frames": len(pages), "estimated_decoded_bytes": sum(sum(next_pow2(t["width"]) * next_pow2(t["height"]) * 4 for t in x.get("tiles", [])) if x.get("tiles") else next_pow2(x["width"]) * next_pow2(x["height"]) * 4 for x in pages)})
                page_records.append(rec)
            animations = write_json(args.output / "episodes" / eid / "animations.json", strip_sound_refs(g_episode["animations"]))
            levels.append({"id": eid, "scene": scene_record, "animations": animations, "object_pages": page_records})
        campaign = strip_sound_refs(season["campaign"])
        briefings = strip_sound_refs(season["briefings"])
        campaign_record = write_json(args.output / "campaign.json", campaign)
        briefing_record = write_json(args.output / "briefings.json", briefings)
        manifest = {
            "format": "nfh-psp-stream-package",
            "version": 1,
            "episode_count": len(levels),
            "campaign": campaign_record,
            "briefings": briefing_record,
            "episodes": levels,
            "sound_payloads": "not included",
            "loading_policy": {
                "scene_json": "load only the selected episode scene",
                "object_pages": "metadata pages; do not decode every listed PNG at once",
                "texture_residency": "load the current background and needed frame tiles on demand, then free each texture when the room/animation changes",
                "texture_tile_limit": 512,
                "reason": "eagerly decoded whole-episode textures exceed PSP Slim memory for several levels",
            },
        }
        manifest_record = write_json(args.output / "manifest.json", manifest)
    except (OSError, json.JSONDecodeError, KeyError, ValueError) as exc:
        print(f"package failed: {exc}", file=sys.stderr)
        return 1
    max_object = max((p["estimated_decoded_bytes"] for e in levels for p in e["object_pages"]), default=0)
    max_episode_sum = max((sum(p["estimated_decoded_bytes"] for p in e["object_pages"]) for e in levels), default=0)
    print(f"packaged {len(levels)} episodes into per-level scenes and {sum(len(e['object_pages']) for e in levels)} object pages")
    print(f"largest object page decoded estimate: {max_object} bytes; all-object episode estimate: {max_episode_sum} bytes")
    print(f"manifest: {args.output / 'manifest.json'} ({manifest_record['bytes']} bytes)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

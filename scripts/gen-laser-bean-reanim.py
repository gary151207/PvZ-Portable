#!/usr/bin/env python3
"""Generate the fixed fifth-tier Laser Bean art from the supplied PvZ2 export."""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "res/main/reanim"
DEFAULT_SOURCE = Path("/Users/fiture/Privates/pvz-2-crack/work/laserbean")
SOURCE = Path("animations-json/1200/PLANT2")
SPECS = (
    (SOURCE / "PLANT/LASERBEAN/LASERBEAN.json",
     "fc40c20e49871dbe85a306b239e363d19d2e37c6fe46ec467b60ff7d1580e6c7",
     "LaserBean.reanim", "LASER_BEAN", 1110,
     (("anim_idle", 90, 120), ("anim_shooting", 190, 210), ("anim_water", 420, 480)),
     .48, 120., 115.),
    (SOURCE / "EFFECTS/LASERBEAN_LASER/LASERBEAN_LASER.json",
     "eb7c1556b2485eb6ffe887290d3c615d3e820ce22e4072b2d7f8efea266dae71",
     "LaserBeanBeam.reanim", "LASER_BEAN_BEAM", 20,
     (("anim_beam", 0, 20),), .48, 35., 30.),
    (SOURCE / "EFFECTS/LASERBEAN_LASER_HIT/LASERBEAN_LASER_HIT.json",
     "2644b3f5554e5272af977c2d044c7f0c9fe151a39fd591f52fec38fa4e352754",
     "LaserBeanHit.reanim", "LASER_BEAN_HIT", 20,
     (("anim_hit", 0, 20),), .48, 195., 195.),
)
RESOURCES_SHA256 = "14badc7aa2d180aa4fb90f0a9347c4579e5a7c1a4499163fc53ec812321c9861"
SPRITES_SHA256 = "9eb0d1d0e2e4f1aac9ca26dd3cda41757cc7d182401d02dd331e4a01b32f28ec"

spec = importlib.util.spec_from_file_location(
    "pvz2_pam_converter", Path(__file__).with_name("gen-spore-shroom-reanim.py"))
assert spec and spec.loader
pam = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = pam
spec.loader.exec_module(pam)


def generate(source: Path, item: tuple, resources: dict[str, Path]):
    path, digest, filename, prefix, count, spans, scale, origin_x, origin_y = item
    raw = (source / path).read_bytes()
    if hashlib.sha256(raw).hexdigest() != digest:
        raise ValueError(f"Laser Bean PAM source changed: {path}")
    data = json.loads(raw)
    frames = data["main_sprite"]["frame"]
    if (data["version"], data["frame_rate"], len(frames)) != (6, 30, count):
        raise ValueError(f"unexpected Laser Bean PAM metadata: {path}")
    if filename == "LaserBean.reanim":
        labels = tuple((i, frame["label"]) for i, frame in enumerate(frames) if frame.get("label"))
        actions = tuple(i for i, frame in enumerate(frames)
                        if any(command[0] == "use_action" for command in frame.get("command", [])))
        if labels[:8] != ((0, "idle"), (30, "idle2"), (60, "idle_3"),
                          (90, "idle_5"), (120, "idle_4"), (150, "attack"),
                          (170, "attack_2"), (190, "attack_3")) or actions != (155, 175, 195):
            raise ValueError("unexpected fifth-tier idle or attack action points")
    elif frames[0].get("label") != "animation" or count != 20:
        raise ValueError(f"unexpected ordinary beam/hit timeline: {path}")

    # Reanim stores opacity but not the source's per-frame RGB flash.
    for timeline in [frames, *(sprite["frame"] for sprite in data["sprite"])]:
        for frame in timeline:
            for change in frame.get("change", []):
                color = change.get("color")
                if color is not None:
                    change["color"] = [1., 1., 1., color[3]]
    pam.EXCLUDED_SPRITE_NAMES = {sprite["name"] for sprite in data["sprite"]
                                 if "custom" in sprite["name"].lower()}
    children = [pam.simulate_timeline(sprite["frame"]) for sprite in data["sprite"]]
    main = pam.simulate_timeline(frames)
    conversion = pam.Conversion(path, filename, prefix, scale, origin_x, origin_y, {})
    selected = []
    for _, start, end in spans:
        for index in range(start, end):
            child_states = [timeline[index % len(timeline)] for timeline in children]
            leaves = pam.expand_frame(data, child_states, main[index], conversion)
            if filename == "LaserBean.reanim":
                # The body PAM contains a 1061 px beam. The projectile owns that
                # visual so its lifetime also survives a save/load roundtrip.
                leaves = {key: value for key, value in leaves.items()
                          if value["image_index"] != 38}
            selected.append(leaves)
    tracks = ["<fps>30</fps>"]
    offset = 0
    for marker, start, end in spans:
        tracks.append(pam.marker_track(marker, offset, offset + end - start - 1, len(selected)))
        offset += end - start
    for layer in sorted({layer for frame in selected for layer in frame}):
        tracks.append(pam.visual_track("layer_" + "_".join(map(str, layer)),
                                       [frame.get(layer) for frame in selected], prefix))
    assets = []
    for index in sorted({state["image_index"] for frame in selected for state in frame.values()}):
        image_id = data["image"][index]["name"].split("|", 1)[1]
        assets.append((resources[image_id], f"{prefix}_{index:03d}.png"))
    return ("\n".join(tracks) + "\n").encode(), assets


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    resource_raw = (args.source / "sprites/resources.json").read_bytes()
    if hashlib.sha256(resource_raw).hexdigest() != RESOURCES_SHA256:
        raise ValueError("Laser Bean resource map changed")
    resource_data = json.loads(resource_raw)
    resources = {item["id"]: args.source / "sprites" / Path(*item["path"]).with_suffix(".png")
                 for item in resource_data["resources"] if item["type"] == "Image"}
    generated = [(*generate(args.source, item, resources), item[2]) for item in SPECS]
    source_assets = {name: path for _, assets, _ in generated for path, name in assets}
    sprite_hash = hashlib.sha256()
    for name, path in sorted(source_assets.items()):
        sprite_hash.update(name.encode())
        sprite_hash.update(b"\0")
        sprite_hash.update(path.read_bytes())
    if sprite_hash.hexdigest() != SPRITES_SHA256:
        raise ValueError("Laser Bean source sprites changed")
    if not args.check:
        OUTPUT.mkdir(parents=True, exist_ok=True)
    expected = set()
    ok = True
    for xml, assets, filename in generated:
        expected.add(filename)
        ok = pam.compare_or_write(OUTPUT / filename, xml, args.check) and ok
        for source_file, name in assets:
            expected.add(name)
            ok = pam.install_asset(source_file, OUTPUT / name, args.check) and ok
    if args.check:
        actual = {p.name for p in OUTPUT.glob("LASER_BEAN_*.png")}
        actual |= {p.name for p in OUTPUT.glob("LaserBean*.reanim")}
        if actual != expected:
            print(f"unexpected Laser Bean files: {sorted(actual ^ expected)}", file=sys.stderr)
            ok = False
    print(f"Laser Bean resources {'match source' if args.check else 'generated'}: {len(expected)} files")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

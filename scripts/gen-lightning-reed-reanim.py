#!/usr/bin/env python3
"""Generate the fixed fifth-tier Lightning Reed art from the supplied PvZ2 export."""

from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "res/main/reanim"
DEFAULT_SOURCE = Path("/Users/fiture/Privates/pvz-2-crack/work/lightningreed")
SOURCE = Path("animations-json/1200/PLANT1")
SPECS = (
    (SOURCE / "PLANT/LIGHTNINGREED/LIGHTNINGREED.json", "9b8386531ecafd4fceb03d6c191e90a2b76e7e1e3038ceb2dae685f7903b171b", "LightningReed.reanim", "LIGHTNING_REED", 424,
     (("anim_idle", 180, 241), ("anim_shooting", 241, 271), ("anim_chain", 332, 363), ("anim_water", 363, 424)), .6, 0., 0.),
    (SOURCE / "EFFECTS/LIGHTNINGREED_BOLT_DEFAULT/LIGHTNINGREED_BOLT_DEFAULT.json", "653e9b5e9683cede0743fec581f73e085270e45022bed369bf6dee16f41faeff", "LightningReedBolt.reanim", "LIGHTNING_REED_BOLT", 44,
     (("anim_bolt", 0, 14),), 1., 0., 0.),
    (SOURCE / "EFFECTS/LIGHTNINGREED_BOLT_DEFAULT_LEVEL5/LIGHTNINGREED_BOLT_DEFAULT_LEVEL5.json", "7f764488983d6f005411bb63153e5d8a5b480630058a60c63096d02806ccd481", "LightningReedChain.reanim", "LIGHTNING_REED_CHAIN", 44,
     (("anim_bolt", 0, 14),), 1., 0., 0.),
    (SOURCE / "EFFECTS/LIGHTNINGREED_HIT/LIGHTNINGREED_HIT.json", "e32771265bdda1bc4445ba1d3a65e6551ed550f9d18a3840e3cf3b285121e9e9", "LightningReedHit.reanim", "LIGHTNING_REED_HIT", 71,
     (("anim_hit", 0, 23),), .5, 0., 0.),
    (SOURCE / "EFFECTS/LIGHTNINGREED_HIT_LEVEL5/LIGHTNINGREED_HIT_LEVEL5.json", "4165272562bf38e5c81fd355eb688e6127925252e7adf3de418ca55061fe8676", "LightningReedChainHit.reanim", "LIGHTNING_REED_CHAIN_HIT", 151,
     (("anim_hit", 0, 23),), .5, 0., 0.),
)
RESOURCES_SHA256 = "5fd61001010aafd31301b150468c0ba2689e6d3792759405d895adc4fd2aca90"
SPRITES_SHA256 = "0bd09470f097b89e1343f5096be76ec3d55214c5ce6984141a1a76029fe76d41"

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
        raise ValueError(f"Lightning Reed PAM source changed: {path}")
    data = json.loads(raw)
    frames = data["main_sprite"]["frame"]
    if (data["version"], data["frame_rate"], len(frames)) != (6, 30, count):
        raise ValueError(f"unexpected Lightning Reed PAM metadata: {path}")
    if filename == "LightningReed.reanim":
        labels = tuple((i, f["label"]) for i, f in enumerate(frames) if f.get("label"))
        actions = tuple(i for i, f in enumerate(frames)
                        if any(c[0] == "use_action" for c in f.get("command", [])))
        if labels != ((0, "idle"), (60, "idle2"), (120, "idle3"), (180, "idle4"),
                      (241, "attack"), (271, "plantfood"), (301, "attack2"), (332, "attack3"), (363, "water")) or actions != (245, 275, 304, 335):
            raise ValueError("unexpected Lightning Reed labels/action points")
    elif frames[0].get("label") not in {"animation", "idle"}:
        raise ValueError(f"unexpected effect timeline: {path}")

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
            selected.append(leaves)
    # Normalize the exported coordinate space once, including all nested affine transforms.
    # The bolt is a 150 px horizontal segment centered on y=0; hit art is centered.
    import math
    import struct
    bounds = []
    reference = selected[:61] if filename == "LightningReed.reanim" else selected
    for frame in reference:
        for state in frame.values():
            if state["alpha"] <= 0:
                continue
            image_id = data["image"][state["image_index"]]["name"].split("|", 1)[1]
            width, height = struct.unpack(">II", resources[image_id].read_bytes()[16:24])
            ax = math.radians(state["kx"]); ay = math.radians(state["ky"])
            for x, y in ((0,0),(width,0),(0,height),(width,height)):
                bounds.append((state["x"] + math.cos(ax)*state["sx"]*x - math.sin(ay)*state["sy"]*y,
                               state["y"] + math.sin(ax)*state["sx"]*x + math.cos(ay)*state["sy"]*y))
    left=min(x for x,y in bounds); right=max(x for x,y in bounds)
    top=min(y for x,y in bounds); bottom=max(y for x,y in bounds)
    if "Bolt" in filename or "Chain.reanim" in filename:
        factor_x=150./(right-left); factor_y=.5
        offset_x=-left*factor_x; offset_y=-(top+bottom)*factor_y/2
    else:
        factor_x=factor_y=1.
        offset_x=-(left+right)/2; offset_y=-(top+bottom)/2
        if filename == "LightningReed.reanim":
            offset_x+=40.; offset_y=80.-bottom
    for frame in selected:
        for state in frame.values():
            state["x"]=state["x"]*factor_x+offset_x
            state["y"]=state["y"]*factor_y+offset_y
            # Bolt source layers are unrotated; anisotropic normalization is deliberate.
            if factor_x != factor_y:
                ax=math.radians(state["kx"]); ay=math.radians(state["ky"])
                a=math.cos(ax)*state["sx"]*factor_x; b=math.sin(ax)*state["sx"]*factor_y
                c=-math.sin(ay)*state["sy"]*factor_x; e=math.cos(ay)*state["sy"]*factor_y
                state["sx"]=math.hypot(a,b); state["sy"]=math.hypot(c,e)
                state["kx"]=math.degrees(math.atan2(b,a)); state["ky"]=math.degrees(math.atan2(-c,e))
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
        raise ValueError("Lightning Reed resource map changed")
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
        raise ValueError("Lightning Reed source sprites changed")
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
        actual = {p.name for p in OUTPUT.glob("LIGHTNING_REED_*.png")}
        actual |= {p.name for p in OUTPUT.glob("LightningReed*.reanim")}
        if actual != expected:
            print(f"unexpected Lightning Reed files: {sorted(actual ^ expected)}", file=sys.stderr)
            ok = False
    print(f"Lightning Reed resources {'match source' if args.check else 'generated'}: {len(expected)} files")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Audit UltiCa sprite registrations, cumulative atlas offsets and monster fallbacks.

Run from any directory with Pillow installed. The base-game fallback report is
static: engine-generated variants, dynamic appearance and actual rendering still
need in-game verification.
"""
import json
import re
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
MODS = ROOT / "data/mods"
BASE = ROOT / "gfx/UltimateCataclysm/tile_config.json"


def load(path):
    with path.open(encoding="utf-8-sig") as handle:
        result = json.load(handle)
    return result if isinstance(result, list) else [result]


def strings(value):
    return [value] if isinstance(value, str) else value if isinstance(value, list) else []


def indices(value):
    if isinstance(value, int):
        yield value
    elif isinstance(value, list):
        for child in value:
            yield from indices(child)
    elif isinstance(value, dict):
        yield from indices(value.get("sprite", []))


def entries(paths):
    for path in sorted(paths):
        for obj in load(path):
            if isinstance(obj, dict):
                yield path, obj


def main():
    mods = {p.parent for p, obj in entries(MODS.glob("*/modinfo.json"))
            if str(obj.get("id", obj.get("ident", ""))).startswith("everyday_")
            or obj.get("id") == "hidden_caches"}
    base = load(BASE)[0]
    base_ids = {i for atlas in base["tiles-new"] for t in atlas.get("tiles", [])
                for i in strings(t.get("id"))}
    custom = {}
    custom_monsters = {}
    fixes = set()
    atlas_count = sprite_count = 0
    errors = []
    for mod in sorted(mods):
        for path, obj in entries(mod.rglob("*.json")):
            if obj.get("type") == "MONSTER":
                for identifier in strings(obj.get("id")):
                    custom_monsters[identifier] = mod.name
            if obj.get("type") != "mod_tileset" or not (
                    {"UltimateCataclysm", "UltiCa"} & set(obj.get("compatibility", []))):
                continue
            # Engine load_internal accumulates indexes across sheets in one config.
            offset = 0
            for atlas in obj.get("tiles-new", []):
                atlas_count += 1
                w, h = atlas.get("sprite_width", 32), atlas.get("sprite_height", 32)
                filename = path.parent / atlas["file"]
                with Image.open(filename) as image:
                    im = image.convert("RGBA")
                if im.width % w or im.height % h:
                    errors.append(f"Misaligned atlas {filename}")
                cols = im.width // w
                cap = cols * (im.height // h)
                opaque = set()
                for i in range(cap):
                    x, y = i % cols * w, i // cols * h
                    if im.crop((x, y, x + w, y + h)).getchannel("A").getbbox():
                        opaque.add(i)
                used = set()
                for tile in atlas.get("tiles", []):
                    refs = {i for entry in [tile] + tile.get("additional_tiles", [])
                            for field in ("fg", "bg") for i in indices(entry.get(field, []))}
                    bad = {i for i in refs if i - offset not in opaque}
                    if bad or not refs:
                        errors.append(f"Invalid/empty {filename.name}: {tile['id']} {sorted(bad)}")
                        continue
                    used.update(refs)
                    for identifier in strings(tile["id"]):
                        custom[identifier] = filename
                        if path.name == "visual_polish_tileset.json":
                            fixes.add(identifier)
                sprite_count += len(used)
                offset += cap
    missing = set(custom_monsters) - custom.keys()
    if missing:
        errors.append(f"Missing custom monster art: {sorted(missing)}")
    from generate_visual_polish import GROUPS
    expected_fixes = {i for group in GROUPS.values() for i, _, _ in group}
    if fixes != expected_fixes:
        errors.append(f"Wrong polish registrations: {sorted(fixes ^ expected_fixes)}")
    print(f"{len(custom_monsters)} custom monsters, {len(custom)} custom tile IDs, "
          f"{atlas_count} atlases, {sprite_count} referenced nonempty cells, "
          f"{len(fixes)} polish IDs.")
    if errors:
        raise SystemExit("\n".join(errors))

    monster_defs = {}
    for _, obj in entries((ROOT / "data/json").rglob("*.json")):
        if obj.get("type") == "MONSTER":
            for identifier in strings(obj.get("id")) + strings(obj.get("abstract")):
                monster_defs[identifier] = obj
    concrete = {i for i, obj in monster_defs.items() if "id" in obj}

    def resolve(identifier, seen=frozenset()):
        if identifier in base_ids:
            return True
        if identifier in seen:
            return False
        obj = monster_defs.get(identifier, {})
        return any(resolve(target, seen | {identifier})
                   for target in strings(obj.get("looks_like") or obj.get("copy-from")))

    direct = concrete & base_ids
    fallback = {i for i in concrete - direct if resolve(i)}
    unresolved = sorted(concrete - direct - fallback)
    # A triage label, not a claim that these creatures are never encountered.
    immature = [i for i in unresolved if re.search(
        r"_(?:chick|larva|fry|tadpole|cocoon|kit|nymph|cub|pup|piglet|hatchling|"
        r"joey|calf|fawn|baby|spiderling)(?:_|$)", i)]
    pseudo = [i for i in unresolved if i.startswith("pseudo_")]
    ordinary = sorted(set(unresolved) - set(immature) - set(pseudo))
    print(f"Vanilla monsters: {len(concrete)} concrete IDs, {len(direct)} direct, "
          f"{len(fallback)} discoverable fallback, {len(unresolved)} unresolved.")
    print(f"Triage: {len(immature)} likely juvenile/immature variants, "
          f"{len(pseudo)} pseudo/debug IDs, {len(ordinary)} other candidates.")
    print("\nOther candidates:\n" + "\n".join(ordinary))
    print("\nLikely juvenile/immature candidates:\n" + "\n".join(immature))
    print("\nPseudo/debug candidates:\n" + "\n".join(pseudo))


if __name__ == "__main__":
    main()

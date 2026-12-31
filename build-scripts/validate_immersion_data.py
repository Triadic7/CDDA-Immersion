#!/usr/bin/env python3
"""Check the Immersion add-ons before booting the CDDA test executable.

This is a deliberately conservative structural check, not CDDA schema validation.
Run the engine smoke suite as well to detect broken IDs and inherited properties.
"""
import argparse
import collections
import json
import pathlib
import re
import sys

EXPECTED = {
    "everyday_aquatic_expansion", "everyday_better_interiors",
    "everyday_better_salvaging", "everyday_forgotten_places",
    "everyday_home_comforts", "everyday_last_evacuation", "everyday_long_siege",
    "everyday_lost_prototypes", "everyday_megastructures", "everyday_mobile_living",
    "everyday_modern_homes", "everyday_renewable_industry",
    "everyday_sensible_crafting", "everyday_specialist_survivors",
    "everyday_survivor_camp_plus", "everyday_survivors_workshop",
    "everyday_underground_expansion", "everyday_urban_diversity",
    "everyday_vehicle_engineering_expanded", "everyday_vehicle_variety",
    "everyday_vertical_cataclysm", "everyday_zombie_diversity_expanded",
    "hidden_caches",
}
ADDITIVE_TYPES = {"vehicle_group", "vehicle_placement", "monstergroup"}
FRAME_PREFIXES = ("frame", "folding_frame", "hdframe", "xlframe", "light_frame")
DECIMAL_UNIT = re.compile(r"\d+\.\d+\s*(?:kg|g|mg|L|ml)\b")


def unique_keys(pairs):
    """Reject duplicate keys rather than silently taking the last value."""
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key {key!r}")
        result[key] = value
    return result


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"), object_pairs_hook=unique_keys)


def entries(value):
    return value if isinstance(value, list) else [value]


def neighbors(pos):
    x, y = pos
    return [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=pathlib.Path, default=pathlib.Path("data/mods"))
    parser.add_argument("--core", type=pathlib.Path, default=pathlib.Path("data/json"))
    parser.add_argument("--mods-only", action="store_true", help="emit comma-separated mod IDs")
    args = parser.parse_args()
    errors = []
    discovered = {}
    for path in sorted(args.root.glob("*/modinfo.json")):
        try:
            for obj in entries(read_json(path)):
                if not isinstance(obj, dict) or obj.get("type") != "MOD_INFO":
                    continue
                mod_id = obj.get("id", "")
                if mod_id.startswith("everyday_") or mod_id in EXPECTED:
                    if mod_id in discovered:
                        errors.append(f"Duplicate mod ID: {mod_id}")
                    discovered[mod_id] = path.parent
        except (ValueError, OSError) as exc:
            # Report unreadable modinfo, including an expected folder with broken JSON.
            errors.append(f"{path}: {exc}")
    missing = EXPECTED - discovered.keys()
    if missing:
        errors.append(f"Missing expected mods: {', '.join(sorted(missing))}")
    if args.mods_only:
        if errors:
            print("\n".join(errors), file=sys.stderr)
            return 1
        print(",".join(sorted(discovered)))
        return 0

    counts = collections.Counter()
    definitions = collections.defaultdict(list)
    recipe_ids = set()
    recipe_references = []

    def collect_recipe(obj):
        if obj.get("type") == "recipe" and isinstance(obj.get("result"), str):
            recipe_id = obj["result"]
            if obj.get("variant"):
                recipe_id += "_" + obj["variant"]
            if obj.get("id_suffix"):
                recipe_id += "_" + obj["id_suffix"]
            recipe_ids.add(recipe_id)

    # Game data remains authoritative in the executable; this index catches the
    # common result-vs-recipe-ID mistake (especially variant and suffix recipes).
    if args.core.is_dir():
        for path in args.core.rglob("*.json"):
            try:
                for obj in entries(read_json(path)):
                    if isinstance(obj, dict):
                        collect_recipe(obj)
            except (ValueError, OSError):
                pass  # Built-in data is separately validated by the engine.
    for folder in sorted(set(discovered.values())):
        for path in sorted(folder.rglob("*.json")):
            try:
                data = read_json(path)
                counts["JSON files"] += 1
            except (ValueError, OSError) as exc:
                errors.append(f"{path}: {exc}")
                continue
            for obj in entries(data):
                if not isinstance(obj, dict):
                    continue
                kind = obj.get("type")
                collect_recipe(obj)
                if kind == "recipe_group":
                    for recipe in obj.get("recipes", []):
                        if isinstance(recipe, dict) and isinstance(recipe.get("id"), str):
                            recipe_references.append((path, recipe["id"]))
                identifier = obj.get("id", obj.get("om_terrain", "<anonymous>"))
                for name in entries(obj.get("id")):
                    if isinstance(name, str):
                        definitions[(kind, name)].append(path)
                for field in ("weight", "volume"):
                    value = obj.get(field)
                    if isinstance(value, str) and DECIMAL_UNIT.search(value):
                        errors.append(f"{path}: {identifier}: fractional {field} {value!r}")
                if kind == "mapgen":
                    counts["mapgen definitions"] += 1
                    body = obj.get("object", {})
                    size = body.get("mapgensize", obj.get("mapgensize"))
                    if size is not None and (
                        not isinstance(size, list) or len(size) != 2
                        or not all(type(n) is int and n > 0 for n in size)
                        or size[0] != size[1]
                    ):
                        errors.append(f"{path}: {identifier}: invalid mapgensize {size!r}")
                    rows = body.get("rows")
                    if isinstance(rows, list) and rows and all(isinstance(r, str) for r in rows):
                        if len({len(r) for r in rows}) != 1:
                            errors.append(f"{path}: {identifier}: unequal row widths")
                        if isinstance(size, list) and len(size) == 2 and all(type(n) is int for n in size):
                            if len(rows) != size[1] or any(len(r) != size[0] for r in rows):
                                errors.append(f"{path}: {identifier}: rows do not match mapgensize")
                if kind != "vehicle":
                    continue
                counts["vehicle definitions"] += 1
                footprint = set()
                frames = set()
                for part in obj.get("parts", []):
                    if not isinstance(part, dict):
                        continue
                    pos = part.get("x"), part.get("y")
                    if not all(isinstance(n, int) for n in pos):
                        continue
                    footprint.add(pos)
                    for raw in part.get("parts", [part.get("part")]):
                        name = raw if isinstance(raw, str) else raw.get("part", "") if isinstance(raw, dict) else ""
                        if not name.startswith(FRAME_PREFIXES):
                            continue
                        if frames and pos not in frames and not any(n in frames for n in neighbors(pos)):
                            errors.append(f"{path}: {identifier}: frame at {pos} is not adjacent to an earlier frame")
                        frames.add(pos)
                if footprint:
                    seen = {next(iter(footprint))}
                    pending = list(seen)
                    while pending:
                        for neighbor in neighbors(pending.pop()):
                            if neighbor in footprint and neighbor not in seen:
                                seen.add(neighbor)
                                pending.append(neighbor)
                    if seen != footprint:
                        errors.append(f"{path}: {identifier}: disconnected vehicle footprint")

    if args.core.is_dir():
        counts["recipe group references"] = len(recipe_references)
        for path, recipe_id in recipe_references:
            if recipe_id not in recipe_ids:
                errors.append(f"{path}: recipe group refers to unknown concrete recipe {recipe_id!r}")

    additive = 0
    for (kind, name), paths in definitions.items():
        if len(paths) < 2:
            continue
        if kind in ADDITIVE_TYPES:
            additive += 1
        else:
            errors.append(f"Duplicate definition {kind}:{name}: {', '.join(map(str, paths))}")
    print(f"Immersion mods: {len(discovered)}")
    for label, count in sorted(counts.items()):
        print(f"{label}: {count}")
    print(f"Repeated additive group IDs: {additive}")
    for error in errors:
        print(error, file=sys.stderr)
    print(f"Structural errors: {len(errors)}")
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())

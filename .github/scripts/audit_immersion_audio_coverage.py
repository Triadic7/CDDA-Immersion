#!/usr/bin/env python3
"""Audit literal sound events and dynamic Immersion furniture/speech mappings.

A static source check cannot prove playback, contextual fallback, or complete
coverage of dynamically generated event IDs. Run from the repository root.
"""
import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
import sys

PACK = Path("data/sound/CC-Sounds")
# Intentional silence and remaining cases with no appropriate verified recording.
EXCEPTIONS = {
    ("none", "none"): "intentional silent event",
    ("misc", "insect_wings"): "no suitable insect recording in this pass",
    ("speech", "foodperson_mask"): "spoken voice clip still needed",
    ("speech", "welcome"): "spoken voice clip still needed",
}
TOKEN = re.compile(
    r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[()\[\]{},]|[^()\[\]{},/"\']+|.'
)
CALL = re.compile(
    r'(?<![\w:])(?:(?:sfx::)?(play_variant_sound|play_ambient_variant_sound|play_activity_sound)'
    r'|(?:sounds::)(sound))\s*\('
)


def arguments(source, start):
    """Extract top-level call arguments, respecting quoted text and comments."""
    depth = 0
    arg = ""
    result = []
    for match in TOKEN.finditer(source, start):
        token = match.group()
        if token.startswith(("//", "/*")):
            continue
        if token in ("(", "[", "{"):
            depth += 1
        elif token in (")", "]", "}"):
            if depth == 0:
                return result + [arg.strip()]
            depth -= 1
        if depth == 0 and token == ",":
            result.append(arg.strip())
            arg = ""
        else:
            arg += token
    return []


def literal(value):
    """Return a string literal; dynamic expressions are not guessed."""
    if re.fullmatch(r'"(?:\\.|[^"\\])*"', value.strip()):
        try:
            return json.loads(value)
        except ValueError:
            pass
    return None


def mappings():
    result = defaultdict(list)
    for path in sorted(PACK.rglob("*.json")):
        for entry in json.loads(path.read_text(encoding="utf-8-sig")):
            if entry["type"] != "sound_effect":
                continue
            variants = entry.get("variant", "default")
            for variant in [variants] if isinstance(variants, str) else variants:
                result[entry["id"], variant].append(entry)
    return result


def hooks():
    result = defaultdict(set)

    def add(identifier, variant, source):
        if identifier and variant:
            result[identifier, variant].add(source)

    for path in sorted(Path("src").glob("*.cpp")):
        source = path.read_text(errors="replace")
        for match in CALL.finditer(source):
            args = arguments(source, match.end())
            index = 5 if match.group(2) else 0
            if len(args) > index:
                add(literal(args[index]),
                    literal(args[index + 1]) if len(args) > index + 1 else "default",
                    f"{path}:{source.count(chr(10), 0, match.start()) + 1}")

    def walk(value, path):
        if isinstance(value, dict):
            identifier = value.get("sound_id")
            variant = value.get("sound_variant", "default")
            if isinstance(identifier, str) and isinstance(variant, str):
                add(identifier, variant, str(path))
            if path.name == "traps.json" and isinstance(value.get("sound_type"), str):
                add(value["sound_type"], variant, str(path))
            if isinstance(value.get("sound_effect"), str) and isinstance(value.get("id"), str):
                add(value["id"], value["sound_effect"], str(path))
            for child in value.values():
                walk(child, path)
        elif isinstance(value, list):
            for child in value:
                walk(child, path)

    # Vanilla event definitions; custom data with sound_id/sound_variant is
    # checked separately by the structural mod validator.
    for path in sorted(Path("data/json").rglob("*.json")):
        try:
            walk(json.loads(path.read_text(encoding="utf-8-sig")), path)
        except ValueError:
            continue
    return result


def check_dynamic(events):
    """Check core custom models and supplemental speech entries."""
    errors = []
    furniture = []
    core = Path("data/mods/immersion_furniture_core")
    for path in (core / "furniture.json", core / "furniture_segments.json"):
        furniture.extend(
            entry["id"] for entry in json.loads(path.read_text()) if entry["type"] == "furniture"
        )
    for identifier in furniture:
        for event in ("smash_success", "smash_fail"):
            if (event, identifier) not in events:
                errors.append(f"Missing furniture sound: {event}/{identifier}")
    speakers = set()
    for path in Path("data/mods").glob("*/immersion_audio_speech.json"):
        for entry in json.loads(path.read_text()):
            for identifier in entry["speaker"]:
                speakers.add(identifier)
                if ("speech", identifier) not in events or entry["volume"] <= 0:
                    errors.append(f"Missing or silent speech event: {identifier}")
    for identifier in ("danger_low", "danger_medium", "danger_high", "danger_extreme"):
        if (identifier, "default") not in events:
            errors.append(f"Missing danger loop: {identifier}")
    if ("plmove", "default") in events:
        errors.append("Generic footstep default would mask terrain-specific fallback.")
    print(f"Dynamic coverage: {len(furniture)} furniture IDs, {len(speakers)} speech speakers.")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail on new gaps or dynamic regressions")
    args = parser.parse_args()
    events = mappings()
    requested = hooks()
    missing = {key for key in requested if key not in events and (key[0], "default") not in events}
    for key in sorted(missing):
        print(f"{key[0]}/{key[1]}: {EXCEPTIONS.get(key, 'UNEXPECTED GAP')} ({sorted(requested[key])[0]})")
    print(f"Literal coverage: {len(requested) - len(missing)}/{len(requested)}; "
          f"{len(missing)} unbound, including intentional silence.")
    errors = check_dynamic(events)
    errors.extend(f"New unbound hook: {key}" for key in sorted(missing - EXCEPTIONS.keys()))
    if errors:
        print("\n".join(errors), file=sys.stderr)
    return int(args.check and bool(errors))


if __name__ == "__main__":
    sys.exit(main())

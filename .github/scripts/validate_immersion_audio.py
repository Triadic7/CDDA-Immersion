"""Validate the bundled CC-Sounds audio pack and its asset references."""
import json
from pathlib import Path
import sys


def main():
    """Check sound definitions, playlists, Ogg headers, and per-effect attribution."""
    pack = Path(sys.argv[1] if len(sys.argv) > 1 else "data/sound/CC-Sounds")
    errors = []
    refs = set()
    playlist_ids = set()
    playlist_tracks = {}
    latch_variants = {}
    effect_count = 0
    if "NAME: CC-Sounds" not in (pack / "soundpack.txt").read_text():
        errors.append("The pack must have the engine's default CC-Sounds ID.")
    for path in sorted(pack.rglob("*.json")):
        try:
            entries = json.loads(path.read_text(encoding="utf-8-sig"))
            for entry in entries:
                if entry["type"] == "sound_effect":
                    effect_count += 1
                    refs.update(entry["files"])
                    if entry["id"] == "door_security":
                        variant = entry["variant"]
                        if variant in latch_variants:
                            errors.append(f"Duplicate door security variant: {variant}")
                        latch_variants[variant] = entry["files"]
                elif entry["type"] == "playlist":
                    for playlist in entry["playlists"]:
                        identifier = playlist["id"]
                        if identifier in playlist_ids:
                            errors.append(f"Duplicate playlist: {identifier}")
                        playlist_ids.add(identifier)
                        files = [track["file"] for track in playlist["files"]]
                        playlist_tracks[identifier] = files
                        refs.update(files)
        except (ValueError, KeyError, TypeError) as exc:
            errors.append(f"{path}: {exc}")
    if not {"title", "mp3", "sound"} <= playlist_ids:
        errors.append("Missing background, music player, or stereo playlist.")
    expected_music = {f"music/{name}.ogg" for name in (
        "abandoned-industry", "distant-shelter", "empty-roads",
        "after-the-rain", "concrete-horizon", "last-light")}
    for playlist in ("title", "mp3", "sound"):
        files = playlist_tracks.get(playlist, [])
        if not expected_music <= set(files) or len(files) != len(set(files)):
            errors.append(f"Incomplete or duplicate soundtrack entries: {playlist}")
    for variant in ("lock", "unlock"):
        if latch_variants.get(variant) != [f"immersion_sfx/door_{variant}.ogg"]:
            errors.append(f"Missing distinct latch recording: {variant}")
    if effect_count < 1000:
        errors.append(f"Unexpectedly incomplete sound effects: {effect_count}")
    for ref in sorted(refs):
        path = pack / ref
        if not path.resolve().is_relative_to(pack.resolve()) or not path.is_file():
            errors.append(f"Missing or unsafe audio reference: {ref}")
            continue
        with path.open("rb") as audio:
            if audio.read(4) != b"OggS":
                errors.append(f"Invalid Ogg header: {ref}")
        if path.relative_to(pack).parts[0] != "music":
            credits = [line for file in path.parent.glob("credits.*")
                       for line in file.read_text(encoding="utf-8-sig").splitlines()
                       if path.name in line]
            if not any(license_name in line.upper()
                       for line in credits for license_name in ("CC0", "CC 0", "CC BY", "CC-BY")) and not (
                    path.parent == pack / "immersion_sfx"
                    and any(line.startswith(f"- {path.name}: original ")
                            and "for CDDA Immersion" in line for line in credits)
            ):
                errors.append(f"No compatible local credit: {ref}")
    for path in pack.rglob("*.ogg"):
        if path.relative_to(pack).as_posix() not in refs:
            errors.append(f"Unused audio: {path}")
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print(f"Validated {effect_count} mappings, {len(refs)} audio assets "
          f"and {len(playlist_ids)} playlists.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""Extract only the preview's item sprites from the repository's UltiCa atlas."""
import json
import shutil
import struct
import sys
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
TILES = ROOT / "gfx/UltimateCataclysm"
IDS = {"backpack", "bandages", "pockknife", "jeans", "boots", "bat", "corpse",
       "water_clean", "9mm", "spear_wood", "rag", "tshirt", "wallet_leather",
       "hammer", "cudgel", "2x4", "bottle_plastic", "soup_veggy", "flashlight",
       "sewing_kit", "disinfectant", "manual_first_aid"}


def first_sprite(value):
    """Choose the first nonempty layer variant, deterministically."""
    if isinstance(value, int):
        return value
    if isinstance(value, dict):
        return first_sprite(value.get("sprite"))
    if isinstance(value, list):
        for part in value:
            index = first_sprite(part)
            if index is not None:
                return index
    return None


def extract(output):
    output.mkdir(parents=True, exist_ok=True)
    config = json.loads((TILES / "tile_config.json").read_text(encoding="utf-8"))
    width, height = (config["tile_info"][0][k] for k in ("width", "height"))
    entries = config["tiles-new"]
    wanted = {}
    sheets = []
    offset = 0
    for entry in entries:
        sw, sh = entry.get("sprite_width", width), entry.get("sprite_height", height)
        path = TILES / entry["file"]
        with Image.open(path) as atlas:
            cols, rows = atlas.width // sw, atlas.height // sh
        sheets.append((offset, offset + cols * rows, path, sw, sh, cols))
        offset += cols * rows
        for tile in entry.get("tiles", []):
            ids = tile.get("id", [])
            if isinstance(ids, str):
                ids = [ids]
            for name in IDS.intersection(ids):
                wanted[name] = tile
    missing = IDS.difference(wanted)
    if missing:
        raise ValueError(f"Missing actual tiles: {sorted(missing)}")
    images = {}
    def crop(index):
        for start, end, path, sw, sh, cols in sheets:
            if start <= index < end:
                if path not in images:
                    images[path] = Image.open(path).convert("RGBA")
                local = index - start
                x, y = local % cols * sw, local // cols * sh
                return images[path].crop((x, y, x + sw, y + sh))
        raise ValueError(f"Out-of-range sprite index: {index}")
    for name, tile in sorted(wanted.items()):
        index = first_sprite(tile.get("fg"))
        if index is None:
            raise ValueError(f"No foreground tile: {name}")
        fg = crop(index)
        bg_index = first_sprite(tile.get("bg"))
        if bg_index is not None:
            bg = crop(bg_index)
            if bg.size == fg.size:
                fg = Image.alpha_composite(bg, fg)
        if not fg.getbbox():
            raise ValueError(f"Blank tile: {name}")
        # A tiny uncompressed format keeps the runtime dependency-free.
        (output / f"{name}.rgba").write_bytes(struct.pack("<II", *fg.size) + fg.tobytes())
    for img in images.values():
        img.close()
    shutil.copyfile(ROOT / "data/font/Terminus.ttf", output / "Terminus.ttf")
    shutil.copyfile(TILES / "tileset.txt", output / "tileset.txt")
    for location in (TILES, ROOT / "gfx", ROOT / "data/font"):
        for path in location.iterdir():
            if path.is_file() and any(term in path.name.lower() for term in ("license", "copying", "credit", "readme", "ofl")):
                shutil.copyfile(path, output / (location.name + "-" + path.name))
    print(f"Extracted {len(wanted)} real UltiCa item sprites and Terminus font.")


if __name__ == "__main__":
    extract(Path(sys.argv[1]))

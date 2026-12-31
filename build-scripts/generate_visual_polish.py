#!/usr/bin/env python3
"""Render original 32px inventory/furniture/vehicle sprites for Immersion.

Each mod has its own atlas, so the matching mod tiles load independently.
No base-game sprite pixels are copied. Re-running this script is deterministic.
"""
from pathlib import Path
import json
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1] / "data/mods"
S = 32
EDGE = "#222a29"
METAL = ("#47534f", "#76837b", "#a7b0a1")
STEEL = ("#343e42", "#59686a", "#8c9c98")
WOOD = ("#564133", "#886748", "#b29469")
FABRIC = ("#3c4b42", "#65765c", "#91a085")


def sprite(kind, color=STEEL):
    """Create a readable, subtly weathered pixel silhouette."""
    im = Image.new("RGBA", (S, S))
    d = ImageDraw.Draw(im)
    dark, mid, light = color

    def poly(points, fill, outline=EDGE):
        d.polygon(points, fill=fill, outline=outline)

    def line(points, fill, width=1):
        d.line(points, fill=fill, width=width)

    def rect(box, fill, outline=EDGE):
        d.rectangle(box, fill=fill, outline=outline)

    def box(x, y, w, h, depth=4):
        # A shallow isometric top and front/front-side edge.
        poly([(x, y + depth), (x + depth, y), (x + w, y), (x + w - depth, y + depth)], light)
        poly([(x, y + depth), (x + w - depth, y + depth), (x + w - depth, y + h), (x, y + h)], mid)
        poly([(x + w - depth, y + depth), (x + w, y), (x + w, y + h - depth), (x + w - depth, y + h)], dark)

    def rivets(points):
        for x, y in points:
            d.point((x, y), fill="#c4c7af")

    if kind == "substrate":
        box(6, 9, 21, 15)
        rect((9, 15, 16, 20), "#3d5b54")
        rect((18, 15, 22, 18), "#ad8d53")
        line([(10, 11), (22, 11)], "#c4c7c0")
        rivets([(8, 18), (23, 21)])
    elif kind == "alloy":
        poly([(4, 15), (13, 8), (27, 13), (19, 20), (5, 19)], mid)
        poly([(5, 19), (19, 20), (27, 13), (27, 17), (19, 24), (5, 23)], dark)
        line([(6, 16), (13, 10), (24, 14)], light)
        line([(8, 19), (18, 20)], "#b9bfb2")
    elif kind == "composite":
        box(5, 7, 22, 17)
        for y in range(12, 23, 3):
            line([(7, y), (22, y)], dark)
        for x in range(9, 24, 4):
            line([(x, 12), (x, 22)], "#6f7165")
        line([(9, 9), (24, 9)], "#b3b8ad")
    elif kind == "circuit":
        box(5, 7, 23, 19)
        rect((10, 13, 19, 21), "#202d2b")
        for y in (14, 17, 20):
            line([(7, y), (10, y)], "#b8a369")
            line([(19, y), (23, y)], "#b8a369")
        rect((21, 12, 25, 15), "#bd9854")
        rivets([(7, 12), (22, 24)])
    elif kind == "filter":
        rect((9, 8, 23, 24), dark)
        rect((10, 10, 22, 22), mid)
        for x in range(11, 23, 3):
            line([(x, 11), (x, 21)], light)
        rect((7, 7, 25, 10), "#404744")
        rect((7, 22, 25, 25), "#404744")
        line([(9, 8), (23, 8)], "#aaa59d")
    elif kind == "medical":
        box(5, 9, 22, 16)
        rect((9, 15, 21, 21), "#ccc9b7")
        rect((14, 15, 16, 21), "#a85e49", "#a85e49")
        rect((12, 17, 18, 19), "#a85e49", "#a85e49")
        line([(8, 24), (21, 24)], "#9b9787")
    elif kind.startswith("charge"):
        # Cartridge shapes and distinct identification bands.
        poly([(10, 7), (18, 7), (23, 12), (22, 24), (9, 24), (8, 12)], dark)
        rect((10, 12, 21, 22), mid)
        rect((10, 15, 21, 18), light)
        rect((9, 23, 23, 25), "#535b54")
        line([(12, 8), (16, 8)], "#b2b9a9")
        if kind == "charge_behemoth":
            rect((13, 4, 17, 8), "#8c8c7a")
        elif kind == "charge_lancer":
            poly([(12, 8), (15, 3), (18, 8)], light)
        elif kind == "charge_thunderhead":
            rect((10, 5, 21, 8), "#645641")
        elif kind == "charge_warden":
            line([(15, 11), (15, 22)], "#c4b58b")
        rivets([(11, 20), (20, 20)])
    elif kind == "bench":
        box(4, 14, 24, 13, 3)
        rect((5, 6, 25, 14), dark)
        rect((7, 7, 24, 12), mid)
        line([(8, 8), (23, 8)], light)
        rect((6, 14, 25, 19), mid)
        line([(15, 8), (15, 18)], dark)
        line([(9, 23), (20, 23)], "#a5a48d")
    elif kind == "locker":
        box(4, 8, 25, 19)
        rect((7, 15, 22, 24), mid)
        line([(8, 16), (21, 16)], light)
        rect((13, 18, 17, 20), METAL[2])
        line([(8, 23), (21, 23)], dark)
    elif kind == "table":
        poly([(4, 7), (25, 7), (28, 12), (7, 12)], light)
        rect((7, 12, 27, 15), mid)
        rect((14, 15, 19, 24), dark)
        poly([(9, 24), (24, 24), (26, 27), (7, 27)], dark)
        line([(7, 9), (24, 9)], "#c1a37a")
    elif kind == "pockets":
        rect((5, 5, 26, 26), dark)
        rect((7, 7, 24, 24), mid)
        for x in (8, 17):
            for y in (10, 18):
                rect((x, y, x + 6, y + 5), light)
                line([(x + 1, y + 1), (x + 5, y + 1)], mid)
        line([(6, 6), (25, 6)], "#afa88a")
    elif kind == "lamp":
        rect((10, 5, 21, 9), dark)
        line([(15, 9), (15, 12), (20, 14)], mid, 2)
        poly([(16, 13), (23, 13), (27, 19), (13, 19)], mid)
        line([(14, 18), (26, 18)], light)
        rect((16, 19, 24, 21), "#d6c79a")
        line([(19, 15), (22, 15)], "#b4b1a1")
    elif kind in ("press", "press_mount"):
        if kind == "press_mount":
            box(4, 20, 24, 9, 3)
            line([(7, 26), (23, 26)], "#ac8d64")
        else:
            box(5, 22, 22, 5, 3)
        rect((8, 9, 12, 23), dark)
        rect((22, 9, 25, 23), dark)
        rect((8, 8, 25, 11), mid)
        rect((15, 10, 18, 19), STEEL[1])
        rect((12, 19, 21, 21), "#4b514a")
        line([(17, 9), (25, 4)], STEEL[2], 2)
        rect((24, 3, 28, 6), "#78634a")
        line([(10, 12), (10, 21)], light)
    elif kind == "raincatcher":
        poly([(4, 9), (13, 5), (27, 9), (26, 19), (15, 24), (5, 18)], dark)
        poly([(6, 10), (14, 7), (25, 10), (22, 17), (15, 21), (8, 16)], mid)
        line([(6, 10), (15, 21), (25, 10)], light)
        line([(5, 18), (5, 27)], WOOD[1], 2)
        line([(26, 18), (26, 27)], WOOD[1], 2)
        line([(15, 21), (15, 26)], STEEL[2])
    return im


GROUPS = {
    "lost_prototypes": [
        ("ec_lp_substrate", "substrate", STEEL),
        ("ec_lp_alloy_stock", "alloy", METAL),
        ("ec_lp_composite_stock", "composite", ("#383c3b", "#636760", "#9e9e8b")),
        ("ec_lp_circuit_stock", "circuit", ("#344538", "#54715a", "#83a07c")),
        ("ec_lp_filter_stock", "filter", ("#585547", "#8c8061", "#b3aa86")),
        ("ec_lp_medical_stock", "medical", ("#474e49", "#777d71", "#c0c2ac")),
        ("ec_lp_behemoth_charge", "charge_behemoth", ("#414b51", "#68777c", "#a77d54")),
        ("ec_lp_lancer_charge", "charge_lancer", ("#3c4d46", "#65766d", "#719a8e")),
        ("ec_lp_thunderhead_charge", "charge_thunderhead", ("#514a3b", "#827755", "#c4aa61")),
        ("ec_lp_warden_charge", "charge_warden", ("#434248", "#747179", "#a78c91")),
    ],
    "mobile_living": [
        ("ec_ml_storage_seat_kit", "bench", FABRIC),
        ("ec_ml_floor_locker_kit", "locker", WOOD),
        ("ec_ml_dinette_kit", "table", WOOD),
        ("vp_ec_ml_cargo_pockets", "pockets", FABRIC),
        ("vp_ec_ml_reading_lamp", "lamp", STEEL),
    ],
    "renewable_industry": [
        ("ec_ri_handpress", "press", WOOD),
        ("ec_ri_raincatcher", "raincatcher", ("#374e4a", "#617e77", "#91a396")),
        ("f_ec_ri_press_mount", "press_mount", WOOD),
    ],
    "vehicle_engineering_expanded": [
        ("vp_ec_vee_cabin_light", "lamp", METAL),
    ],
}


def main():
    for mod, entries in GROUPS.items():
        directory = ROOT / mod
        sprites_dir = directory / "mod_tileset"
        sprites_dir.mkdir(exist_ok=True)
        cols = min(5, len(entries))
        atlas = Image.new("RGBA", (cols * S, ((len(entries) + cols - 1) // cols) * S))
        tiles = []
        for i, (identifier, kind, palette) in enumerate(entries):
            atlas.paste(sprite(kind, palette), (i % cols * S, i // cols * S))
            tiles.append({"id": identifier, "fg": i, "rotates": identifier.startswith("vp_")})
        atlas.save(sprites_dir / "visual_polish.png", optimize=True)
        config = [{"type": "mod_tileset", "compatibility": ["UltiCa", "UltimateCataclysm"],
                   "tiles-new": [{"file": "mod_tileset/visual_polish.png",
                                  "sprite_width": S, "sprite_height": S, "tiles": tiles}]}]
        (directory / "visual_polish_tileset.json").write_text(json.dumps(config, indent=2) + "\n")
    print("Generated", sum(map(len, GROUPS.values())), "original sprites across", len(GROUPS), "mods")


if __name__ == "__main__":
    main()

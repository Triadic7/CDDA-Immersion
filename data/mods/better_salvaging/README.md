# Everyday Cataclysm: Better Salvaging 1.0.0

## Installation
Extract better_salvaging into data/mods. Enable the mod while configuring a world. Empty containers and remove batteries first. Back up existing worlds before changing mods. No dependency on Sensible Crafting.

## New disassembly recipes
Use the normal disassembly action (rather than crafting) to recover the listed materials. The amounts are nominal; damage or game disassembly mechanics may reduce the actual yield.

### Electronics & audio
- bimetal thermostat: 2 × scrap cast iron, 4 × raw copper wire (4 min).
- antenna: 10 × raw copper wire (2 min).
- breadboard: 5 × raw copper wire, 1 × plastic chunk (5 min).
- speaker cable: 12 × copper wire (3 min).
- headphones: 4 × copper wire, 2 × electronic scrap (5 min).
- XLR microphone: 5 × copper wire, 3 × electronic scrap, 1 × plastic chunk (8 min).
- smart watch: 1 × circuit board, 1 × electronic scrap (6 min).
- fitness band: 1 × electronic scrap (5 min).
- electric toothbrush: 1 × plastic chunk, 3 × copper wire, 2 × electronic scrap (5 min).
- smart lamp (off): 2 × plastic chunk, 1 × scrap aluminum, 4 × copper wire, 2 × electronic scrap (8 min).

### Textiles & bags
- body pillow: 8 × cotton balls, 35 × cotton patch (8 min).
- doormat: 80 × cotton patch (12 min).
- wallet: 6 × plastic sheet (3 min).
- large wallet: 2 × leather patch (3 min).
- travel wallet: 10 × leather patch, 12 × plastic sheet (10 min).
- lanyard: 10 × plastic sheet (3 min).
- nylon bag: 24 × synthetic fabric patch (8 min).
- reusable plastic sack: 50 × plastic sheet (8 min).
- suitcase: 100 × cotton patch, 2 × short plastic zipper (15 min).
- suitcase: 40 × plastic chunk (20 min).

### Household & containers
- plastic flower pot: 2 × plastic chunk (5 min).
- gallon jug: 16 × plastic sheet (3 min).
- plastic tub: 3 × plastic chunk (5 min).
- clothes hanger: 1 × plastic chunk (2 min).
- toilet brush: 1 × plastic chunk, 1 × scrap metal (4 min).
- cutting board: 1 × small wood block, 1 × splintered wood (5 min).
- picture: 2 × splintered wood, 5 × paper (5 min).
- stapler: 1 × plastic chunk (4 min).
- scrub brush: 1 × plastic chunk (3 min).
- rubber hose: 9 × chunk of rubber (6 min).
- paper sack: 45 × paper (5 min).

### Toys & recreation
- figurine: 1 × plastic chunk (4 min).
- large figurine: 6 × plastic chunk (8 min).
- fidget spinner: 1 × ball bearing (4 min).
- Jigsaw puzzle: 25 × piece of cardboard (4 min).
- Four in a Row set: 30 × piece of cardboard (7 min).
- Pop-up Pirate: 18 × plastic chunk (12 min).
- mahjong set: 45 × plastic chunk (20 min).
- saxophone: 5 × chunk of brass (20 min).
- grim reaper's scythe: 6 × plastic chunk (8 min).

## New recycling recipes
Use the crafting menu:
- Two brass candlesticks → one chunk of brass.
- Five standard plastic bottles, ten small bottles, two large bottles or two plastic paint cans → one plastic chunk.
- Three pairs of tinted glass lenses → one glass shard.

## Balance and verification
No core recipe overrides. Source IDs, output IDs, tool qualities, skills, duplicate disassembly IDs, unique recipe IDs and nominal material mass were checked against the supplied Steam 0.I game data. Every disassembly returns no more than 85% of the object’s nominal mass. Generic cut-up salvage may already be available for some items. Runtime loading and recovery have not been tested in game.

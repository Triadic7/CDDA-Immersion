# Everyday Cataclysm: Sensible Crafting (1.0.0)

Target: uploaded Steam CDDA 0.I game data. JSON only; no executable modifications.

## Installation
Extract the sensible_crafting folder into the game data/mods folder. Enable Everyday Cataclysm: Sensible Crafting when configuring a world. Back up existing worlds before changing active mods.

## Design
Existing recipe IDs are overridden, not duplicated. All original ingredients remain available; no yield, skill, tool, proficiency, or single-craft time changes. Batch discounts only apply to multiple crafts; ingredients are still consumed normally. Other mods overriding the same recipes may conflict.

## Changes
- **cotton_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **canvas_patch**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_cotton_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_canvas_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_denim_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_leather_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_felt_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_nylon_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_lycra_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_neoprene_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_faux_fur_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **sheet_fur_patchwork**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **needle_wood**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **candle**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged. A cotton patch can be cut and twisted into a wick.
- **oatmeal_cooked**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **oatmeal_deluxe**: Maximum 25% batch-time saving (reached over 4 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **bandages_makeshift**: Maximum 20% batch-time saving (reached over 5 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **bandages_makeshift (with_tool)**: Maximum 20% batch-time saving (reached over 5 additional crafts per standard game batch scaling); original single-craft time unchanged.
- **paper**: Paper pulp may be made from 25 pieces of waste cardboard (250 g before losses).
- **washboard**: Two sticks may replace one plank; existing carving quality and time retained.
- **makeshift_funnel**: Flexible plastic sheets can replace discarded bottles or foil.
- **pancakes**: Additional syrup and honey options.
- **fruit_pancakes**: Additional syrup and honey options.
- **buttered_toast**: Clarified butter can replace ordinary or raw butter.
- **biscuit**: Plant-based milk can replace ordinary milk.

## Verification
All 25 recipe identities and all resulting item/requirement references in their component lists were checked against the supplied game JSON. Original fields and alternatives were checked for preservation. JSON and ZIP integrity checked. The game executable was not provided, so no in-game load test was performed.

# Future content generation and compatibility guide

**Status: proposal, not implemented by this documentation.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. All proposed identifiers and numbers are design contracts subject to implementation and tests; do not use new JSON keys in playable mods until enabled by the engine.

## Read before creating any new mod or engine-dependent content

Use [DESIGN.md](DESIGN.md) for status and release gates. Until implementation landings explicitly update these specs and schema, **none of the proposed JSON properties are accepted by the baseline engine**. Stock CDDA JSON mod docs under `doc/JSON` remain source of truth. The original 0.I game and all 23 optional mods remain ordinary selectable packs. Engine-dependent content may require a new core feature ID or capability declaration only after implemented; do not invent dependencies. New IDs namespaced `imm_` (existing Everyday Cataclysm IDs unchanged). Preserve modinfo IDs, save compatibility, existing mapgen and world-generation rarity. No unwanted experimental wound mechanics.

## Generator checklist

**Weapon/attachment:** audit existing item IDs, inherited properties and compatible profile; choose only appropriate slots. For every new item include type/id, inherited base, vanilla weights/volume/moves/damage and materials, profile/tag or explicit opt-out, stock default stats, rarity and spawn groups. Each attachment specifies one slot, actual compatible tags and bounded game-stat deltas, no independent durability; display +N count not power. Include install/remove skill/time abstract requirements and location-appropriate loot; no physical assembly instructions. Use original sprite/looks_like appropriate to native Ultica, no asset duplication. Validate future schema only after engine support and migration fixtures; preserve unmodified parity and ensure all attachment IDs resolve.
**Light source:** specify explicit emitter ID, source type, whether on/off, scalar unchanged, `light_rgb` only after engine support, neutral fallback, inheritance, expected day/night, beam type and power. Police light IDs already exist. No tint of nonemitters. 
**Settlement:** declare type/anchor, eligible terrain, owner, capacity/stock/defense and hazard, quest/ownership protection and claim rules. Include 3–4 location variants where new worldgen; no duplicate ID or invalid footprint, verify connectivity and natural spawn rarity; no automated full map generation by sim. NPC jobs/group memberships, scavenger supplies and outcomes are engine records not raw spawn loops. 
**Hordes and enemies:** actual monster IDs, existing family/evolution, habitat/terrain, age-weighted groups and eligibility. No aquatic variants on dry terrain; not all mutations are tanks. Reserve existing populations, no infinite spawn. 
**Siege:** register a settlement rather than an additional timer/spawner when engine simulation owns it; original Long Siege optional mod fallback. Record threat factors and per-settlement cooldown; no destructive quest hub/player property offscreen default. 
**General:** verify actual fields against current repo; reference IDs, JSON syntax, dimensions, weights/volume units, item-group semantics, road/stair connections, vehicle structure adjacency. Preserve assets and attribution; use original pixel art native Ultica-compatible scale (32×32 or taller sprites if needed), no high-res placeholders, do not create sprites for abstract offscreen records. Test with selected vanilla version and existing mods, static JSON not runtime proof. 
## Change process

1. Open development branch; inspect affected real C++ consumers and data inheritance rather than blindly generating JSON from this spec.
2. Update schema docs (implemented/proposed/deprecated), compatibility, spawn odds and balance rationale when making actual engine changes. Include test plan, migration and option behavior.
3. Validate source, run tests, portable Windows build, test disposable world; include screenshots for lighting and UI. No commits to baseline, no promotion main until release candidate safe.
4. Record changed asset IDs, compatibility fixes and version; do not make feature required for ordinary mod packs until tested.
5. Keep documents in this directory as stable cross-session memory; no external copy is authoritative. Update status with implementation commit and tests, not with aspirations.

## Audit source index

Source links in individual specs pin to the inspected SHA, not mutable branch lines. Verified hooks include item factory/contents/tname/attack and spawn group; level cache, map sources and tile draw; nearby NPC travel, overmap movement/monster persistence, faction/camp and master save; existing Long Siege EOC data. Actual implementations and proposed schema keys are intentionally distinct. 

## Location quality gates

For JSON-only mapgen updates preserve terrain IDs, connected map seams and
vertical transition coordinates; new scene architecture should use existing
game-supported terrain and furniture. Favor function-specific rooms, irregular
floor plans, circulation loops, believable furnishing, distinct scenario
variants and logically placed loot/enemies over repetitive empty rectangles.
Use [LOCATION_OVERHAUL.md](LOCATION_OVERHAUL.md) for the current implementation
and coverage targets. Measure spawn accessibility across fresh seeded worlds;
do not infer actual coverage from occurrence weights.

## Building and interior generation

Use [ARCHITECTURAL_GENERATION.md](ARCHITECTURAL_GENERATION.md) as the current
room-first standard. Generate room profiles and fitouts offline, preserve
authored mapgen IDs and vertical connections, and run the architecture and
furniture validators before publishing. Do not populate rooms by independent
furniture rolls or introduce condition-based furniture replacements.

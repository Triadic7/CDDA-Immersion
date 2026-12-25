# Immersion location furniture and encounter standards

Status: active design standard following manual playtesting. These targets
describe architectural quality goals; implementation details and limitations are recorded in ARCHITECTURAL_GENERATION.md.

## 1. Room function before decoration

- Plan the actual rooms, entrances, windows, exits, stairs, and service routes
  before furnishing. Every occupied room should have a plausible primary use.
- Use existing vanilla furniture and sprites first. A new furniture ID must fill
  an important visual or functional gap; do not create redundant variants merely
  to raise the unique-ID count.
- Furnish in coherent groups: desk + chair + papers; kitchen + stove + sink +
  fridge; bed + wardrobe + nightstand; workbench + task lighting + equipment.
- Furnish edges and functional islands rather than uniformly scattering objects.
  Keep circulation, door swings, stair landings, and emergency routes clear.
- Prefer varied flooring, interior walls, glass, partitions, appliances, artwork,
  plants, seating, and practical fixtures over rows of generic loot containers.

## 2. Density and repetition budgets

Measure by room and floor, across every authored variant, excluding walls,
open air, water, exterior yards and vehicle footprints. Furniture occupancy is
the share of usable interior ground tiles occupied by furniture. Storage share
is generic crates, racks, shelves and lockers divided by furniture tiles.
These are review targets, not hard placement algorithms.

| Room role | Furniture occupancy | Generic storage share (maximum) |
| --- | --- | --- |
| Hall, lobby, circulation | 5–15% | 10% |
| Residential bedroom/living area | 20–35% | 10% |
| Kitchen, bathroom, cafeteria | 20–40% | 15% |
| Office, classroom, public services | 20–35% | 15% |
| Clinic, laboratory, containment | 20–40% | 20% |
| Workshop, factory, ship interior | 20–40% | 25% |
| Dedicated warehouse, cargo hold, stockroom | 25–55% | 65% |
| Roof, landing, empty/damaged room | situational | situational |

- Target <= 20% generic storage across most occupied mixed-use buildings; allow
  justified exceptions for actual cargo and logistics sites.
- No more than three identical generic storage pieces in a row outside a
  deliberate warehouse/stockroom. Do not replace every excess crate with a
  different container; replace some with purposeful fixtures or open space.
- Rooms should use at least three relevant furniture families when size and
  function allow. Don't force variety into bathrooms, cells, or tiny closets.
- A factory, shipyard, laboratory or tower must not be an indistinguishable
  collection of desks, crates, racks, and lockers.

## 3. Shared furniture collection

Prefer a small, optional shared core if genuinely new assets are needed. All
participating mods must declare its dependency; preserve a working installation
path and review existing worlds for ID compatibility. Unique specialist props
may instead remain in their original mod. Start with approximately 20–30 new
families only after auditing vanilla IDs. Candidate families:

- Public/residential: sectional seating, coffee tables, reception stations,
  decorative partitions, wall artwork, TV/media consoles, drinking fountains,
  vending equipment, booth seating, noticeboards.
- Industrial/maritime: tool shadow boards, hose reels, pallet jacks (decorative
  parked prop if appropriate), stationary winches, mooring fitting, cargo
  scanner, ship bridge consoles, radar/navigation console, pump assembly,
  industrial control station, machinery housings, emergency life-ring station.
- Science/security: sealed containment pod, specimen rack, autopsy station,
  decontamination booth, emergency eyewash, observation station, wall-mounted
  medical equipment, security checkpoint desk and monitoring station.
- Apocalypse scenes: overturned furniture, improvised barricades, broken
  fixtures, damaged equipment, and survivor sleeping/medical stations; use
  existing furniture, fields and terrain where possible.

Each new definition must specify purpose, appropriate passability, interaction,
bash/deconstruct behavior and loot (if any), with a matching in-game sprite and
an ASCII fallback. No duplicate high-value salvage or free storage buffs just
because more furniture is present. Decorative props should not have arbitrary
computer interactions or contain valuable items.

## 4. Environmental scenes and meaningful variants

- Distinct room purposes: offices, bathrooms, break rooms, machine rooms,
  security stations, dining areas, private quarters, storage closets, clinics,
  containment cells, and public gathering areas where appropriate.
- Tell a coherent story per scene: evacuation, barricaded refuge, forced entry,
  abandoned shift, containment failure, flooded compartment, firefight, fire or
  ordinary untouched room. Keep damage, blood, debris and supplies localized.
- Use changed room geometry and circulation as well as furnishing changes:
  offset corridors, loops, alternate exits, irregular room sizes and dead ends.
- Keep deliberate quiet rooms and damaged empty spaces; avoid identical
  graffiti or guaranteed encounters in every room.
- Distinguish variants by function, damage and internal layout, not just rotation
  or randomized furniture. Align vertical transitions and preserve mapgen seams.

## 5. Encounter generation

- Aquatic sites require dry-land worker/security zombies in populated operational
  areas. Keep aquatic-only animals and enemies in suitable water/shore terrain.
  Use a few guaranteed baseline encounters at valid dry coordinates in active
  areas, supplemented by probabilistic spawns; not every submap needs enemies.
- Initial normal-density playtest target: 1–4 zombies per occupied 24x24 work
  area, more in designated crowd/containment scenes and fewer in quiet areas.
  Keep elite encounters rare and intentional; don't make large water/wilderness
  footprints uniformly hostile.
- Lost Prototypes require themed containment wings, clearly separated ordinary
  staff zombies and dangerous prototype encounters, and meaningful warning signs
  and approach routes. Do not place enemies inside solid walls or impassable
  furniture. Preserve scarce prototype loot and world uniqueness.
- Check actual spawned creatures on fresh maps, not merely the existence of
  monster definitions or debug sightings. Log world spawn density, variant,
  local terrain, group, chance and observed result. Validate at normal density,
  multiple seeds, and after reload; respect intentionally peaceful maps.

## 6. Sprite release gate

- A JSON ID declared in a tileset does not prove it renders correctly. Check
  exact tileset compatibility, ID matching, transparency, dimensions, atlas
  order, sprite indices (including rotations/variations), and actual appearance.
- In the current loader, sprite IDs are offset once per mod tileset, not per
  PNG within its tiles-new array. Later PNGs therefore need indices accounting
  for every preceding atlas's full cell capacity. Aquatic Expansion's enemy
  sheet starts after 16 item cells but uses IDs 0–14; Lost Prototypes' enemy
  sheet starts after 30 prototype cells but uses IDs 0–5. This is a concrete
  static mismatch consistent with incorrect/invisible monster artwork; verify
  corrected indices in UltiCa in the existing executable before release.
- Test every new custom furniture and monster sprite in the rendered game;
  reject invisible or unrelated tiles, except explicitly designed invisibility.

## 7. Playtest checklist and current baseline

- Static audit: valid JSON/IDs, rows, seams, exits, vertical transitions,
  accessible furniture and encounter coordinates; review occupancy/storage
  targets and contiguous repetition. Count actual direct IDs separately from
  palette and conditional placement rules.
- Visual audit: preview complete floors in ASCII/PNG, then load at least three
  variants or all available variants in the current executable. Inspect actual
  sprite rendering, room identity, paths, furniture interactions, loot and
  encounters. Use new maps; old generated submaps retain previous contents.
- Current snapshot of directly mapped furniture across all authored layout
  definitions (not a single spawned map): Aquatic Expansion 15,813/25,961
  generic storage tiles (60.9%); Lost Prototypes 4,964/15,930 (31.2%);
  Vertical Cataclysm 6,063/26,951 (22.5%). Prioritize Aquatic Expansion.
- Aquatic Expansion has place_monster entries in 968 of 1,024 row layouts,
  mostly 40–72% group placements. Those records alone do not confirm observed
  monster generation. Reproduce the empty-location report before calling fixed.
- No C++ changes or rebuild are required for the proposed JSON/art work.

## 8. Furniture Core implementation and generation contract

The 200-model collection supersedes the initial 20–30 family proposal. Exact
allocation and base equivalents are listed in [FURNITURE_CATALOG.md](FURNITURE_CATALOG.md).
Every model inherits a destructible vanilla furniture definition; 60 model
construction/placement entries copy vanilla skill, component, tool and time
requirements. Bash and deconstruction are inherited rather than introducing
more generous salvage. Some specialized machinery is a static housing rather
than a functional machine. Switchable vanilla appliances retain their existing
conversion interaction, but the converted appliance uses its vanilla model.
This fork's television is an inert item; the television cabinet deliberately
does not introduce a fake on/off action. Do not claim power or functionality
that the current JSON engine does not provide.

- 200 distinct IDs, 665 referenced original native 32x32 sprite cells, 31 models
  with six multitile states and cardinal variants. Connected sectional sofas,
  counters, sinks, low dividers and barriers have connection groups; the
  design uses existing vanilla counters' connections where relevant.
- 93 base-equivalent weighted pools and 17 themed palettes. Templates use
  80 furniture-only 5x5/7x7 nested fitouts, four layouts for each of 20 roles.
  Reserve an appropriate clear rectangle and enter from its open circulation
  path; never overwrite stairs, item/vehicle placements or walls.
- Optional Vanilla Interiors mod overrides only the complete
  standard_domestic_palette_no_items definition, retaining its other mappings,
  parameters and loot behavior. It adds weighted alternatives to 27 direct
  furniture symbols. Other mods overriding that same palette may conflict.
- Select furniture by role and compatible footprint, use weighted alternatives
  for variety, vary positions when possible, and prefer safe existing loot/
  vehicle/vertical placements. Do not use global condition-based replacements.
- RGB fixtures: nine terrain variants inherit the scalar light brightness and
  floor properties of existing functioning vanilla ceiling lights, with warm
  residential, neutral office, cold lab/maritime, clinical and emergency hues.
  They are permanently emitting fixtures only where vanilla lit terrain would
  make sense. Dark or unpowered appliances don't magically generate light.
  Do not change RGB engine code, power behavior or add an arbitrary light to
  every furniture tile. Existing executable must support the light_color field.
- Regenerate assets from the repo root with
  `python build-scripts/generate_immersion_furniture.py` (Pillow required).
  The catalog is in build-scripts/immersion_furniture_catalog.txt. Review art in
  game, especially orientation, scale, connection edges, sprite fallback,
  conversion/dismantling and actual RGB effects. No engine test was run.

## Architectural room library

The current architectural standard is [ARCHITECTURAL_GENERATION.md](ARCHITECTURAL_GENERATION.md).
Use the authored room profiles and coordinated anchor layouts rather than
independent furniture rolls. Maintain the legacy templates for compatibility.


See [whole-building furnishing generation standards](FURNISHING_GENERATION.md) for approved scoped rarity budgets, five-pass arrangements, architectural variant policy and verification gates.

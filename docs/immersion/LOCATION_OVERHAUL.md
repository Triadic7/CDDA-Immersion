# Location overhaul — JSON-only playtest pass

This pass addresses manual observations of empty towers, warehouses, shipyards,
convoys, and the scarcity of custom locations in a 900-overmap-tile search.
Existing overmap IDs, mapgen entries, footprints, stair and ladder coordinates,
and existing loot/vehicle placements are retained (four convoy pickups are
replaced with existing humvees). No engine changes are necessary.

## Design changes

- The 14 location-bearing packs are included: Aquatic Expansion, Better Interiors,
  Forgotten Places, Last Evacuation, Lost Prototypes, Megastructures, Modern Homes,
  Renewable Industry, Specialist Survivors, Survivor Camp Plus, Underground
  Expansion, Urban Diversity, Vehicle Engineering Expanded, Vertical Cataclysm.
- Large interior floor plates receive staggered, unequal-sized room cores
  with two offset doors and circulation around them. Existing exterior walls,
  multimap seams and stair/ladder locations are retained. Role-specific furnishings
  include residential bedrooms, lounges, kitchens, clinics, workshops, offices,
  security rooms, retail areas, bunkrooms and storage; roofs and water stay open.
- Towers receive additional links through interior partitions, barricaded rooms,
  trapped zombie placements, a limited residential survivor encounter, parking
  markings and aligned decorative lift floor markings. The lifts have no
  controls and do not implement elevator travel.
- Lost Prototypes retains its globally unique site IDs and scarce equipment.
  Some research areas now include reinforced observation glass, containment
  enemies and sealed storage with ordinary electronics; existing rare loot
  chances are unchanged. Convoys receive humvees, perimeter sandbags and warning
  graffiti. Lab encounters use existing mod creatures and vanilla zombies.
- Evacuation checkpoints/quarantine areas receive broken-up barbed-wire perimeter
  segments, existing guard-post ladder structures receive additional furnishings,
  and major structures have location-appropriate graffiti. Waterfront structures
  retain the existing shore/ocean/lake constraints and gain dockside cargo
  equipment and functional interior furnishing.
- Existing variants are retained and room sizes, positions, role selections,
  furniture and story details differ between variants. This is a broad layout
  pass, not a fully hand-authored replacement for every building. Exterior
  footprints and existing upper-floor geometry are intentionally unchanged.
- Smaller buildings retain their functional rooms and get complementary furniture;
  camp construction fitouts receive additional paired seating.

## Spawn tuning

CDDA treats the occurrence pair of a unique overmap special as a probability
ratio, not a requested number of buildings. Do not confuse `[25,100]` with
25 guaranteed placements. The engine also scales the chance with the number
of generated overmaps and rejects locations that cannot fit.

| Group | New initial eligibility |
| --- | --- |
| Megastructures | 25/100 per variant, overmap-unique rather than globally unique, distance 0–90 |
| Last Evacuation | 35/100 per variant, overmap-unique, distance 0–90 |
| Lost Prototypes / rare vehicles | At least 45/100; preserve global uniqueness and proper water constraints |
| Aquatic Expansion | At least 55/100, retain water/location requirements and uniqueness flags |
| Other overmap specials | 55/100, overmap-unique, no city distance cap |
| City buildings | Vertical weights ×2.5; Urban Diversity and Modern Homes ×1.25 |

Keep aquatic terrain and geography rules. The 75% distinct-type coverage within
900 overmap tiles is the **playtest target**, not a measured guarantee.
Large structures, coast availability, map placement contention and city
distribution can still affect placement.

## Validation and next playtest

- Repository structural validator: 23 mods, 155 JSON files, 4,065 mapgen
  definitions, zero structural errors.
- Static layout pass checked 24x24 rows, unchanged tile seams, unchanged
  stair/ladder coordinates and no splitting of previously traversable room
  components by added partitions/furniture (closed doors considered traversable).
- The current pass intentionally does not certify screen appearance, dynamic NPC
  behavior, monster balance, inter-level roof support or complete world-generation
  coverage. No executable was built or run here.

Use the existing development executable and the modified JSONs in a disposable
world. Review exact terrain name and mod configuration. Record 20 seeds;
reveal a square around the start (900 OMT radius) using the debug overmap
tools; count distinct named location types rather than tile or variant count.
Record aquatic types separately when no coast/lake is generated. For each
seed record the numerator and denominator for the coverage target; report the
median, minimum and proportion meeting 75%. Repeat at 180 OMT radius for
early-game access. Confirm no major structure crowds out vanilla towns.

Teleport to examples from each pack, test entrances, corridors, stairs, ladders,
visual furniture/sprite coverage, and existing loot. Verify at least three
variants when defined. Test the intentionally sealed rooms and ensure survivors
and monsters do not spawn in walls. Keep a back-up and use fresh worlds or
unexplored areas; generated map tiles do not automatically regenerate.

## Pass 2 — room identity and environmental scenes

The second JSON-only pass changes 13 of the 14 location-bearing packs; vehicle
engineering sites are unchanged from pass 1 to avoid interfering with the
existing large vehicle footprints. Its 1,955 changed row layouts use existing
terrain, furniture, vehicle, field, NPC and loot IDs.

- Furniture pairings: 2,927 new seats adjacent to desks/tables/workbenches,
  210 planters near public paths or roof-garden rooms, and 40 pieces of guard
  cover by existing checkpoint/quarantine features.
- Laboratory identity: 392 real lab-bench substitutions, 48 exam-chair
  substitutions and 149 reinforced observation-panel placements in interior
  partitions. Original prototypes and rare drops are unchanged.
- Scenarios: 1,363 blood-trail tile placements concentrated at room thresholds,
  416 contextual messages, 43 boarded secondary apartment doors (another
  door remains), and two additional residential survivor placements.
- Ordinary room-appropriate loot: 5,772 possible placement records across all
  layout definitions, at 22% placement chance (not guaranteed loot or unique
  equipment). Verify loot density in play; these are counts across variants,
  not the number appearing in a single location.
- Parking: 28 potential abandoned-car placements in verified clear 7x7
  pavement/floor areas, at 45% chance, heavily damaged with low fuel. Lift
  markings receive 270 decorative rear-wall details where circulation remains
  intact; no functional elevator is implemented.
- No world-generation probabilities or engine code changed in pass 2.
  Preserve pass 1's tuning until actual seeded generation coverage is measured.

Static checks against pass 1: 4,008 full 24x24 mapgen entries checked, 1,955
row layouts altered; unchanged seams and vertical transitions, no new
disconnected walkable components (door terrain considered traversable),
validated added furniture/terrain, monster, NPC, vehicle and item-group IDs.
Full structural check: 23 mods / 155 JSON files / 4,065 mapgen definitions;
zero errors. The added blood field ID is an existing vanilla field.
Engine execution, rendering, actual spawn coverage, survivor behavior,
vehicle placement and combat/loot balance remain manual playtest requirements.

## Pass 3 — shared furniture, room fitouts and baseline encounters

Requires the separate Immersion Furniture Core content mod; the optional
Vanilla Interiors palette is not required. Enable the core in an existing world
before loading the updated location packs. New map generation only: already
generated submaps are not automatically renovated.

- All 14 location-bearing packs now depend on the core. 3,122 mapgen
  definitions changed; all 200 new model IDs are used across the location
  definitions. Room composition uses the original fixtures, site/room role,
  seeded variations and usable interior geometry to choose appropriate furniture.
  Existing inventory/loot, vehicles, NPC placements, stairs and seams are
  preserved. Player-owned camp build templates receive furnishings but not
  involuntary enemy spawns.
- The across-definition generic storage shares (explicit row glyphs only, not
  a counted sample from generated worlds) fell from 60.9% to 25.9% in Aquatic
  Expansion, 31.2% to 13.2% in Lost Prototypes, and 22.5% to 5.4% in Vertical
  Cataclysm. Dedicated logistics rooms retain some practical storage. New
  purpose-specific equipment includes actual work/tool benches, industrial
  machines, centrifuges, containment housings, medical equipment and domestic
  fixtures. Large floorplates get 1,330 new short partition tiles, with
  varied positions; prior architecture is retained rather than hand-redrawing
  every building from scratch.
- 6,047 ceiling-light placements inherit existing lit-floor brightness and
  use the established light_color RGB field. Rooms retain dark areas. No
  engine, electrical-network or dynamic lighting functionality was added.
- 3,547 new direct baseline encounter records use chance 100 and valid clear
  coordinates; these are distributed over 3,105 inhabited row layouts plus
  an offshore Haven swimmer and additional dangerous lab encounters. Staff,
  civilians, guards and some prototype hosts populate appropriate areas.
  Specialist survivor sites use approaches away from the NPCs. Existing
  probabilistic encounters remain intact. The existing mapgen implementation
  explicitly ensures at least one attempted spawn for raw chance 100 even
  at low spawn density; global monster filtering, occupied tiles, already
  generated maps and runtime movement may still affect what a player sees.
  The root cause of all reported empty locations was not reproduced in-game.
- Corrected 30 later-sheet tile entries in five mods: Aquatic Expansion (15),
  Lost Prototypes (6), Last Evacuation (4), Megastructures (3), Vertical
  Cataclysm (2). The loader offsets IDs once per mod tileset, so later PNG
  entries must include the full preceding atlas cell capacity. Sprite files
  are retained. This fixes the identified static mismatch, not all potential
  rendering problems.
- No occurrence, city weight, rare-loot or C++ changes. 75% distinct-location
  coverage in a 900 OMT radius remains an unmeasured playtest goal.

### Static verification

From the repo root:
- `python build-scripts/validate_immersion_data.py` — 25 Immersion mods,
  165 JSON files, 4,145 mapgen definitions, zero structural errors.
- `python build-scripts/validate_immersion_furniture.py` — 200 inherited
  bashable furniture models, 80 nested layouts, 110 palettes and atlas bounds.
- `python build-scripts/validate_immersion_locations.py --base b1908e6cd5536d2e42f7ecbb91505d4720a3a897`
  — 4,024 row layouts, 3,547 guaranteed spawn additions, 96 explicit overmap
  specials with at least one guaranteed encounter, all 200 models used,
  zero connectivity regressions or other static errors. The checker preserves
  prior walkable connectivity, not proof of route aesthetics or live behavior.
- Test in the existing Immersion executable on a fresh world/ungenerated area:
  first inspect a shipyard, biomedical center, tower and abandoned work camp,
  and verify actual spawned monsters (including visible custom enemy sprites),
  furniture interaction, construction, salvage, connections, and colored
  lighting. Test ordinary spawn density and record the full named mapgen
  variant. Validate engine schema and gameplay there; no rebuild/run here.

## Room-aware architecture pass

The new offline room compiler applies the architectural room manifest to the
14 location-bearing packs. It preserves authored exterior shapes, stair and
elevator cells, existing point placements, special furniture and vehicle
footprints. Large eligible interiors receive new partitions, compact furniture
clusters and supporting fixtures. Existing weighted special-level variants
remain; stand-alone inhabited buildings with fewer than three mapgen choices
receive additional alternatives where safe. Roofs, seas, camp construction
updates and vehicle-only locations are deliberately not treated as rooms.
This pass does not regenerate the entire overmap footprint or guarantee actual
game-level spawn counts. See [ARCHITECTURAL_GENERATION.md](ARCHITECTURAL_GENERATION.md).

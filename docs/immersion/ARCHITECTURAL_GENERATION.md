# Architectural generation standard

Architecture is authored offline, then compiled to JSON. Runtime C++ is not
required. The approved mockups are a visual direction, not in-game screenshots.
Preserve all existing special IDs, vertical transit, vehicle footprints, custom
quest fixtures and seams unless changing the whole connected structure together.

## Room library

The Furniture Core now contains 150 named roles in 15 coherent collections,
600 role-specific 7×7 nested fitouts and 60 narrative overlays. Existing nested
IDs and palettes remain for compatibility. The room manifest lists adjacency
preferences and four layouts per role. Each fitout uses a transparent outer
ring so it can be inserted inside an existing room, not over its walls. Larger
or irregular rooms use the same anchors fitted to their actual footprint.
The 33 arrangement families have four configurations each. Their anchor order
means something: bed + nightstand + storage, sofa + table + accent seating +
media, or machine + support tooling. They are not independent random furniture
rolls. The 200 current custom furniture IDs are represented in the library.

## Architecture and placement rules

- Choose a building's former use; distinguish public, employee, maintenance,
  residential, research and security areas. A floor plan is not a loot grid.
- Prefer natural adjacencies: bedrooms beside bathrooms and living rooms;
  kitchens beside dining and pantry; containment beside observation and security;
  production beside parts receiving, inspection and maintenance.
- Fit rooms to the existing structural grid, align every stair/elevator between
  levels, preserve doors and windows, and protect all mapgen seam connections.
- Use irregular partitions, secondary corridors, niches and service spaces
  where the footprint permits. Keep access to intended reachable rooms.
- In living spaces use inward-facing furniture clusters and a clear path to
  doors. In industry use work islands, equipment rows and clearance. In labs
  pair benches with specialist instruments, containment with monitoring, and
  decontamination with restricted access.
- Reserve transition space rather than fill every available tile. Never block
  stairs, essential doors or locked-room access with randomly selected furniture.
- Use vanilla furniture where function warrants it. Custom variants should
  match the original furniture mechanics; no condition-replacement system.
- Place light terrain only on compatible unobstructed floors. Warm living
  spaces, clinical research, industrial service, dark utility spaces.
- Use contextual loot and monster groups, with monster spawns on walkable tiles.
  Maintain historical authored encounters and special quest loot. Not every
  room needs an encounter, and roof/vehicle-only chunks are not bedrooms.
- Story overlays combine contextual graffiti and selected blood fields. Use
  sparingly, not on every hallway. Do not claim static scenes implement dynamic
  events or actual structural damage.

## Build and review

Run `python build-scripts/generate_immersion_rooms.py` to regenerate the
library. The text catalog is the source of room identity and ordered anchors;
the manifest is generated. Do not hand-edit the generated mapgen output.
Use the placement pass and static validation scripts for location integration.
Render representative tower, manufacturing and blacksite maps using the real
UltiCa atlas and fixed seed; inspect circulation and room identity visually.
Static checks are not engine/runtime tests.

## Reproducing the location pass and previews

From the repository root, run the room compiler, location compiler and final
refinement in this order. The location compiler reads the pinned pre-architecture
mapgen revision to avoid stacking successive fitout passes on the same layout.

```
python build-scripts/generate_immersion_rooms.py
python build-scripts/apply_immersion_architecture.py
python build-scripts/refine_immersion_architecture.py
python build-scripts/validate_immersion_architecture.py
python build-scripts/render_immersion_architecture.py --output /path/to/previews
```

The last refinement plans deterministic residential upper floors together
rather than introducing disconnected partial walls at artificial chunk seams.
It adds production conveyor lines to the automobile plant, an arcade pinball
zone, and a mechanically inherited reinforced lab-glass alias resolving to
the existing UltiCa reinforced-glass tile. It repairs any split prior floor
component with the minimum necessary reopened tile. Existing stairs/elevator
cells remain in place.

The validated implementation is an automated architectural fitout and
partition pass, not hand-authored replacement of every exterior or special.
Some original large open halls, straight corridors, roofs, water and vehicle
sites are intentionally retained. Four nested layouts per role are
rotation-distinct, with 129 distinct arrangement geometries across families.
The fixture library and actual location rows use all 200 custom furniture IDs.
Small inhabited locations gain 61 additional weighted choices; existing
special-level variant weights are maintained. The exact target of three to
four separately designed footprints at every location is **not** independently
proved, and the existing large building special outlines are not replaced.
The generated room fitouts use the metadata offline, not an in-engine
procedural architect. Location generation and loot/spawns only affect
newly generated submaps.

Static PNGs render the committed mapgen rows with real vanilla/custom atlases,
weighted alternatives, cardinal adjacency autotiling, graffiti, fields and
simulated explicit creature placements at seed 12345. They omit dynamic RGB,
FOV, random loot, exact engine RNG, lower-floor visibility and vehicle damage.
The shipyard vessel preview draws visible known parts of an undamaged
cutaway; some part sprites have no supported ID in this external renderer.
The previews are not proof of engine rendering, room function or live spawns.

### Verified static results

The final pass checked 4,085 row layouts across 14 mods, 4,013 individual
chunk connectivity comparisons, 18 whole-floor connectivity comparisons,
1,736 existing vertical transition cells, 3,608 prior guaranteed encounter
records (including duplicated variant records), 1,251 new encounter records
and 2,406 new loot placement records. All 200 custom furniture models appear
in location rows. Twelve custom atlas sheets and 30 custom monster sprite
IDs passed the reference checks. The core structural checker reports 4,866
mapgen definitions across 25 Immersion mods and zero structural errors.
Three whole-floor routes required reopening one tile each. No executable
or CI build was run.

## Whole-building compiler

The whole-building pass reads overmap-special coordinates and assembles each
complete z-level before carving interior partitions or placing coordinated
room clusters. It retains exterior terrain, vertical transitions, authored
special fixtures, NPCs, toilets and vehicle footprints. Occupancy programs
provide room roles and support spaces; main circulation is not constrained to
24×24 boundaries. Existing deterministic special variants receive different
corridor axes and widths of wings. Independently weighted chunk variants
share the intersection of their structural envelopes, rather than assuming
the game synchronizes random weights across chunks.

Run `python build-scripts/whole_building_architecture.py --phase major`
and then `--phase other` against the preceding architecture revision (this is
a migration, not an idempotent incremental generator). No engine changes.
The compiler uses the existing room manifest and preserves loot and encounter
payloads while moving blocked placements to reachable local floor when possible.
A static preview is not proof of runtime lighting, spawning, or pathfinding.

### Static QA and preview interpretation

Run the support-site migration for the abandoned work camp and vehicle staging
pads, then `whole_building_connectivity.py` to open narrow partitions between
adjacent occupied wings. The latter preserves fixed fixtures and only opens
walls between indoor components. It does not connect separate buildings
across a yard, roof, water or void.

`validate_whole_building_architecture.py` compares against the preceding
revision. It checks 24×24 mappings, terrain/furniture IDs, unchanged placement
payloads, retained unique fixtures, exact old transition cells and corresponding
up/down stairs on deterministic first-choice floors. It reports, rather than
silently suppressing, separate indoor components and water-group spawn
coordinates. A static check is not a guarantee that the engine will spawn a
monster or that an encounter is balanced.

`render_whole_building_variants.py --output PATH` renders each available floor
option (including roofs) at eight pixels per tile from the existing UltiCa and
mod atlases. A uniform option index is used for each chunk in a sheet for
comparison; in-game random selection is independent. The renderer omits
runtime lighting, loot objects, NPCs, vehicles, group encounter resolution,
visibility, graffiti and fields. It reports missing sprite IDs separately.
Do not infer a complete new architectural variant from a furniture-only
weighted option. The offshore vehicle-only Haven has no JSON terrain rows.

This migration preserves existing overmap special definitions and rarity.
It does not establish new world-generation frequency measurements or a
condition-based substitution system. Architectural programs are deliberately
constrained by the existing roofs, vertical shafts, unique fixtures and
water/vehicle maps; this is not a hand-authored redesign of every exterior.

## Reference-driven benchmark buildings

The Luxury Residential Tower and Blacksite Research Annex are deliberately
isolated benchmarks before any further bulk rewrite. Author entire floors in
building coordinates in `build-scripts/benchmark_architecture.py`, with a
floor-specific program, then compile into 24×24 JSON slices. Never partition
or decorate each overmap tile independently. Give every occupied room an
intelligible entrance, service access, appropriately grouped furniture, and a
clear route to the vertical circulation core. Preserve functional and unique
loot payloads; rearrange them only within their original floor and variant.

* Three existing tower specials: basement utility and parking, public lobby
  and amenities, complete apartments (living/kitchen/bed/bath), rooftop
  utilities/terrace; asymmetric widths, stairs, and coherent elevator shafts.
* Four Blacksite alternatives: secure fenced compound, controlled reception
  and logistics annex, research and testing floors, executive research,
  subterranean containment/observation, utilities and roof. A persisted
  `overmap_special` parameter selects one variant across every OMT and level.
  The opt-in mapgen switch default supports old saves with an unknown value;
  this engine change does not alter switches without a default or vanilla
  building generation. Existing explored terrain is not regenerated.
* Reuse actual UltiCa-compatible fixture IDs; elevators are non-operational
  architectural shafts. Lighting uses existing RGB terrain definitions.
  Direct encounters and old loot chances are retained; new floors have
  ordinary zombies and ordinary loot, not extra prototypes.

Regression gate: `python build-scripts/validate_benchmark_architecture.py`
checks all committed slices, walkability (doors/gates considered openable),
stairs at matching coordinates, variant geometry, direct spawn positions,
fixture IDs, and the pre-overhaul gameplay payload hashes. The enabled-mod
engine test also checks variant selection across adjacent chunks and the
unknown/missing parameter fallbacks. Offline preview:
`python build-scripts/render_benchmark_architecture.py --output previews`.
It draws committed rows with actual sprites and a fixed seed; it is not an
engine screenshot, and excludes runtime visibility, RGB light shading, NPC
simulation, item rolls, and regional/overmap spawn behavior.


See [whole-building furnishing generation standards](FURNISHING_GENERATION.md) for approved scoped rarity budgets, five-pass arrangements, architectural variant policy and verification gates.

## Occupancy, security and room-completeness pass

- Treat each sufficiently large residential suite as a household: private
  bathroom with toilet, basin and shower; kitchen with sink, cooking and cold
  storage; bedroom storage/closet. Preserve stairs, existing scripted loot,
  furniture rarity and exterior access. Smaller studios may combine living and
  sleeping rooms. Avoid cutting mandatory circulation.
- Build support rooms beside existing activity areas (janitorial, maintenance,
  staff and security). Keep existing vehicle chunks reserved. New walls must
  not sever existing walkable components; no new transitions or building seams.
- Restrict only optional side rooms. Use actual vanilla pickable or electronic
  locks, and galvanized metal locked doors paired with a compatible card reader
  on the approach side. Never impose a new lock on a required stair route.
- Use localized encounter budgets proportional to interior usable area. Towers
  favor ordinary varied residents; megastructures favor larger civilian/worker
  populations and localized insects/mutants; Lost Prototypes favor ferals,
  lab security, soldiers and rare containment horrors. Keep controlled survivor
  camps peaceful and existing encounters intact.
- Security rooms may have modest chance-based ordinary military supplies;
  maintenance and laboratory utility rooms have contextual tools and supplies.
  Never duplicate world-unique prototype rewards or alter vehicle rarity.
- Compare priority benchmarks (tower, Blacksite, airport, shipyard), then audit
  all location-bearing packs against the published baseline. Static atlas
  previews are not engine runtime tests.

### Occupancy/security checkpoint

The priority benchmark was sampled before the rollout, then the final pass
audited 699 floor options across 14 packs and 19 fixed-seed comparisons. The
baseline is development commit `251a1c47aa3353f82a6b3fef15c78ba4d070eb23`.
Run `python build-scripts/validate_immersion_complete.py --base 251a1c47aa3353f82a6b3fef15c78ba4d070eb23 --report complete-validation.json`
and `python build-scripts/render_immersion_complete.py --base 251a1c47aa3353f82a6b3fef15c78ba4d070eb23 --output previews`.
The audit preserves old gameplay records, vehicle chunks, transitions, special
and rare furniture, projected access with doors openable, and validates new
optional side room locks and adjacent card readers. The existing vanilla
electronic locked metal door permits destructive entry; it does not implement
a guessed keypad code. Galvanized locked doors use the existing military card
reader terrain transformation. Some rooms are too constrained by existing
placements to support additional private partitions; compact kitchenettes are
a fallback, not a claim of complete private apartment coverage. The mapgen
chance records are candidate placements across alternative floors, not
simultaneous guaranteed monster counts. Runtime behavior and loot balance
still require manual testing with the existing executable.

## Whole-floor quality gate

Audit door jambs and isolated structural cells on the assembled floor, not on
individual 24×24 chunks. A flagged jamb or column is a review candidate, not
proof of a broken wall. Join isolated wall segments only where a one-cell
intervention preserves existing reachable components and scripted positions.
Never seal a vehicle, stair, unique loot or encounter tile. Report unresolved
candidates instead of deleting unusual doors or intentionally freestanding
columns. The offline quality compiler works on explicit row maps; nested
specials are resolved by the existing whole-building selector.

Assign compatible floor materials to whole rooms: bedrooms may use wood or
carpet, kitchens and baths use linoleum, offices use carpet or hardwood,
clinical spaces use clean linoleum and industrial rooms use concrete. Retain
light-emitting terrain, special surfaces, vehicle chunks, NPC scripts and
roof-support/collapse semantics. No random single-tile paint patches.

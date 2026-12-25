# CDDA-Immersion — Furnishing generation rules (review draft)

**Status:** Approved design specification. Prototype source: development snapshot c11afa7f703f95edfd1f49e697e6a321e8cfcc4a. Seed 12345. All 200 existing furniture IDs, mechanics and atlas indices remain unchanged. 48 sprite designs are revised in a scratch atlas. No C++, engine build, or gameplay data changes.

## 1. The furniture system must understand the building

Plan and label the entire building before furnishing it. A room belongs to an occupancy unit (apartment, suite, lab department, production line, etc.), a floor and a building. Assign a semantic room role and a coordinated collection once. Build the room's functional plan around the role, not a random furniture list. Do not reuse the exact floor arrangement or identical rotational copies as architectural variants.

### Placement passes

1. **Architecture and reservations:** mark doors, stairs, lifts, thresholds, evacuation/circulation lanes, windows, fixed gameplay objects, vehicle footprints, and existing encounters. Retain 2-tile main hall lanes where geometry supports it; leave 3-tile industrial truck/forklift lanes and clear exits at both ends.
2. **Primary anchor:** one bed group, sofa group, wet bench, production line, treatment station, desk, or other recognizable room-specific anchor. Orient to room entrance and a suitable wall. The use of the anchor determines supporting fixture orientation.
3. **Supporting arrangements:** place coordinated items together, e.g. seat behind desk, bedside stand beside bed, counter beside sink and range, cabinets at bench ends, tooling at a machine, controls at end of conveyor. Repeat functional modules only as one contiguous logical array.
4. **Secondary utility and optional decoration:** extra seating, storage, lights, records, plants, artwork, signage or localized story. No mandatory decoration or variety quotas. Allow curated sparse rooms, but do not use random furniture scatter to fill space.
5. **Audit and repair:** check all movement paths, room access, furniture reachability and interaction faces, rarity, placement constraints, adjacency, matching material collections, actual sprites, loot/encounters and seams; reject or repair a failed room. Do not change the floor geometry just to hit a furniture count. Retain intentional barriers and enemy pressure.

## 2. Rarity budgets

These starting caps are design targets for the next implementation, not measurements of vanilla distributions. A cap is an upper bound, not a spawn guarantee. Count related style variants together, so switching a globe or sculpture model cannot evade a budget. Reserve counts across the complete floor before splitting into 24×24 chunks. Preexisting fixed fixtures and placed furniture count toward their category cap; preserve special content even when it exceeds the cap and do not add more.

| Category | Room cap | Occupancy-unit cap | Floor / building rule |
|---|---:|---:|---|
| Globe | 0–1 | 1 per apartment or office suite | Optional; target only 10–20% of residential units |
| Decorative sculpture/bust (all styles) | 0–1 | 1 | 1 in shared small lobby, up to 3 across a landmark public gallery, never forced |
| Piano / arcade / exercise equipment | 0–1 of type outside dedicated rooms | 1 each | Dedicated recreation rooms can have a justified equipment bank |
| TV + media unit | 1 TV, one companion console | 1–2 depending on living room and bedrooms | Do not spawn them independently or turn all on |
| Planters (all styles) | 0–2 | 3 | Larger public landscaped spaces can use grouped planters |
| Bed, wardrobe, nightstand | 1 bed per planned single/double bedroom, 1 wardrobe group, 1–2 nightstands | Depends on count of bedrooms | Barracks, wards and crew bunks use explicit bed bays, not arbitrary duplicates |
| Refrigerator family | 1 ordinary refrigerator per kitchen | 1 household refrigerator; second only in designated pantry/utility | Restaurant/cold storage exceptions by capacity |
| Toilet, basin, shower | 1 each in private bath | Sum of planned bathrooms | Public washroom fixture bank permitted only with matching stalls |
| Counters, sectional components, conveyers | One planned arrangement; repeat connected segments | As justified by room functions | Connection masks, end caps and corners must match; not random repeated isolated blocks |
| Tables, seats, workbenches, lockers | Match number of real seats, work bays and storage demand | As justified | Chairs align to table/desk; lockers form changing-area banks; storage never the universal fallback |
| Rare instruments / containment pods | 1 per instrument room | 1 per dedicated experiment unless explicitly planned | Small blacksite floor: 1 mass spectrometer, centrifuge, radiography or dialysis station each; rare unique objects remain existing gameplay content |
| Factory specialized machines | One per workshop unless designed line | 1–2 per independent workcell | Large plants can have repeated cells; each serves a different step, aligned to material flow |
| Marine equipment | One per service bay | Per vessel or bay requirement | Winches and windlasses belong on relevant docking/rigging areas; no duplicate navigational console in ordinary storage |

Common storage target: crates/shelves/lockers are **not** a substitute for useful furniture. Avoid making them more than about 20–30% of occupied office/residential furnishings, except actual storage or distribution areas. Optional decorations are generally 0–2 per room and should use category-specific weighted probabilities. Do not add a globe because there are empty floor cells.

## 3. Building-wide furnishing profiles

| Profile | Priority / material family | Typical room density (occupied furniture tiles / usable floor) | Intentional low-density space |
|---|---|---|---|
| Luxury residential tower | Upholstery, coordinated oak/stone, domestic kitchens, beds and ensuites | 25–45% | Main corridors, atrium, elevator lobby |
| Blacksite research annex | Resin/stainless counters, clinical equipment, containment and monitoring | 25–45% | Sterile corridor, secure transfer space, containment clearances |
| Automobile manufacturing plant | Production conveyors, robotic assembly, fabrication, tool bays and quality control | 15–30% | Loading lanes, large equipment clearance |
| Industrial shipyard | Marine machinery, rigging, engine service, welding, dispatch and crew support | 15–35% indoors | Docks, paved yards, crane/vehicle paths |
| Executive survival shelter | Secure access plus coordinated residential bedroom, kitchen, pantry, lounge/meeting and clinic equipment | 30–45% | Emergency routes, guarded access, stair landings |
| Survivor camps | Improvised benches, bunks, repairs, mess, sanitation and aid | 20–35% | Tents, vehicle space and paths |
| Evacuation sites | Reception, temporary seating, triage, storage, checkpoint and field clinic | 15–35% | Queue lanes, vehicle staging and egress |

Density is a soft role-specific design target, never an instruction to randomly scatter furniture. In a large hall, assign work cells separated by clear aisles; count the room as a whole and evaluate each occupied work cell separately. Low density on a floor may be correct because it has large circulation areas. Deliberately distinct collections within the same building should share materials and a visual language without repeating arrangements.

## 4. Sprite rules

- 32×32 native sprites at the existing atlas resolution, with subtle variation, muted colors, dark contours, coherent top-down/raised-edge shading.
- Keep existing IDs, all indices, transparency, connections, mechanics and balance. Draw distinctive silhouettes for instruments rather than reusing computer monitors: transparent containment tanks, equipment dials, feedstock, controls, machine tooling, band saw, lathe, compressor, winch, engine, etc.
- Connected surfaces and sectionals need consistent edge/corner/end/center pieces and coherent orientation. Review the stitched arrangements as well as individual cells; sprite changes must not change move cost or item volume.
- Native sprites are draft artwork in UltiCa-compatible dimensions, not a promise of indistinguishable UltiCa style. Inspect in the actual tiles renderer before promotion.

## 5. Prototype review and scope gates

The three read-only simulations apply room classification, role-specific arrangement groups, room caps plus selected floor caps. Room classifications are inferred from existing terrain/furniture, not authoritative architectural tags. Existing locations retain their geometry, loot positions, terrain, lighting and monster placement records. Vehicle-bearing chunks and special gameplay furniture are held fixed. They do not yet enforce all proposed apartment or whole-building budgets across multiple floors. In particular the tower's per-apartment globe limit needs actual unit annotations in the next implementation.

The prototype's static path checks compare walkable four-neighbor connected components before/after; they do not assert a full engine movement or combat simulation, or guarantee clear routes after random enemy movement. Inspect actual rendered layouts at native resolution. The existing shipyard's separated, identical rectangular sheds and repeated ponds need a future architectural redesign rather than just more furniture. The shelter similarly needs explicit unit/room tags and more purposeful partitions; its current geometry constrains achievable density.

The three prototypes and previous tower/blacksite previews were approved as design direction. Reject any generated floor that fails static checks; preview representative variants before promotion. Then implement whole-building label and budget tracking, authored room-role overrides, wider coverage, visual checks per architectural variant and regression tests. Do not replace vanilla houses or modify global mapgen as part of this prototype.


## 6. Architectural variant policy

The building, not the chunk, chooses the variant. Keep all stairs/shafts,
special gameplay fixtures, unique encounter payloads and access routes
aligned across floors. A variant must differ in room subdivisions, corridor
routing, floor function or exterior envelope, not solely in furnishing
or rotation. A single mutually coherent plan may be preferable to an
unvalidated mixture of independent weighted chunks. Preserve existing
overmap rarity and footprints unless separately approved.

Provide distinctive initial anchors: tower residential suites and elevator
core; blacksite observation and containment; factory material flow and
assembly lines; shipyard dry docks and marine work cells; shelter secure
residential command and living quarters. Provide supporting spaces,
room-specific loot, lighting, localized storytelling, meaningful dangerous
encounters, and safe movement paths. Exterior service spaces should not
become gratuitous storage yards. No condition replacement system.

Benchmark first, then apply by pack. Record room density and connectivity
before/after; test the actual generated JSON and render with actual sprite
atlases. Do not imply an offline render verifies the engine, actual spawn
distribution, or gameplay. No C++ changes, engine rebuilds or CI builds.

## 7. Rollout implementation and verification

The approved rollout integrates the 48-ID atlas refinement (153 changed native
sprite cells), the deterministic role-based solver, existing 150 named room
types / 600 layouts / 15 collections, the complete-floor compiler, encounter
placement repair and limited themed additions, and special-scope variant
selection. Compatible multi-chunk weighted maps use a shared special-scope
parameter (same convention as the established Blacksite selector), retaining
their original weights. Explicit named building variants remain separate.
Construction recipe updates, fixed special furniture, existing vehicle
placements, stair and elevator positions, and all original encounter / loot
payload fields are retained. The three land vehicle spawn sites get service
edge furniture outside conservative swept vehicle clearance; open-water
vehicle sites retain their geometry. All 14 location-bearing packs have mapgen
changes. These generation tools are one-way offline compilers from the
pre-rollout snapshot, not idempotent runtime randomizers; do not rerun on the
compiled output unless intentionally making another pass.

The room-level caps and family budgets are implemented; the reference tower
has explicit four-unit suite bounds. Other layouts without authored unit labels
use conservative shared unit budgets. Fixed preexisting fixtures may exceed
new targets, and low-density rooms are not padded artificially. Not every
furniture sprite can rotate in the runtime tileset; arrangements respect
known connected pieces but actual sprite-facing behavior requires in-game
testing. Additional architectural work is recommended for the remaining
repeat-shell sites.

### Final offline audit

- 4,173 original overmap mapgen options resolved against the compiled result;
  2,462 terrain/furniture layouts changed, including targeted signature fixtures
  and interior-opening refinements.
- 699 floor options rendered from the actual JSON with real UltiCa and custom
  sprites. Counts include repeated fixed floors in special-scope variants.
- 699 stitched floor options preserve each preexisting walkable component;
  134 have multiple walkable components both before and after (including
  preexisting separate yard/roof/island areas).
- 377 aligned stair-pair checks; no unmatched stairs in these stitched checks.
  Existing tower/Blacksite regression: 55 floors, 48 stair pairs, 765 direct
  encounter records and 33 preserved payload manifests.
- 14,568 direct encounter records assessed; 1,792 additional records, no
  blocked direct records in the resolved row-map audit. Spawn chance/density
  and runtime evolution are not verified.
- All 200 custom furniture IDs occur in the resolved generated floors.
- 90 grouped location families have at least three options; 81 have at least
  three different wall/door/stair signatures. The other nine retain repeat
  shells or open vehicle-site layouts, so not all options are genuinely
  distinct architectural variants. See the variant audit for the exceptions.
- 34 compatible multi-OMT specials use shared variant selectors. Actual
  special parameter evaluation is not engine-tested.
- 168 mod JSON files checked by the structural validator; zero errors.
- Offline previews model terrain, furniture autotiling and sampled direct
  monster sprites. They omit real lighting, items, NPCs, vehicles, group
  rolls, fog and gameplay. Two vanilla terrain IDs (t_fence_barbed and
  t_canvas_roof) resolve as unknown in this renderer; no sampled direct
  monster sprites did. Benchmark previews were visually reviewed, not every
  image at native scale individually.

The overmap occurrence distributions were preserved. 75% discovery within
900 overmap tiles remains a runtime exploration/world-generation test target,
not an asserted result. No C++ edits, no engine rebuild and no CI build.

### Reproduce validation and review

From the repository root:

    python build-scripts/validate_immersion_fitout.py
    python build-scripts/validate_benchmark_architecture.py
    python build-scripts/validate_immersion_furniture.py
    python build-scripts/validate_immersion_data.py
    python build-scripts/render_immersion_fitout.py --output /path/to/previews

The standalone static validation compares to the pre-rollout revision
(local c11afa7 / published 0fb9e539). Results are stored in
build-scripts/immersion_fitout_validation.json and
build-scripts/immersion_variant_audit.json.

## Additive density, activity and vehicle pass

- Preserve the authored footprint, walls, doors, stairs, lighting, encounters,
  existing furniture and every existing loot/vehicle record. Never overwrite a
  scripted coordinate. A room's purpose controls its occupancy target; a
  workshop, bedroom and transit hall must not share a density quota.
- Add small functional clusters (work surface plus seat or tool fixture,
  reading/dining nook, clinical staging), not a uniform scatter. Keep
  circulation around work banks; leave three-tile cross aisles in large halls.
- Existing decorative/rare family budgets remain authoritative; the additive
  pass does not introduce globes, sculptures, TVs, pianos, plants or rare
  laboratory machines. Repeated seating and work surfaces remain role-limited.
- Use low-value, context-specific item clutter on usable surfaces, with
  probabilistic appearance and a room/floor cap. Do not increase special loot.
- Park ordinary vehicles only on ground-level, purpose-appropriate paved
  parking/service aprons; small craft only on suitable water. Use the actual
  vehicle prototype footprint with a conservative all-rotation clearance
  margin, including clearance from entries, existing furniture and spawns.
  Do not change existing vehicle rarity or add powerful custom vehicles.
- Compare every edited row map to the baseline, validate all original payloads,
  and render a sampled deterministic atlas comparison. Offline previews do not
  certify engine vehicle placement, lighting or item/spawn rolls.

### Density/parking regression checkpoint

The additive pass audits all 699 existing floor options across the 14 location
packs against the pre-pass development snapshot. The report records exact
changed mapgen chunks, furniture additions, clutter candidates and ordinary
vehicle candidates. New direct item placements have 30% nominal chance
(the actual loader scales this by item spawn rate); vehicle records use
25–38% nominal chances (small craft 24–30%) and heavily damaged, low-fuel
stock vehicles. Existing rare vehicle records are unchanged. The existing
vehicle engineering showcase receives service-side additions only after its
custom hull's conservative cardinal clearance check.

Run `python build-scripts/validate_immersion_density.py --base 18c60a0ea70bc8169e6c7efd0aa28bd7e136b77a --report density-validation.json`
from the published development checkout. The audit checks original terrain,
furniture and gameplay payloads, new placement IDs, walkability and all
cardinal vehicle hull clearances. `render_immersion_density.py` accepts the same
baseline and `--output` for sampled real-atlas comparisons. The vehicle preview
uses prototype part sprites, not engine visibility, damage or collision
rendering. No executable rebuild or runtime playtest is performed.

## Essential fixtures before decoration

For every real sleeping room (not a small closet), require a bed and storage.
Place a bed with nightstands when space allows, then relax the arrangement
rather than omitting the bed. Identify existing bath and kitchen fixtures
before consulting inherited blueprint labels: a new annex is not a living room.
Keep all protected loot, vehicles, monsters, access points and rare decorations.
A room that cannot accept an essential item must be reported, not filled with
unrelated pieces. Use a dedicated sleeping annex in large open house plans
when the enclosing walls and existing access permit.

Fit companion furniture around actual anchors: beds with nightstands, desks
with chairs, dining tables with seats, appliances with counters and benches
with tool boards. Try coordinated groups after these companions; use a bounded
room-specific occupancy cap and preserve an unoccupied aisle. Do not multiply
rare decorative pieces to reach a numerical quota.

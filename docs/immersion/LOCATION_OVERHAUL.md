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

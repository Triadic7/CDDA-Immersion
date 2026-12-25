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

# Immersion architecture 3.0 integration

This integration replaces candidate layouts at whole-building scale while retaining
overmap registration and the original direct gameplay records. It does not change
the C++ engine. Generate and review full floors before splitting into 24×24 mapgen
chunks; share vertical circulation coordinates across every floor. Do not treat
an automatically scored layout as a visual quality certification.

## Generation rules

- Establish a building-specific program and separate public, staff, service and
  restricted routes. Fit infrastructure before furnishing individual rooms.
- Compose furniture around activities, not scatter density: beds, seats, tables,
  storage, counters and clinical/industrial equipment have different footprints.
  Leave usable approach cells, and keep doors, stairs and vehicle hulls clear.
- Use coordinated materials, distinct room identities and meaningful changes
  between variants. Larger commercial spaces need organized activity islands,
  and airports need distinct service lanes and apron/runway markings.
- Add environmental details in contextual clusters: lighting, belongings, blood,
  graffiti, rubble and vegetation. Do not place solid debris in essential paths.
  Keep rare prototype rewards and vehicle probabilities intact; protected clinic,
  military and laboratory rewards should have corresponding contextual hazards.
- Keep faction camp construction scripts and scripted convoy events intact.
  These are not interchangeable with ordinary static mapgen.
- Use existing UltiCa artwork, including registered sprite segments for larger
  custom furniture. Segments are individual game tiles, not a single multi-tile
  object with shared destruction state.

## Coverage and verification

The 97-family inventory was reviewed. The selected integration contains 266
family/variant combinations, 695 floors and 3,604 mapgen chunks. Six construction
families and the convoy event are protected rather than overwritten; the refined
tower benchmark and the reference airport are included, but the other existing
tower/airport alternatives were not replaced with new benchmark architecture.
The original direct gameplay placement records are preserved independently of
coordinates (65,612 records in the selected audit); their positions can change
to fit the architecture. Terrain and furniture IDs, direct placement bounds,
286 stair pairs and 329 vehicle footprints were checked offline. Decoration and
fitout also use the original eligible locations' roles and reserved paths.

Run from the repository root:

    python build-scripts/validate_immersion_data.py
    python build-scripts/validate_immersion_furniture.py
    python build-scripts/validate_benchmark_architecture.py
    python .github/scripts/validate_immersion_audio.py

The architecture manifest pins selected actual mapgen geometry and payloads, and
checks sprite segment registration and stair alignment. Update it only after
reviewing intentional changes. Offline sprite previews do not simulate all
engine lighting, autotiling, randomized encounters or field effects. A successful
offline validation does not guarantee that every room is aesthetically polished
or that world generation weights meet a particular observed frequency.

The Windows integration workflow reuses cached native binaries when their build
inputs match, then runs engine integration tests and packages matching current
data, graphics and soundpack. Do not distribute a build before those tests and
package checks succeed.

### Windows integration follow-up

The initial native integration run found obsolete mapgen method members, deferred
furniture inheritance on segment IDs, and missing legacy Blacksite stair
positions. The follow-up removes obsolete members, resolves generated segment
inheritance directly against vanilla parents, declares the clearing behavior of
complete nested chunks, and restores the existing Blacksite stair connections.
The manifest now covers 292 aligned stairs. The original Windows test assertions
remain unchanged; package verification is still gated on a successful rerun.

The next native run passed all 118 all-mod assertions but detected connection
groups being loaded after the segment definitions. The segment definition file
is now ordered after the existing connection groups and base furniture. This
preserves connected furniture behavior as well as the fixed-orientation sprites.

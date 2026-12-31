# Immersion Camp Management 1.1 — opt-in preview

Enable **Immersion camp management (preview)** in Options → Tileset and examine the
bulletin board of your faction camp. F8 (configurable) opens the native board.
Existing camp ownership, resident assignment, missions, zone definitions,
construction activities, crafting requirements and saves remain authoritative.

## Architect and zone planner

- Choose a real construction category, group and stage from the searchable catalog.
- The right pane shows the loaded map using the active tileset's actual terrain
  and furniture sprites. Previously memorized tiles are dimmed; unknown tiles are
  not revealed. A symbol is used when no tile is available. This is a planning
  viewport, not the normal live world renderer: lighting, creature/vehicle sprites,
  animated tiles, tile offsets and exact connected sprite orientation are not
  guaranteed to match the game view. Visible residents are marked with dots.
- Left drag draws a single tile, line, rectangle perimeter or filled rectangle.
  The exact draft is previewed before confirmation. Right drag pans, wheel changes
  tile scale, Z+/Z- changes floor and Center on player returns to the avatar.
- Blue means a designatable tile, red means unknown, outside the loaded local
  camp area, vehicle-occupied or an existing enabled blueprint. Native prerequisite
  checks, skills, route finding and tools still determine whether work can occur.
  The scope includes registered camp expansions and the neighboring overmap tiles.
  Each drag is limited to a 576-tile bounding rectangle.
- The draft can be discarded, undone/redone once, or copied and pasted at a new
  anchor. Confirm converts the footprint to exact nonoverlapping horizontal runs
  of native construction zones. This does not build anything instantly; use Work
  to assign construction priority and put the required materials/tools in camp
  storage. Removal of a blueprint zone does not remove existing partial work.
- Native requirements are listed per construction stage and tile; labor and camp
  food estimates scale by the pending tile count. Food estimates are informational,
  not up-front food charges. Material availability and prerequisite stages can
  change when the worker begins.
- Zones shows all faction zones together, with stable colors by type, opacity,
  type filters and overlapping names on mouse hover. Click a zone to center on it.
  Regular zones can be enabled, renamed, removed or resized using a drawn
  rectangle. Quick brushes create camp storage, unsorted loot, books, tools and
  wood zones. Complex zone options, personal/vehicle zones and larger native
  designations remain in the native manager.

## Residents, Work and Schedule

Overview summarizes population, food and water, estimated food days at an
explicit 2,500 kcal/person/day, enabled blueprint zone tiles (including
completed tiles), resident activities and production orders. Residents shows
actual body-part HP and provides native inspection and assignment.

Work provides both individual priorities with setup hints and a scrollable
priority matrix. Priority 1 is highest, 5 lowest, 0 disabled. Bulk changes apply
to all residents. Native job discovery and activities perform the physical work.

Schedules retain the original all-day, daily shift (including overnight), and
pause modes. Hourly scheduling optionally uses Free / Work / Study slots,
with day/night presets and bulk editing. Schedules gate *new* autonomous work;
active jobs are not preempted, and emergency, food, sleep and explicit orders
retain native behavior. Idle-reading opt-in and explicit Study slots can start
one chapter of a skill book already carried in the NPC's top-level inventory
when native reading prerequisites and conservative needs checks pass. No books
are created, no automatic skill grants, no library fetching, and no off-screen
simulation. Job search is staggered by resident ID over ten minutes.

## Production

The known supported recipe list opens without a search, includes filtering,
cached results and a native requirements display. Refresh when recipes change.
Set a native one-off craft or recurring workbench order as before. Recurring
orders support batch counts, nearby stock targets or indefinite repeats,
completed-batch tracking and pausing future batches.

Each resident also has an eight-entry persistent queue at their chosen
workbench. Add, remove or move an entry upward. A completed batch-count order
advances on the next eligible search; stock/forever orders remain active until
stopped. Stopping stops future crafts, not an already-started craft. An unfinished
reserved craft blocks automatic advancement until the craft is finished or
the order explicitly replaced. Queueing is not a settlement-wide resource ledger.
The native craft component filters, requirements, time and route checks remain
authoritative. Only ordinary supported solid-result recipes without special
result effects or byproducts are eligible. No off-screen production.

## Known limitations and validation

- This is not an exact replica of another game's UI. No settlement alerts,
  Defense tab, sidebar changes or new off-screen simulation.
- Draft undo/redo is one-level and does not undo committed zone changes. Zone
  selection and planner camera are session-local. Full multi-floor brush
  designation, zone duplication, configurable zone palettes, minimum resource
  reserves and global cross-worker production scheduling are not implemented.
- Native pathfinding, tool/skill restrictions, workbench availability, resource
  protections and safety can prevent a task. The overlay does not guarantee that
  a blue tile can be built immediately. Native missions and the original board
  are still available.
- Offline geometry tests and C++ syntax checks do not substitute for Windows
  runtime testing. Verify drag/release, zoom, z-levels, zone saves and overlaps,
  NPC travel, interrupted work, queued crafting, item conservation, book learning,
  save/reload and fallback before promoting to default.

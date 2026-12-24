# Living World — first engine implementation

Status: implemented on development; compilation, runtime verification and performance profiling pending.
This is an incremental implementation of WORLD_SIMULATION.md and NPC_SCAVENGERS.md, not the complete future simulation.

## Activate
World Defaults / world option: Living world (Immersion), internal ID `IMM_LIVING_WORLD`.
Off by default until integration testing. Existing saves without the new master member have empty records.
Only new naturally spawned independent NPCs are enrolled; no extra NPC spawns are created. Debug-spawned NPCs are excluded.

## Simulation model
- Existing overmap NPC identity, position, faction and inventory are authoritative.
- A five-minute coarse scheduler processes at most 16 distinct due actors per slice, oldest due first.
- The planner searches at most 169 nearby OMTs in an already-loaded overmap. It uses surface roads, fields, forests, trails and an explicit whitelist of ordinary sites. No distant map loading or terrain generation.
- NPCs plan a trip, walk in cardinal OMT steps each 30 in-game minutes, scavenge for three hours, return and rest six hours. When no site is available, they may wander or rest.
- The player bubble and a five-OMT exclusion zone suspend abstract movement. Active NPCs use vanilla behavior. Known NPCs, companions, assigned missions, camp members, enemies, authored or protected NPCs are excluded; control is released when an NPC ceases to qualify.
- No new combat, food consumption, wounds, immigration, or dynamic factions are simulated. NPCs outside loaded overmaps pause, including after reloading a save; no forced disk loads.
- A maximum one-day deferred backlog prevents unlimited catch-up after a substantial time jump. Disabled mode does no work.

## Loot and regional summaries
A completed ordinary-site errand reserves the site exactly once. The first fresh, saved ground-floor generation within seven days may transfer one small eligible existing loose food/medical item stack to the NPC's real inventory, only if still eligible and off-screen, unowned, non-quest, and within carrying capacity. If any requirement fails, the claim closes without transfer.
No newly generated items, player stores, vehicle cargo, containers, prototype loot, or edits to previously generated ground floors. Packed food will normally be skipped rather than opening containers. Reservations are lazy; they do not provide off-screen inventory until fresh mapgen reconciles them.
Persist up to 256 actors, 2048 claims and 512 region summaries; no eviction or reuse of claimed sites once the ledger cap is reached. Regions track completed claims and actual item transfers, not fictitious population or supply.

## Persistence / integration
`overmapbuffer` owns the versioned `immersion_world` master-save member; initialization of old saves is empty and world clear resets state. Due queue is rebuilt from persisted actors. NPC data itself stays in normal overmap saves. The vanilla off-screen mover skips controlled actors. Mapgen reconciliation runs only on saved ground-floor generation.
Normal multi-file save semantics apply; atomic crash recovery across the NPC and map saves is not implemented.

## Test checklist
- Round-trip and reset regression in `tests/overmap_test.cpp`.
- World option disabled: compare vanilla NPC population, movement and generated loot.
- Enable, spawn over time, verify repeated travel and saved position after save/reload; ensure the local NPC is not duplicated.
- Test active/known NPC, companion mission, camp and quest protections.
- Test claims against fresh mapgen, partially generated maps, owned/mission loot, inventory capacity and expired claims.
- Benchmark one day, one week and one season of elapsed time at 0, 64 and 256 enrolled NPCs; measure turn time, memory and backlog.
- Verify release builds on Windows tiles and curses; no experimental wounds integration.
- Future: persistent migrating hordes, settlement resource accounting and community-scaled Long Siege should extend this scheduler and region records rather than make separate unbounded systems.

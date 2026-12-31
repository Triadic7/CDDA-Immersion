# Performance and verification gates

**Status: proposal, not implemented by this documentation.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. All proposed identifiers and numbers are design contracts subject to implementation and tests; do not use new JSON keys in playable mods until enabled by the engine.

## Requirements

No more active-map radius than vanilla, no full offscreen NPC/monster/item simulation. RGB disabled path should avoid new allocations and behave visually/gameplay exactly like current engine. Main loop only invokes bounded due work; no full-world scans, blocking loads, pathfinding for every person, or creating overmaps to simulate them. Abstract work scales with registered region/entity/event counts, not theoretical population or elapsed individual turns.

## Proposed budgets (targets, not measured results)

| Metric | Initial gate |
| --- | --- |
| Feature off normal turn time | within 2% median of baseline or measurement noise |
| RGB typical local map | <=10% median overhead vs same scene, p95 <=20% |
| RGB dense fire/strobe scene | <=20% median, p95 <=35%; optimize/disable if worse |
| Scheduler due work | aim <=2 ms median slice, <=8 ms p95 on reference Windows PC; max 32 due records/slice configurable |
| 30-day skip wall-clock | <=15% additional time over identical baseline workload near same sites |
| 365-day abstract catch-up | bounded per region, no per-turn/year loop; aim <=1s for 100-region synthetic fixture with no materialization |
| Simulation memory | benchmark 100/1k registered regions, target <=64 MB extra at 1k region stress fixture, excluding normal map caches |
| Siege active extra monsters | target 40, hard cap 80 after benchmark; configurable lower |
| Disk | incremental/checkpoint dirty regions only; no write every turn; record save-size delta |

Real hardware and actual baseline determine targets; record machine, compiler, options, world seed, loaded z-levels, tileset, NPC/monster counts, game time and timing variability. Compare same binary feature-off/on and upstream clean benchmark. Budget does not promise instant time skip; preserve pending events and catch up on demand prior to materialization. Cap batches and yield between, never skip logical resource/ownership outcomes nor conduct duplicate simulation. Coalesce deterministic quiet periods, aggregate repeated consumption, lazy progression, cached travel graph and spatial lookup. Prefer event thresholds over fixed time steps when no action. Async worker optional only if snapshot + deterministic command application and thread safety proven; initial implementation single-threaded bounded, no concurrency modifying map or NPCs. No arbitrary global timer during crafting; engine time only.

## Bench/test grid

- 0/10/100/1k settlements; 1/10/100 scavenger groups; 1/100 hordes, 100–1000 members each; deterministic synthetic workloads, no need to load individual entities.
- Compare 1 day/30 days/365 days by short ticks vs large skips; resource and counts equivalent within defined summary model. Sleep, crafting, reading and waiting; p50/p95/p99 turn/slice and total time, memory high water, save/load size/time, overmap/submap reads/generation counts, active count and queue backlog.
- RGB: neutral indoor, one flashlight, car rotating, red/blue lights, open door, exterior daylight, multiple z, burning hospital, many lit vehicles. Check existing bulk emitter strategy ([src/lightmap.cpp:453](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/lightmap.cpp#L453)) retained, cache invalidation count and draw calls.
- Attachments: 1m item-group rolls, profile-resolution once at load, inventory performance with many items; use existing item_* and melee tests.
- Long-run deterministic cross-boundary horde, actor/loot ledger conservation, save/reload, migration, default-off feature, all optional mods individually/mixed (No Hope and relevant packs), corrupted/unknown IDs and protected quest sites. Fail tests on loss/duplication, not just speed.
- Portable Windows workflow, no compiler errors, package launches, baseline game and existing mods load, feature-specific regression test. Benchmark summaries stored under docs/immersion/benchmarks later, with actual numbers and reproduction instructions. No claimed performance before measurement.

# Horde migration, settlements and Long Siege — first integration

Status: engine implementation on development, not yet verified by a successful build or runtime test. The previous design documents are longer-term requirements, not a claim that every proposal is delivered.

## Activation

Enable **Living world (Immersion)** in World Defaults. Three subordinate options default on but do nothing until the parent is enabled: persistent migrating hordes, dynamic settlements, population-scaled sieges. Horde migration and engine siege both require vanilla Wander Spawns. Engine siege is gated by all three subfeatures. With it enabled, the existing Long Siege JSON mod's two recurring checks are suppressed (and continue to be scheduled for compatibility when disabled). The engine mode works without that mod. No experimental wound mechanics or tileset assets are introduced.

## Migrating hordes

The existing overmap monster group is the only population owner. Existing abstract GROUP_ZOMBIE spawn budget or concrete zombie members (including their own evolution and injuries) migrate cardinally up to four submaps per scheduled hour. Only loaded regions are traversed. Deep water and non-zombie groups, nemesis and mission-bearing groups are excluded. Nearby group motion belongs to vanilla, with an explicit boundary handoff; distant node transfers preserve the existing group across loaded region borders. Local near-player border crossing remains constrained by vanilla's region routing. No independent horde population, hard-coded zombie generation, map generation, or fake casualties. Existing zombie group generation can contain pack sizes and cost multipliers, so abstract budgets are not exact individual counts until concrete materialization.

Local managed groups keep failed concrete placements, never replace those members with fresh rolls, and use the normal outdoor/passable/visibility rules. A raw group budget above 32 splits off the remaining budget into another real group; once converted, concrete members take precedence. At most 12 concrete members per group call, 40 successful placements per 150-second window, and a conservative 80-total-active-monster target measured at window start (not a global hard cap on vanilla static spawns). Existing normal group and mission/nemesis behavior is retained. No custom enemy group IDs or invented late-game monsters; composition remains vanilla and installed zombie mods.

## Settlements

Census every six game hours per loaded region: actual explicit assigned local camp NPCs, camp expansion footprint and fortification count; authored refugee hub centers; and independent NPCs whose real home is an ordinary previously visited shelter. Nearby actual independent NPCs may walk to a larger shelter and live/scavenge from it, up to 40 members as a soft recruitment limit. No synthetic population, automatic player recruitment, constructed buildings, generated supplies or fake trades. The census uses actual food at faction level as a readiness proxy, plus independent materialized scavenging counts. Regional noise from sound signals and community footprint influence smoothed activity; transient noise is bounded and cleared daily. Pressure is a proxy, not a physical inventory balance. Remote camp members located in another overmap may not count until present; unloaded regions pause and never demand disk I/O. Refugees are conservatively protected, with structure size contributing even before all scripted NPCs materialize.

## Long Siege

Each location has its own persisted desired threat, dispatched stock, cooldown, mobilization period and warning. A two-day mobilization window begins after an eligible census roll (initial grace 12 days, refugee 20). Demand = clamp((2 * residents + footprint) * (50 + activity) / 100, 5, 600). Only real nearby, eligible horde groups with enough remaining capacity are dispatched; no count is minted if none exists. A group's persisted siege tag prevents another simultaneous assignment. No attack cooldown is applied until an actual group commits. Normal camp cooldown 10 days, major assault 18 days, refugee 21 days. Hordes converge on the settlement or outside the refugee center. Warnings are local and appear only after actual dispatch. Dispatched counts represent past assigned stock, not the current live count.

Groups hold short of the destination while entirely offscreen; if the player approaches, vanilla becomes the active movement/combat authority. An overwhelming group physically at an independent shelter makes the residents attempt an actual walking evacuation (not deletion or teleport); unreachable routes are not forced. Player camps and authored hubs cannot be abstractly destroyed, and player property is never erased. In-bubble combat can cause normal losses. Abstract law, trade, physical construction, siege damage/food consumption, and precise post-battle casualty accounting are not implemented. No claim of a guaranteed attack or a 600-zombie fight.

## Scheduler / persistence

Uses the existing five-minute Living World update. One loaded overmap per round-robin slice, up to 128 group entries scanned, up to 16 eligible due groups updated. Group due time and siege target are serialized and included in group bin identity; master world state version 2 adds settlements and reads version 1 saves. Up to 512 settlement records; census visits at most 64 camps and 512 NPCs in one region, first census scans at most 4096 existing special placements. No distant disk loads/terrain generation; after reload regions resume as they load. No full historical simulation replay. Path selection is local greedy cardinal movement, not global long-range pathfinding; blocked/water routes can stall. Queues/cursors are rebuilt, not saved; pathological stacked buckets are bounded. The shared NPC scheduler remains capped at 16.

## Verification checklist

- Windows tiles build, test binary, and existing Living World save round-trip; test version 1 to version 2 migration, horde metadata, concrete precedence, scaling and settlement round-trip.
- Wilderness/city cross-border group population conservation, distinct serialized tags and cooldown, no forced generation, no movement with Wander Spawns off.
- Local spawn capacity: 1, 40, 80+ existing creatures; blocked/visible/outdoor placement, repeat after failed placement, raw budget split, concrete injury preservation.
- Small camp and a large industrial camp; equal population but different noise; cleared region with zero actual infected; independent settlement growth/evacuation; separate cooldowns; verify original mod checks suppressed only in engine mode.
- Sleep/long waits with dozens of loaded regions; benchmark CPU/memory; investigate stalls, missed site discovery, and log errors before enabling parent by default.

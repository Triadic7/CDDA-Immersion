# Immersion NPC simulation refactor – staged roadmap

Base: development 5fa12621ad692f8a87705a45d0cfb6572288bb47.
This is a working document, not a declaration of feature completion.

## Rules and acceptance gates

- One authoritative planner, native actions and validation, no parallel competing routine systems.
- Keep mission NPCs, followers, direct orders, combat, immediate danger and native activity/inventory semantics intact unless a tested replacement explicitly supersedes them.
- The reality bubble executes physical actions. Regional updates use bounded schedules and persistent records, without loading additional maps or simulating every offscreen tile.
- Persist stable IDs, timestamps, objective state and reservations; reconcile on load and bubble transitions.
- Each phase requires native regression and scenario runs; baseline against the same seed/configuration, including time and memory. Fix regressions before continuing.
- No development commit or release build before all gates pass.

## Phase 1: NPC decision engine and reliability

1. Record native baseline (blocked: full native checkout/build unavailable).
2. Typed persistent planner state (partial: goal/tier/outcome keys and native character variables).
3. Tiered utility ranking with deterministic ties (implemented in draft).
4. Native activity adapters (partial: existing adapters retained; success hooks for reading/cooking/repair).
5. Commitment, interruption and retry lifecycle (partial: bounded retries and explicit outcome; preemption policy tested only).
6. Reservation ownership and expiry (pending).
7. Event-driven bounded scheduling (pending).
8. Active/regional handoff and reconciliation (pending).
9. Inspector and native regressions (partial: debug readout, new native tests unrun).
10. Retire overlapping decisions after parity (pending).

Acceptance: native NPC safety regression; 6-hour and 24-hour shelter behavior; need response; danger interruption/resumption; resource absence; special NPCs/followers/hostiles; save/load; bubble transitions; deterministic multi-NPC stress and profiling. Do not equate a synthetic score replay with actual NPC behavior.

## Phase 1B: regional population and world options

1. Audit generation, world options, map coordinates and existing NPC density.
2. Separate initial population, settlement composition, and wanderer inflow.
3. Generate each population region once; persist identity, allocation and migration.
4. Distribute population by settlement and city capacity without extra map loads.
5. Add understandable world presets and independent population settings.
6. Correct submap/overmap tile range inconsistency, verify coordinate conversions.
7. Validate existing worlds, save migration, and protection against duplicate spawning.
8. Stress sparse, normal, crowded, and extreme configurations.
Acceptance: deterministic population accounting, no duplicate residents, reasonable encounter distribution and frame-time budgets.

## Phase 2: colony logistics and shared work

1. Shared inventories by stable zone/facility identity.
2. Count usable portions/charges, not item stacks.
3. Community demand and reserve forecasts.
4. Job board with priority, prerequisites and owner.
5. Atomic claim, release and expiry.
6. Skill/personality/availability-based assignment.
7. Native hauling and consumption with ownership checks.
8. Shortage-driven expeditions and relocation.
9. Relationship-based access, trust and knowledge sharing.
10. Native contention/conservation tests and profiling.
Acceptance: five or more residents sharing limited supplies, no duplicated items, no permanent reservation leaks, interruption/evacuation recovery.

## Phase 3: functional buildings and facilities

1. Facility schema using actual furniture/terrain, tools and storage.
2. Discovery and cached validity checks.
3. Shared kitchens and water supply.
4. Libraries and recreation.
5. Workshops and repair.
6. Medical storage and basic treatment.
7. Sleeping/common spaces.
8. Entrances, door security and observed defense state.
9. Threat response, evacuation and relocation; honest regional reports.
10. Native facility use, resource depletion, destruction and rebuilding tests.
Acceptance: physical requirements respected, recipes/resources consumed correctly, facilities remain usable under contention, no imaginary offscreen assets.

## Phase 4: community management UI

1. Read-only model derived from actual planner/community state.
2. Resident roster and status.
3. Need and reserve overview.
4. Shared job overview and priorities.
5. Zone/facility management.
6. Roles, relationships and restrictions.
7. Threats, knowledge and real regional activity.
8. Native menus, keyboard, right-click and theme integration.
9. Filters, persistence, accessibility and empty/error states.
10. UI regression and end-to-end scenario verification.
Acceptance: consistent with Immersion inventory/crafting, functional controls with native permissions, no omniscient remote knowledge, correct state after save/load.

## Current test evidence

- Standalone C++17 seeded policy replay (not engine): 100 synthetic residents x 30 days; 1,440,000 decisions, 1,423,845 selections, 356,296 blocked attempts, 16,155 decisions with no available task, 23,793 urgent contexts. Passed assertions; measured wall time approximately 1.67 s for this replay only.
- Native engine test compilation and execution: not run; workspace contains partial source snapshots, no complete build dependencies, direct Git checkout unavailable.
- Previous Windows radio build run 52853058963 failed in iuse.cpp: radio_on had an unnamed Character* parameter referenced by diagnostics. Local draft names parameter and guards null diagnostic access. Not yet compiled on Windows.
- No remote commit/build initiated.

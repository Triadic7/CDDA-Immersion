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

1. Record native baseline (validation branch build 52859405294; game compilation passed; regression compilation failed on Catch2 assertion; narrow fix committed on validation branch).
2. Typed persistent planner state (partial: goal/tier/outcome keys and native character variables).
3. Tiered utility ranking with deterministic ties (implemented in draft).
4. Native activity adapters (partial: existing adapters retained; success hooks for reading/cooking/repair).
5. Commitment, interruption and retry lifecycle (partial: bounded retries and explicit outcome; preemption policy tested only).
6. Reservation ownership and expiry (draft persistent NPC-held local facility leases; broader work reservations pending).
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

## Overlapping local development checkpoint

The phase-1 draft is committed only to `validation/npc-roadmap` as
`bfbacad8a85a6938c9f3524cc927ec2840790adf`. Remaining work below is local and
not included in that build. The validation-only workflow intentionally leaves
development untouched and skips release packaging.

| Area | Draft now implemented | Still needs completion |
|---|---|---|
| NPC decision engine | Urgent need and recovery wakeups, actual activity outcome hooks, persistent local claims and expiry, existing combat/mission priority retained | Native continuous turn simulation, full handoff and preemption verification, timing and parity |
| Regional population | Separate density, initial shelter grouping with actual home assignment, wanderer limit, saved one-time city records; loaded-only candidate sites and OMT population accounting | Native population tests, large-world migration stress, world preset usability and authored site exclusions |
| Logistics | Finite shortage slots, role/personality/availability matching, exclusive persisted expedition claims, shared storage observations and multiple-pile native transfer selection, coalesced census refresh | Native contention/conservation tests, broader work types, forecast and persistent stable zone identities |
| Facilities | Local seat/workstation/bed claims, kitchen/workbench approach, native recipe/tools checks; observed actual kitchen, storage, library, water, medical, seating, bed and door state | Complete native shared kitchen/water/medical/library use, destruction and evacuation tests |
| Community UI | Trusted profile Community tab with reserves, roster filter, jobs, known security and facility state; camp Logistics tab with bounded zone scans and links to existing zone, work and production controls | Standalone management window, full priority integration, accessibility/keyboard/right-click and UI playtesting |

New options default to normal initial city density (2), two initial residents
per eligible shelter and a roaming survivor limit of 18. Existing worlds
without seed records can initialize cities on first eligible visit; changing
density does not replace previously seeded residents. The original random NPC
arrival rate remains independent. The five-actor native sampled dispatcher test
is not equivalent to simulating continuous physiology for six in-game hours.

## Current test evidence

- Standalone C++17 decision replay (not engine): 100 synthetic residents x 30 days; 1,440,000 decisions, 1,423,845 selections, 356,296 blocked attempts, 16,155 decisions with no available task, 23,793 urgent contexts. Passed assertions.
- Standalone population/logistics replay (not engine): 5,000 synthetic city cases, 30,410 initial resident allocations, 247,498 resident decisions, 131,138 assigned jobs. Determinism, quotas, unique resident IDs, role tie-breaking, unavailable worker exclusion, facility classification and lease expiry checked. Passed assertions.
- Native validation run 52859405294 has passed JSON/structure, soundpack coverage and game/companion tools compilation; test executable compilation failed on an unparenthesized Catch2 disjunction in the earlier radio regression. Fixed without weakening the assertion in validation commit `dfcbb67073e48e3869413ca948f0bf0382e9e967`. Regression execution still pending.
- Previous Windows radio run 52853058963 failed in iuse.cpp due to an unnamed Character* parameter. Patch compiled successfully in the validation game build.
- Later draft native source/tests have not been compiled. No development commit or release build initiated.

The follow-up validation run 52864569540 has compiled the game and is compiling native regression tests. The new expedition save test checks rejection of duplicate destinations, duplicate owners and unknown actors; it has not yet run natively. The later local patch has not been published to development or to the validation branch.

## Continuing implementation (post-radio build repairs)

- City presets (Barren, Sparse, Normal, Crowded, Dense, Custom) select effective
  independent defaults. Partial city allocations now persist target, credited
  residents, used shelters and next retry, so a departing survivor cannot
  create a second initial allocation. Complete records remain backward compatible.
- The work board alternates depleted water and food assignments, uses measured
  native skills in addition to professions and motivation, and derives a
  conservative six-hour reserve projection from two comparable observations.
  This is an advisory net-stock trend, not predicted physiological consumption.
- Local water sourcing uses the native map liquid source API and actual
  owned empty containers. Only clean, infinite native sources qualify; finite
  liquid items still use native transfers. No water is created by a sink label.
- The trusted community profile now has a focused management dashboard,
  session-persistent search/availability/assignment filters and reserve forecasts.
  Camp work and production controls retain their native permissions.
- Added native save-migration, competing-need and forecasting assertions,
  six-hour local body-update/turn-dispatch scenario, and randomized skill
  policy cases. Native tests still require compilation and execution.
- Radio test fixture repaired in development c0fe049 and validation 28912ec;
  both independent builds were running when this work was carried out.

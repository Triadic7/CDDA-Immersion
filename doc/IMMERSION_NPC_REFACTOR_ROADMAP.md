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

## Current validation and continued local work

- Phase-1 native validation run 52871749874 succeeded.
- Windows development radio-repair run 52871851558 succeeded; it does not
  include the roadmap overhaul.
- Roadmap validation commit 6a741fb3853a3b567fa1c166aced9c56d830ab49
  includes the population, logistics, facilities and dashboard work.
  Validation run 52876344392 is compiling the engine. Its native regression
  results are not yet known.
- Follow-up local changes record urgent/recovery transitions before native
  dispatch, exclude other camps and authored special sites from initial housing,
  and release storage claims immediately when access, insertion or routing
  fails. The continuous local NPC scenario now covers 24 hours with a six-hour
  movement checkpoint. These follow-up changes are not yet compiled.
- Updated standalone replay: 5,000 city cases, 30,410 allocations, 245,986
  resident decisions, 130,588 assigned jobs. Assertions passed. Standalone
  outcomes are not native gameplay evidence.
- Still required: native regression of the new draft, multi-day multi-resident
  competition/bubble transitions, facility destruction and evacuation, remaining
  broader native work types and direct management UI playtesting. Development
  integration remains gated on acceptance, not just compilation.

## Outstanding acceptance checklist — continuing implementation

Legend: draft = code is present but not native-verified; open = additional
implementation or verification required. Subsystem-wide completion is not
inferred from a standalone replay.

### Phase 1 — NPC decision reliability
- [ ] Event-driven scheduling: urgent/recovery wakeups and community refresh
  coalescing are drafted; evaluate remaining periodic polling and full game cost.
- [ ] Recovery: bounded interrupted-goal preference and fresh native
  feasibility checks drafted; test interruptions during actual activities.
- [ ] Reality-bubble handoff: release regional claims and reschedule both
  edges with actual NPC position; test persisted expedition handoff.
- [ ] Legacy decision retirement: compare native combat, mission, follower,
  hostile and routine behavior; no deletion before measured parity.
- [ ] Real companion / mission / friendly / hostile test matrix.
- [ ] 24-hour physiology and multi-day native simulations. A local native
  scenario is not a complete game-loop simulation.

### Phase 1B — Regional population
- [ ] Native generated-city allocation test drafted. Verify actual spawning
  and encounter density across several seeds; current source fixture tests quotas.
- [ ] Existing-world migration and retry/duplicate prevention native validation.
- [ ] Crowded/dense stress: policy tested; game-world stress still needed.
- [ ] Measure large-population native turn time and memory.
- [ ] Initial group shelters now persist home and shared membership for
  actual co-spawned residents; no relationship affinity is granted by this.

### Phase 2 — Community logistics
- [ ] Stable shared storage persisted by absolute tile, capped to twelve sites
  per independent shelter. Register only actual tagged storage after a native
  deposit; validate physical access each use. Explicit area/zone editing remains.
- [ ] Voluntary per-resident resource priorities saved in character variables.
  Permission: player ally or trusted, unassigned independent survivor, never
  a hostile/protected NPC. Native orders and survival remain authoritative.
- [ ] Native shared ingredient retrieval, bounded stack transfers and observed
  treatment reports drafted. Additional hauling jobs and complete work board
  coverage remain open.
- [ ] Transport between facilities: current stock transfers and local recipes
  are physical; explicit multi-facility hauling requests remain open.
- [ ] Competition and resource conservation: 100,000 standalone quantity
  transfer cases passed; native contention, save and bubble transitions unverified.

### Phase 3 — Functional facilities
- [ ] Shared kitchen: learned recipes may request real missing components
  from accessible community storage, then use native crafting. Verify native
  recipe costs, ownership and output allocation.
- [ ] Library: shared skill and leisure book borrowing, completed-book return.
  Test multiple borrowers and interrupted reading.
- [ ] Workshop and medical: existing repair and treatment adapters, physical
  shared reserves, completed-treatment radio event and adjacent patient guard.
  Bounded simple repair-tool loans/return are now drafted; medical staging and full treatment tests remain open.
- [ ] Facility destruction, depletion, rebuilding: physical validity checked
  at use; no complete native scenarios yet.
- [ ] Security: use actual observed all-inside roster before shared locking;
  native unlockability still required. Siege evacuation coordination remains
  to be verified under threat and bubble transitions.
- [ ] Native multi-user facility contention and evacuation scenarios.

### Phase 4 — Management UI
- [ ] Resident priority editor and right-click work popup implemented; native
  visual and permission testing open.
- [ ] Relationship and permission management: read-only relationship history,
  native trust-gated work suggestions. More management tools remain open.
- [ ] Persistent storage count and observed facilities in dashboard; direct
  zone/facility editor remains open.
- [ ] Existing native keyboard actions and shared inventory/crafting accent
  scope retained. Full keyboard navigation, UI Studio layout and visual QA open.
- [ ] In-game usability test, including empty states and input conflicts.

### Integration
- [ ] Multi-day survival, shortages, hostility, siege, evacuation scenarios.
- [ ] Real Survivor Network reports: completed native medical treatment added
  to previous cooking, reading, repair, security and shortage observations.
  Verify delivery and deduplication in the real powered receiver.
- [ ] Native regressions and performance benchmark for exact final commit.
- [ ] Fix any failures; merge only after all gates pass.
- [ ] Development Windows x64 release build and artifact verification.

The follow-up source draft is deliberately separated from the earlier
validation run 52876344392. At the time of this checkpoint the earlier run
was still compiling game/companion tools. The new code has not passed native
compilation or tests. No development ref was changed. Standalone replay
numbers must not be represented as NPC gameplay outcomes.

### Follow-up source work (local, awaiting next validation slot)

- Added native companion rule toggles using the existing permission system;
  work suggestions remain restricted to allies and trusted eligible residents.
  Independent storage sites can be designated/removed on empty, visible,
  safe indoor tiles; native camp zones open through native management.
  Removed storage locations are persisted as exclusions to prevent immediate
  automatic re-registration.
- Avoid repeated planner attempts and expensive inventory scans on idle turns.
  An urgent water/food threshold can wake a resident before normal scheduling.
- Local shortage relocation uses independent personal-shortage age, a bounded
  search over loaded overmap terrain and actual movement; protected authored
  identities are excluded. A departure is recorded only after movement away
  from the previous location. Persistent destinations survive bubble handoff.
- Added native identity/permission coverage, real stock contention fixture
  (two actors sharing a finite physical stack), and an opt-in two-day
  five-resident body/turn/movement dispatch test. A validation-only CI step
  explicitly runs the long test with a bounded timeout; no claims of full
  game-loop, siege or reality-bubble simulation from these fixtures.
- Local replay passed: 1,440,000 synthetic decisions; 5,000 synthetic city
  quota allocations; 245,986 ordinary work-board decisions; 100 dense
  512-member work boards (38,198 assignments); 100,000 simulated transfer
  trials. New shortage-departure event save, duplicate suppression and
  relocation policy boundary assertions passed. Dense policy timing was
  approximately 0.137 seconds for the 100 boards, NOT native frame time.
- Outstanding native gates remain unchecked. No new validation run has
  been pushed for this follow-up while an existing run is still queued.

### Recovery and categorized logistics follow-up (next validation checkpoint)

- Task cooldowns now start on confirmed completion, not activity start. Short
  retry deadlines apply to interrupted/unconfirmed jobs, and a separate bounded
  saved resume intent survives unrelated completed actions. Reaching a
  facility records arrival rather than falsely recording work completion.
- Community work assignment changes wake the local planner and stock search
  once without erasing native activity or retry gates. A small continuity bonus
  avoids pointless reassignment when scores are similar; explicit priorities
  override it. Partial census invalidates the actionable roster.
- Facility and storage claims are indexed once per decision instead of
  rescanning every NPC for every candidate square. Removed the unconditional
  128-actor cutoff that made valid storage unusable in crowded bubbles.
- Storage tiles support general, kitchen, water, medical, workshop, materials
  and library categories. Existing saves without categories remain general.
  Category changes/removals use an explicit native menu and reject nonempty,
  unsafe or unauthorized tiles. Deposits prefer compatible designated storage
  and fall back to an eligible general pile; all existing item protections and
  native placement/handling checks remain.
- An optional bounded sorting job lets organized or assigned survivors
  retrieve shared food, water, medicine or materials from general storage
  for a compatible observed facility storage tile. It requires real personal
  reserves, respects existing work priority, does not fabricate inventory,
  and uses physical pickup and deposit separately. If conditions change,
  cargo remains in the actor's actual inventory. Book and tool returns
  are evaluated per item rather than from any finished loan in the pack.
- Extended standalone policy tests for retry/completion/arrival deadlines,
  resume precedence, reassignment, category preferences, and invalid categories.
  Drafted native lifecycle, categorized save migration, and two-consumer
  charge conservation through actual delivery to a kitchen storage tile.
- Native build and test gates remain open for this follow-up. Full colony
  logistics, functional facility rebuilding, population stress, UI usability,
  and integrated siege/radio testing must not be marked complete yet.

### Follow-up: native facility restoration, medical care and navigation

- Independent residents retain fatigue away from home, search nearby safe indoor
  sleep spots, and no longer reset fatigue on an unsafe sleep attempt. Native
  followers, mission logic and ordinary combat remain authoritative.
- Voluntary local medical assistance uses native patient assessment and first
  aid, prioritizing bleeding and infection, with per-patient claims and
  revocable permission through the community roster. It does not create
  medical supplies. Danger, urgent needs, separation and loss of permission
  interrupt treatment; the radio event is recorded only after native treatment.
- Community censuses remember at most 32 previously observed simple furniture
  locations per settlement. Empty, unchanged observed floors are candidates for
  restoration, excluding changed terrain, other objects, occupied squares,
  unsafe locations and not-yet-observed sites. Native construction recipes,
  skills, owned components, unpowered tools and partial-construction activities
  provide physical costs and persistent progress; no new background map loads.
  A completion event requires actual resulting furniture. Powered projects,
  complex infrastructure/doors, automated material reservations for each exact
  recipe, and rebuilding without a supported native recipe remain out of scope.
- Ctrl+Tab and Ctrl+Shift+Tab cycle available profile pages in configured order.
  Shared theme, native hotkeys and classic fallback remain unchanged.
- Added save-data fixture validation, care permission and priority tests,
  plus standalone triage, rebuild classification and event encoding assertions.
- Local standalone replay: 1,440,000 synthetic decisions, 5,000 city cases,
  100 groups of 512, 100,000 quantity transfers; all assertions passed.
  These are policy replays, not evidence of full-day native NPC behavior.
- Native compilation and integrated tests remain pending for this checkpoint,
  as do hands-on UI testing, actual reconstruction and treatment outcomes,
  generated city profiling and end-to-end siege/evacuation/radio validation.

### Follow-up: construction supply and community coordination

- Residents with food/water reserves and reasonable carried loads evaluate up
  to four actionable observed damaged fixtures per local storage decision. They
  choose a supported native furniture recipe only when skills, carried tools,
  qualities, and combined owned/visible shared supplies can satisfy its
  deduplicated requirements. At most 128 shared-stock items are examined; no
  additional maps are loaded.
- The resident retrieves physical missing components through the same
  capacity-checked, ownership-aware shared storage adapter. Charge stacks
  are limited to four and the exact outstanding deficit. Duplicate
  requirements are counted cumulatively. Nothing is created by the request.
  A real pickup wakes the decision planner. Native construction performs the
  final recipe validation, payment, timing, partial progress, and result.
- A bounded ten-minute per-fixture supply claim prevents competing builders
  selecting the same site; real collection renews it. A finished/invalid
  project, inaccessible stock, danger, urgent personal need, changed
  affiliation, opt-out, or bubble handoff releases or invalidates the claim.
  The roster shows this work. Stock quantities are not locked remotely;
  competing projects recompute visible availability and native pickup decides
  actual ownership and conservation. No additional background simulation.
- Mutual native hostility now disallows voluntary medical aid and triggers
  local shared-community affiliation reassessment when the hostile member is
  actually observed. Existing individual permissions/native follower rules
  remain intact.
- Standalone tests include 100,000 competing-builder demand/quantity cases.
  Native permission/lease lifecycle checks are added to the existing
  five-resident scenario. Full native construction material collection and
  end-to-end rebuild outcomes remain unverified; the actual-game gates,
  population profiling, legacy parity and siege/radio integration remain open.

### Follow-up: regional population retry accounting

- Reconcile a partially seeded city's historical credit with the actual live
  regional count on every eligible retry. Immigration can satisfy remaining
  demand; deaths/departures cannot erase historical seed credit. A saturated
  city completes without scanning candidate shelters. This remains a bounded
  conservative count rather than maintaining an identity ledger for every
  person who ever lived in a city.
- Added 100,000 deterministic synthetic migration/retry cases (ten passes each)
  testing monotonic credit and allocation caps. Expanded the opt-in native
  generated-city candidate scenario to assess crowded and dense presets
  independently, preserve the original saved scheduler state, and collect wall
  time. The test exercises the real generated overmap allocation function,
  not the full spawn/turn loop or a native memory benchmark.

### Follow-up: physical security and evacuation handoff

- Closed mechanical thresholds are impassable by design, not occupied. NPC
  security uses actual creature occupancy, native close/unlock actions and the
  existing correct-side lock helper. Residents can seek and approach visible
  exterior entrances using the existing facility lease and safe path adapter.
  A lock is skipped when damaged, obstructed, occupied, not reversibly
  unlockable, or the resident roster cannot be accounted for indoors. Closing
  will not deliberately shut the door on an observed approaching survivor.
- A newly observed regional shelter alert wakes the personal decision planner
  and prioritizes security without overriding native emergencies or urgent
  needs. The census counts only observed compatible exterior thresholds:
  closed and intact contributes two, locked and intact five, damage reduces
  the contribution. No inferred offscreen door construction.
- Overwhelming concrete hordes select a stable escape target through a bounded
  cardinal search of already-loaded overmap terrain, preferring a plausible
  shelter and rejecting water, threatened sites, additional overmap loading,
  and destinations closer to the observed threat. If no viable escape is
  known, no destination is fabricated. A rally location is not a new shelter.
- Local and regional arrivals revalidate the destination; physical departure,
  not intention, removes the former affiliation and records the radio event.
  Interrupted routes preserve pending destinations; in-transit survivors are
  not counted as residents of a new home. Local survivors try to reach and
  unlock visible compatible exits via native movement when blocked.
- Standalone replay passed 64 lock-predicate combinations, 100,000 randomized
  evacuation/defense cases, and the existing 1,440,000 synthetic brain
  decisions and community policy checks. Added native closed-door and saved
  evacuation-intent assertions. The current checkpoint has not been compiled
  in the native engine locally. Full actual-game multi-NPC security, horde
  evacuation, rally-to-shelter behavior, bubble handoff, radio delivery,
  long-run performance, and player-facing UI remain acceptance gates.

### Validation repair: native shared-stock contention

- Run 52882270552 compiled the Windows game and regression executable, but
  failed the same shared-stock scenario in the core (58/59 cases passed)
  and all-mod (62/63 cases passed) suites. Its fallback food identifier was
  empty because none of the candidates met the charge-counted-food filter;
  constructing that invalid ID emitted the recipe lookup debug error.
- The native scenario now selects a valid edible, carryable item and uses its
  actual representation: a charge stack or independent solid food items.
  Both survivors must withdraw real portions, acquire ownership, and preserve
  total quantities. The later pantry-delivery phase accounts explicitly for
  any additional fixture supplies and still requires an actual categorized
  deposit without changing the original pile.
- Voluntary storage returns no longer override urgent hunger or thirst merely
  because the actor is heavily loaded. The native safe/capacity/insertion
  checks are retained.
- The corrected native scenario requires CI verification; standalone policy
  replays alone cannot certify the physical inventory transfers.

### Consolidation checkpoint: one local voluntary dispatcher

Source audit: native `npc::move` previously invoked evacuation, patient waiting,
social interaction, the planner, periodic stockpile routines, and then native
scavenging in overlapping branches. The ranked storage adapter could invoke the
same routine a second time. The planner and turn observer both tracked urgent
thresholds. Stock retrieval could start a second autonomous reading activity;
a changed community need could rewrite the shared shortage independently;
native scavenging could scan the same failed search twice in one dispatch.

- Local discretionary entry points now converge on `npc::immersion_dispatch`.
  Its pure arbitration policy protects native orders, existing activities,
  immediate safety, evacuation and ongoing objective/facility commitments.
  Camp orders and explicitly configured camp study remain native managed work.
  With autonomy disabled, the existing Living World-only mode retains its
  legacy stock and social adapters.
- Urgent logistics and shelter alerts have priority over socializing or fresh
  leisure. Each voluntary dispatch attempts the ranked planner and the physical
  stockpile adapter at most once; the same budget is passed into ranked storage.
  Patient waiting remains a real treatment continuation. No raw activity or
  item pointer is serialized. Native movement/action outcomes remain decisive.
- The turn observer is the single source of urgency transitions for independent
  survivors; it wakes the planner and eligible stock retrieval, clears stale
  failed search cache, and retains task-specific cooldowns. Interrupted
  objectives cannot overwrite a real urgent wake with a global cooldown.
- Native independent scavenging uses a bounded 10-second urgent / 30-second
  ordinary retry gate, refreshed by actual need/assignment changes, exploration
  arrival and bubble load. A changed requested resource invalidates the native
  searched-tile cache. Neither vanilla actors nor the autonomy-disabled mode
  are throttled by this gate.
- Shared stock retrieval and objective ranking use the same shortage policy,
  including community demand; loaned books feed ranked study instead of
  starting an overlapping legacy reading activity. Real storage and gift
  transfers publish immediate objective outcomes without overwriting a live
  commitment. Debug UI identifies the last voluntary dispatch stage.
- Tests: exhaustive 512 dispatch-context combinations, duplicate attempt
  budget, urgent interruption wake and native immediate outcome assertions.
  The native shared-stock contention and categorized delivery scenario now
  enters the actual unified dispatcher and checks the selected logistics
  stage, ownership and quantity conservation. Standalone 1,440,000-decision
  replay and all existing community policy replays passed.
- No new NPC features, regional map loading, global offscreen ticking, or
  blanket deletion of native combat, treatment, needs, camp, follower, mission,
  pickup or long-term travel code. Regional scheduling remains authoritative
  outside the bubble; full native decision parity, all-world multi-day
  simulations, profiling and final retirement of legacy fallback paths are
  still acceptance gates. Do not mark the entire refactor complete on policy
  tests alone.

### Consolidation checkpoint: objective lifecycle and authority handoff

- Native activity disappearance used to report success from the activity loop
  even without a real action result. The loop now reports unconfirmed; only
  the existing native adapters' completion evidence converts interrupted or
  unconfirmed work into success. Immediate successful transfers clear a
  matching interrupted ticket without overriding a committed facility job.
- One helper resolves the underlying objective of a facility approach or
  recently arrived worker, rather than treating travel as task completion.
  Interrupted facility arrivals release their physical claims and become
  eligible for normal ranked retry. Pending leases also clear on emergency,
  orders, disabling autonomy, and expiry.
- Interrupted/unconfirmed objectives retain a short, same-OMT resume ticket
  (15 minutes), not the mutable native activity or an item/fixture pointer.
  Each retry must pass the normal priority, cooldown, safety and native
  feasibility checks. Repeated unload/load without a new task does not
  extend the ticket. Expired, displaced or malformed tickets are discarded.
- Unload releases local activity state before notifying the regional scheduler.
  Entering the bubble releases only a matching regional destination still
  owned by that route, never a replacement native/player destination.
  Actual regional movement invalidates local work tickets; regional expeditions
  and evacuation remain the existing scheduler's responsibility.
- Eligible settled independent NPCs no longer start unrelated vanilla
  migrations from a saved home merely because the local planner is cooling
  down. When native independent travel reaches a valid local home indoors,
  it returns to ordinary resident autonomy instead of silently assigning a
  permanent guard mission. Homeless travel, player-directed navigation,
  guards, camps and authored NPCs retain native logic.
- Added native regression assertions for pending facility interruption,
  lease release, unconfirmed versus confirmed completion, nonrenewing
  retry tickets, site displacement and expiry, and immediate completion.
  Standalone lifecycle replay exercised 3,628,192 evidence/deadline/site
  checks; the 512 dispatch combinations, 1,440,000-decision replay and
  community policy regressions also passed.
- Native Windows compile, native lifecycle scenario execution, full
  multi-day game-loop simulation, save/load behavior in a running world and
  performance profiling remain required. No additional offscreen ticks or
  map loading, no wholesale removal of vanilla actions, no new features.

### Windows validation repair: read-only relationship lookup

Run 52891092830 stopped during compilation with MSVC C2664 in community care:
const relationship ledgers were passed to a mutable-only contact lookup. Added
a const overload preserving the same ID matching and missing-contact behavior;
mutable lookup and relationship updates are unchanged. The native Humanity
regression now checks const and mutable lookup identity, affinity and missing
contacts. Windows compilation and regression execution remain validation gates.

### Windows validation repair: passive food processing and logistics

Run 52897434791 compiled the native game and test binary; 60/61 core and
64/65 all-mod tests passed. The remaining shared-stock scenario could not
withdraw or deliver real food. Source audit identified an important mismatch:
native item construction sets active for temperature/rot processing of food
and drinks; logistics treated all active items as dangerous or unavailable.
A shared supply eligibility helper distinguishes passive food processing
from timed, triggered, powered, or otherwise active equipment. It is used
by carried reserves, physical storage retrieval/deposit/sorting, regional
stock census, resource scavenging, social gifts and owned water purification
inputs. Native edibility, ownership, capacity, and item insertion/removal
checks remain in place. No item is deactivated or fabricated to satisfy a
test. Added native checks for passive water processing, timed-item rejection,
and real carried reserve accounting, retaining the original transfer and
conservation assertions. Full Windows validation remains required.

### Critical infrastructure: community census and work continuity

- The allocation policy now reserves finite shortage slots for valid in-flight
  matching work from the prior observed board. An unavailable resident with
  unrelated work (or a disabled priority) cannot claim a slot. Resolved
  shortages release their assignments without forcibly cancelling native work.
- Only actual community members receive community work slots. An absent,
  incomplete, evacuated or stale board does not issue blanket community work.
  Partial census invalidation wakes affected local planning without starting
  additional offscreen simulation.
- Shared inventory is counted once per observed tile; private carried and
  individually tagged stock contribute only their owner's bounded personal
  allowance to demand and shortage reporting. Physical member totals remain
  separate from planning credits. Readiness, radio shortage observations,
  forecasts and the community UI now use the appropriate credited reserves.
  Forecasts compare identical resident identities, not merely equal headcounts.
- Standalone replay: 10,000 repeated busy-worker census cycles, private reserve
  credit assertions, 100 dense 512-person groups and existing population,
  security, transfer, construction and brain policy suites passed. Added
  matching Catch2 regression assertions for Windows validation.
- Still required: native multi-NPC activity/stockpile census integration,
  competing shared storage dietary access, reality-bubble/save-load
  verification, generated-city performance and the in-game interface.
  This is an infrastructure checkpoint, not completion of the overhaul.

### Critical infrastructure: bounded community work authority

- A complete physical census publishes a resource request with the member's
  community home and a six-hour expiry (the existing census interval).
  The native NPC value store persists the request; old saves containing
  only the old job number do not authorize work. No new save format.
- A local NPC needs both a live ticket and a matching current physical
  board entry. A regional NPC controlled by the existing scheduler may
  use its live ticket only to influence destination selection. No new
  regional ticks, fabricated loot, facility reservations or map loading.
  No new tickets are issued by incomplete censuses.
- Wrong home, disabled priority, expiry, hostile/mission status, evacuation
  and siege block a request. Leaving membership or finishing/failing a regional
  visit clears the ticket. Safety remains native; a cleared ticket is not an
  instruction to interrupt an unrelated native activity.
- Local task outcomes and local-only member bubble handoffs now request the
  existing coalesced census. Arrival at a facility or completion of unrelated
  recreation does not prove that supplies were obtained. A renewed ticket
  wakes a previously expired worker but does not reset per-task cooldowns.
- Added Catch2 lifecycle assertions for legacy values, expiry, clock rollback,
  disabled priority, changed home, dirty observation signaling and clearing.
  Standalone replay passed 696,960 request-eligibility/expiry combinations
  across 30 days plus prior continuity and decision suites.
- Pending native validation: actual save/load and authority-transition
  scenarios with several competing NPCs, route selection from a real
  generated city and real stockpile access. Regional requests are not a
  full offscreen logistics simulator; this is a conservative foundation.

### Critical infrastructure: physical procurement and delivery

- Personal withdrawal and community procurement are separate decisions. An
  assigned resource shortage cannot be fulfilled by withdrawing the same
  community's existing stock simply to deposit it again. Personal essentials,
  native medical care, recipe ingredients, construction materials and loans
  retain independent eligibility checks.
- A valid supply assignment gives an eligible independent NPC a restricted,
  bounded native search for the requested resource before discretionary work.
  Native fetch continuation reserves the prior work slot only if the selected
  item still matches that job. Real surplus prompts the existing local
  delivery adapter; no new regional ticks or unloaded-map searches.
- Independent NPCs acquire the exact selected map/vehicle item by inserting
  it into native inventory before removing the original. Revalidate ownership,
  activity, access, capacity, visibility, safety and urgent needs; a failure
  leaves the original in place. Native non-independent pickup is unchanged.
  Successful real collection and storage are distinct events.
- Prioritize assigned deliverable cargo and completed loans in storage
  selection; compatible specialized storage outranks general storage for
  equal cargo priority. Preserve personal usable portions rather than an
  arbitrary number of food stacks.
- Windows run 52998587244 compiled and passed the original shared-stock
  regression, but failed one new clean-water assertion in each test suite
  (61/62 core, 65/66 all-mod). Native water_clean has DECAYS_IN_AIR and
  revert_to water; item_counter tracks exposure, not an armed timer.
  Allow that passive decay state while retaining all countdown, active
  device, radio activation and executable tick/drop-action exclusions.
  Native test now also covers nonzero air exposure.
- Local policy replay passed 100,000 procurement/quantity/routing cases
  alongside preceding 696,960 ticket and 1,440,000 decision checks. Catch2
  coverage extends the physical shared-stock fixture to a rejected owned
  item and successful unowned source insertion/conservation. Native Windows
  compile and execution, multi-NPC route conflicts, actual typed zone access
  and long-term in-game logistics remain validation gates.

### Critical infrastructure: shared physical facility scheduling

- Use one local conflict view for work stands, fixtures, stockpile access,
  sleep destinations and construction supply reservations. An adjacent
  clean-water refill now honors another worker's reservation as well as
  the worker's intended stand; workshop/kitchen approaches recheck the
  actual visible furniture, access and hazard conditions.
- Publish stand and optional adjacent fixture together. A bounded physical
  lease requires a matching route, arrived intent, rest target or marked
  native activity; inactive, interrupted and expired owners cannot keep it.
  Arrived intents may influence ranking but must validate and reclaim the
  actual fixture before beginning work. Native activity leases renew only
  while still valid. Expired pending work records interruption, not success.
- Native portable cooking, owned-book reading, repair and medical treatment
  remain native actions with their original prerequisites. Their physical
  work stands participate in local scheduling; no distant map is loaded and
  no additional offscreen simulation is performed.
- Added Catch2 lease and expired-intent handoff coverage. Local compiled
  policy replay passed 72,000 facility state/expiry combinations across
  30 synthetic days, 3,628,192 lifecycle checks and 1,440,000 decision
  evaluations. The separate community policy replay also passed.
- Outstanding: native Windows compilation/execution, actual multi-resident
  fixture contention and interruption tests, persistent typed facilities
  and complete shared resource/loan workflows. The policy replay is not a
  native in-game multi-day simulation.

### Integrated infrastructure sweep: persistent facilities, work and logistics

- **Identity and function:** the existing settlement fixture ledger now retains
  observed typed kitchen, workshop, library, seating, water, medical, sleep
  and storage furniture, with last observation time and stable absolute
  coordinates. The 96-entry cap is per settlement; stale non-project records
  can be replaced. Legacy rebuild records remain readable, but unknown
  observations never authorize work. Fresh memories only add bounded,
  visible, loaded route hints; native feasibility remains authoritative.
- **Destruction and rebuilding:** observed empty slots on unchanged floors
  retain missing identities; replacement terrain/furniture is never
  demolished automatically. Only the existing simple native rebuildable
  whitelist is actionable, with fresh evidence, private components, native
  construction progress and physical reservations. Non-rebuildable fixtures
  can be remembered as missing without inventing a construction recipe.
- **Resource and facility scheduling:** a live food/water request tries native
  local production before a generic scavenging attempt; a materials request
  can favor a real known rebuild. Failed local work may fall back to bounded
  native pickup, without reporting the work complete. Real surplus delivery
  retains precedence. A physical bookcase, medicine or workshop container
  may suggest a default typed storage category on initial registration;
  explicit general/typed zones are unchanged. New shared-book loans become
  eligible for return after six hours, not only after exhausting all chapters.
- **Authority:** one gate distinguishes current local authorization, an
  unverified local request, a regional route-only request and no request.
  Partial observation suspends rather than renews a live ticket; regional
  actors never manufacture local goods. A returning resident carrying real
  assigned surplus can retain a bounded work slot. A same-region temporary
  excursion no longer deletes the community roster/ledger; absent communities
  with remembered infrastructure can retain identities for one day without
  publishing stale population, supplies or work.
- **UI:** existing trusted community dashboard reports missing/unverified
  typed fixtures and work-board authorization, including remembered records
  when there is no current census. Existing theme, control and permission
  paths are unchanged.
- **Legacy cleanup:** dispatch and fallback use the same live facility lease
  predicate instead of interpreting a pending timestamp independently.
  Preserve disabled-autonomy and vanilla/native mission paths until actual
  parity is verified; neither a new independent scheduler nor new offscreen
  simulation is introduced.
- **Local regression evidence:** compiled 30-day synthetic integrated replay
  (60 scenarios, 5/20/64 residents, 14,400 three-hour community cycles):
  79,538 simulated transferred portions, 79,051 regional route requests,
  21,423 suspended work contexts, 60 simulated paid fixture repairs and
  11,714 shortage cycles. All finite food, water and construction material
  conservation assertions passed. Existing 1,440,000 decision, 3,628,192
  lifecycle, 72,000 lease and community stress replays also passed.
- **Native coverage:** new Catch2 save/restore and authority assertions;
  upgraded existing five-resident two-day native dispatch scenario to use
  actual independent residents, a real shelter OMT, a loaded-region census,
  typed fixture observations and observed destruction. No forced inventory
  replenishment or artificial survival. The native test and Windows engine
  compile are unverified locally; this checkout contains only selected source
  files. Actual facility operation, resource transport, regional travel,
  construction, save/load transitions and UI usability still require native
  validation. Do not declare the entire overhaul complete on policy tests.

### Final overhaul integration checkpoint: authoritative work-order lifecycle

This checkpoint extends the existing planner, census, native transactions and
regional scheduler together. It does not create a second jobs/AI loop.

1. **Work orders:** the native character-variable ticket persists resource,
   home identity, expiry, bounded quantity, collected/delivered units and
   stage. Complete censuses assign at most four units per worker and never
   allocate more than observed deficit. Matching renewals preserve partial
   progress; revocation clears all associated fields. Existing tickets without
   progress fields default to four units. Local revalidation is still required
   after reality-bubble handoff, and only actual delivery can fulfil a ticket.
2. **Production and consumption:** successful native cooking and clean-water
   filling supply production evidence; actual unowned pickup supplies
   collection evidence. Successful physical deposit to shared stock supplies
   delivery credit, capped to the remaining request. Personal storage, internal
   sorting and returned loans/withdrawals do not count as new supply. Native
   eating, drinking, ingredients, inventory capacity and census reserves remain
   authoritative; no abstract resources or yields are generated. More workshop
   recipes and per-facility production/consumption statistics remain open.
3. **Regional continuity:** an existing regional route can retain the ticket
   and destination, mark travel after a confirmed step and mark a survey or
   blockage without pretending resources were collected. Revalidation/expiry,
   settlement danger, mission and ownership rules remain authoritative.
   Offscreen work cannot credit physical delivery, and no map loading or new
   regional simulation was added.
4. **Personality:** homebody habit influences rest vs voluntary exploration;
   native bravery and altruism alter voluntary exploration and community
   scores, without changing native combat or survival priority tiers.
5. **Relationships:** confirmed non-food gifts now build remembered affinity.
   Immediate hostility still breaks membership; a persistently severe
   one-sided or mutually negative relationship can also do so. Normal moderate
   one-sided dislike alone no longer ejects a resident. New membership wakes
   the existing census.
6. **Survivor Network:** actual regional departure/survey and successful new
   community deliveries can provide bounded, deduplicated observations.
   A visit does not imply supplies exist; no schedule or global cooldown is
   bypassed. New event codes are appended for old-save compatibility.
7. **Community UI:** the existing permission-filtered resident list shows
   current requested/delivered/collected units, stage and revalidation status;
   preferences and native theme/navigation remain unchanged. Live UI testing
   and broader management controls are not yet accepted.
8. **Legacy and optimization:** the existing ticket lifetime, dispatch and
   native item transfers remain the only authority. No second scheduler; no
   redundant writes when work evidence is unchanged. Native fallback paths
   remain until comparative parity can be established. Full legacy removal and
   native frame-time/memory profiling are not complete.
9. **Comparative test:** added a six-hour-per-mode native dispatch A/B scenario
   (same fork with Immersion systems disabled vs enabled, same shelter layout
   and initial needs, with a fixed native RNG seed per mode), reporting
   movement coverage and wall time. This is not an independently compiled
   upstream vanilla benchmark. Existing 24-hour and 48-hour native tests
   remain. The Windows workflow must execute these tests; local partial-source
   checkout cannot compile or execute the engine.

Local compiled policy replay: 1,200,000 work evidence transitions and 10,000
quota-conservation scenarios passed, as did the existing 30-day synthetic
integrated community replay and brain replay. These are policy checks, not
observed native gameplay. Native compilation, save/load, actual multi-day
behavior, regional route handoff, UI and genuine upstream performance
comparison remain acceptance gates. Do not promote to development based on
these synthetic results alone.

### Acceptance checkpoint: native workshop production and upstream comparison

- **Native regression gate:** Windows run 53003211052 compiled successfully
  but failed the passive active-water safety assertion in both smoke suites
  (62/63 core cases and 66/67 all-mod cases passed). The subsequent staged
  change already recognizes native DECAYS_IN_AIR processing without admitting
  active equipment or armed countdowns. Run 53006060078 is the current
  verification of that fix; do not weaken the regression.
- **Workshop chain:** append a distinct fabricating goal to the same ranked
  decision engine and work-ticket authority. Known ordinary recipes for
  bandages, hand tools, thread and nails may be attempted for the actual
  shortage at a real nearby workbench. The native private craft adapter checks
  tools, recipe knowledge, permissions, capacity, ingredients, morale and
  lighting; it consumes physical components and charges. A blocked craft falls
  back to resource collection, not artificial yield. Successful private craft
  outputs now go to native carrying inventory where capacity permits, instead
  of leaving every result on the floor. Native overflow remains physical.
  Completion marks production evidence, not communal delivery; the existing
  physical deposit path alone credits delivery. The recipe list is explicitly
  bounded, not a universal crafting planner; recipe-specific extraction of all
  missing ingredients from communal storage is not yet implemented.
- **Facility statistics:** actual native kitchen/workshop completions, repair
  success and clean water filling at remembered fixtures accumulate bounded
  per-fixture completion counts and last-use times. Save/load preserves the
  counters and a complete census retains them for unchanged identities.
  Replaced fixtures reset their counts. Physical furniture alone does not
  prove a functioning appliance or water source, and stats are never stock.
  The existing community panel displays remembered counts without a new UI.
- **Native testing:** a real bandage recipe regression checks paid material,
  resulting carried items and an actual remembered workbench use. The existing
  native six-hour A/B, 24-hour and 48-hour scenarios remain. The Windows long
  gate now also runs when a separate smoke assertion fails after verified
  compilation; the failed smoke still blocks successful release.
- **Comparative baseline:** independent CI workflow checks out pinned upstream
  CleverRaven/Cataclysm-DDA 588986c1f8542ca74b7efd8ffd84594ff065b6de
  and this fork, adds only identical test harness to the baseline, builds
  both headless with the same Clang toolchain, and measures both on the same
  runner with fixed seeds, matching one/five-resident shelter scenarios and
  six-hour simulated intervals. Reports wall time per live NPC-turn, actual
  movement, survival, collisions and preserved native mission. These are
  scenario-level performance/behavior measurements, not a full game-engine
  benchmark or a fabricated prediction. Separate concurrency means this
  comparison does not occupy the Windows release queue. The baseline binary
  and compiler caches can be reused with exact compatible keys.
- **Legacy cleanup:** remove the obsolete hard-coded personality priority
  list; its previous unit test now exercises the actual ranker. A separate
  legacy-enabled / autonomy-disabled compatibility branch and native orders,
  combat, needs and mission fallbacks are deliberately retained until native
  tests pass. Deleting native logic without demonstrated parity would damage
  compatibility; only proven redundancies are removed here.
- **Locally executed:** C++ policy replays including 100,000 workshop
  eligibility/statistics cases and all prior integrated conservation tests;
  YAML parsing, exact-source audit and benchmark-parser valid/missing-input
  synthetic tests. No complete engine or upstream executable is available in
  this partial checkout. Windows native scenarios and real comparative
  measurements require CI completion. Manual UI/gameplay playtesting is
  explicitly out of scope per request.

# Connected World 1.0

Integrates the nine recommended roadmap areas on development a4fdbf1.
No new offscreen simulation loop, remote map loading, generated items,
fabricated casualties, changed faction membership, or automatic map marks.

| Update | Implementation in this initial integration |
| --- | --- |
| Resource Economy 1.0 | Actual carried food/medicine/tools and conservative repair-material reserves; resource-aware pickup and retrieval of owned stock, reserve protection, one real surplus transfer between trusted nearby NPCs. Material stacks can transfer one charge after safe recipient insertion. No new barter currency or fictional supply ledger. |
| Specialist Survivors 2.0 | All eight existing class IDs influence personal task choice while preserving durable personality. Idle eligible authored specialists may pursue local chores at their four designated shelter types, never enroll in the offscreen scheduler just for local work or replace an assigned quest. Native camp job priorities retain authority; profession breaks ties only among existing authorized jobs (mechanics repair vehicles, growers farm, carpenters build, etc.). |
| Communities 2.0 | Existing settlement census includes real independent members at their saved shared home, excluding duplicates, authored sites and camps. Food readiness counts actual carried food stacks and tagged, loaded private stock instead of lifetime pickups. Existing migration, settlement pressure and siege rules remain authoritative. |
| NPC Transparency 1.0 | Trusted NPC profile shows profession, ambition, last assessed shortage, shared shelter affiliation, return intent, facility approach, danger/needs/native order/cooldown status. Unknown NPCs and classic UI remain unchanged; no new history or omniscient inspector. |
| Location Awareness 2.0 | Classify known custom residential, industrial, transport, relief, medical and research terrain. Existing bounded routes can visit renovated cottages and abandoned survivor work camps; never abstractly remove custom-site loot. Larger authored facilities only receive cautious observational radio hints. |
| Functional Interiors 1.0 | Approach real visible indoor workbench if owned repair tools and damaged gear are present; prefer brighter accessible indoor seats when an owned book exists. Native reading and repair checks remain authoritative, no permanent reservation or free skill gain. |
| Survivor Network 3.0 | Reports of completed stock deposits, actual spare-supply transfers, observed parked vehicles, carried shortages at most every six hours, and cautious location hints. Eligible active specialist contacts can join the existing roster but cannot be held for offscreen meetups. Existing schedule, contact cap, sound, sleep rules and coordinates are unchanged. |
| Prototype Servicing 1.0 | Skilled mechanic/electronics/tailoring specialist can attempt the existing native owned-item repair actor on eligible carried damaged prototypes with the real prototype service tool. Native component/skill/charge checks remain authoritative; no free prototype or repair. |
| NPC Vehicle Interaction 1.0 | Mechanics prioritize nearby visible stationary vehicles for observation. Authorized camp mechanics prefer native vehicle-repair jobs on equal player-set priority. No uncommanded vehicle repair, autonomous driving, claiming vehicles, cargo access or remote vehicle simulation. |

## Scope

The first version deliberately leaves full autonomous barter, broad recipe or
construction planning, independent crop planting, permanent quest NPC relocation,
autonomous driving and unattended vehicle repair for later iterations.
Existing camp native jobs can handle farming and vehicle work when authorized
by the player. The local shelter routine remains short, loaded, and interruptible.
Custom rare facilities cannot be stripped by the abstract fresh-map claim path.
The new role/need/event fields use existing bounded NPC values; previous save
event enum values remain unchanged and new values are appended.

## Verification

Standalone C++17 policy executable covers eight professions, explicit native
job preferences, reserves, protected site classification, scarcity safeguards,
radio event serialization, priority, expiry and duplication. Previous Living
World policy compatibility is included. Added corresponding engine Catch2
regression cases in tests/immersion_smoke_test.cpp under [immersion].
The full native Windows compilation, core/all-mod smoke tests and manual
playtests remain required. Manual test: verify a specialist at a designated
shelter moves without changing quest state; camp jobs respect explicit priority;
owned tools/materials are not lost; loaded tagged stock contributes readiness;
the same community member is not counted twice; native siege remains bounded;
radio reports refer to actual events; unknown profiles remain restricted;
mechanics only observe stationary vehicles unless given native repair work.

# NPC Autonomy 1.0 / Shelter Life 1.0 / Recreation 1.0 / Local Exploration 1.0

Baseline: development 3304692 (Humanity 1.0). The four updates share one
interruptible, low-frequency personal-objective selector in native NPC AI.
They are not a replacement for NPC movement, item ownership, skills, combat,
camp orders, dialogue, radio meetings or the existing offscreen world scheduler.

## Behavior and boundaries

| Update | Implementation | Native systems reused |
| --- | --- | --- |
| Autonomy | Personality-weighted objective order, per-task 5–30 minute cooldown, bounded intent and 2–3 minute retry window; local routines continue after meeting a normal independent NPC. Optional waiting-companion study/rest is off by default. | NPC needs and action priority, existing Humanity habits, character variables, native activities |
| Shelter Life | Storage pressure uses existing Living World stockpiles; one equipment repair attempt with owned materials; bounded list of known solid-food recipes with owned carried ingredients/tools; real water tablets and contained water; close/secure adjacent compatible doors only when alone and able to unlock them; local sleep in established shelter. | Native repair actor, crafting command, purification and sleep effects, door security rules |
| Recreation | Study, unread enjoyable books, powered portable MP3 (five-minute maximum, owner-only headphone effects) and brief supervised-by-native-AI rest; nearby real chair when safe. Existing Humanity social and food-sharing logic continues. | Read activity, music item processing and morale, seating furniture, Humanity relationship ledger |
| Local Exploration | A visible nearby target 3–6 tiles away, prioritizing real furnishings and visible loose supplies, at most three route attempts, at most 16 path steps, stay within eight tiles of excursion origin; optional return to origin at the shelter, last visited tile avoided. Native item acquisition can interrupt it. | Map route, move_to with no bashing, native item search |

World options: `IMM_NPC_AUTONOMY` (default on) and
`IMM_NPC_COMPANION_AUTONOMY` (default off). The local system does not enroll
known NPCs into the old offscreen scheduler. Authored, mission-linked,
hostile, merchant, guard and actively following NPCs are not independent
participants. Camp residents only get personal downtime if not due for
assigned work. A native order always takes precedence. Threats, hunger,
thirst, exhaustion, unload, disabled option and activity timeout interrupt
personal actions. Active private reading, repair or crafting is canceled
on load/unload rather than granting elapsed autonomous work. A started item
craft remains a real unfinished item and can be finished manually.

Security is deliberately conservative: no electronic/vehicle/interior
ambiguous door conversions, no locking with other nearby occupants, no
lock that the acting NPC cannot natively unlock. Only real owned storage
and carried supplies are eligible; no invisible kitchens or generated food,
ammunition, repair components or new map loading. The read-only overview
shows current personal objectives for known NPCs.

## Verification

- Standalone C++17 policy test: all 64 personality combinations have ten
  distinct tasks; local eligibility across all 32 flag combinations;
  safety guards, invalid saved goal and deadline/cooldown boundaries.
- Existing Humanity standalone regression also passes with C++17.
- Added engine Catch2 `[immersion][autonomy]` coverage for goal state,
  native NPC eligibility and policy. It requires the full engine build.
- Source-level audit of native activity, inventory, map path, door, crafting,
  music, ownership and save/load APIs. No new assets or JSON dependencies.
- Full game engine compilation, Windows packaging, complete core/all-mod
  regression runs and hands-on testing are pending. The connector workspace
  is a partial source checkout, not a full cached engine build.

## Manual test matrix for the next Windows build

1. Meet an independent survivor, leave them alone in a loaded shelter;
   verify ordinary movement, native hazards and dialogue continue.
2. Supply a compatible book, sewing kit + materials + damaged clothing,
   known simple food recipe ingredients + portable tools, dirty bottled
   water + tablets, and powered MP3; watch real inventory costs, progress,
   products, morale, activity messages and no player inventory use.
3. Introduce a hostile creature, hunger/thirst or a new order mid-task;
   verify prompt interruption, no modal menus, and no offscreen progress.
4. Inspect correctly sided exterior wooden/metal doors, player/other NPC
   proximity, native unlocking, and preserved door damage.
5. Observe idle exploration with walls, traps, fields, occupied tiles and
   edge of the reality bubble; verify no bashing or new map loading.
6. Check a known NPC profile, camp worker during work/free shifts, waiting
   companion with option off/on and explicit follow/guard commands.
7. Save and reload mid-reading/crafting/music; check no free progress,
   unfinished craft retained, music stopped and no orphaned objective.
8. Verify default vanilla behavior when autonomy is disabled and Living
   World legacy eligibility remains unchanged.

## Deliberate first-version limits

No broad recipe planner, appliance automation, automatic tool sourcing,
water collection, private craft auto-resume, offscreen daily timetable,
relationships simulation beyond Humanity, long-distance exploration or
new map loading. Exploration uses conservative visible passable targets
rather than secretly knowing loot locations. Native NPC needs and existing
camp orders remain authoritative; unavailable activities are skipped rather
than inventing resources.

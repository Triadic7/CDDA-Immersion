# CDDA-Immersion design and implementation status

**Baseline:** upstream CDDA 0.I commit `588986c1f8542ca74b7efd8ffd84594ff065b6de`; inspected development revision `51be254022262f2f371261c3e871b62b1af7192d`. The independent repository preserves the baseline tree; no experimental player wound system is to be imported. This documentation does not change code, data, or saves.

## Hard requirements

- Windows x64 portable tiles build, existing Ultica and JSON mod compatibility; maintain original player health/wound mechanics.
- Keep all 23 imported mods optional, not mandatory core data. Do not rewrite their assets unless independently requested and reviewed.
- New melee attachments have **no individual durability**. Existing weapon damage/wear remains. Count installed modifications in the title using the existing +N naming convention; no hidden quality score.
- Normal eligible generated melee weapons: 1% modified, exceptionally rare modifications 0.01% of all eligible spawns; the rare/exceptional combined share is 0.10%. No rerolls on visits, handling, saves, or inventory actions.
- RGB lighting is cosmetic at first, retroactively classifies appropriate vanilla emitters, with neutral fallback; preserve scalar visibility and original gameplay.
- Combine independent NPC scavengers and autonomous settlements into Living World; couple migration and Long Siege through one population ledger, not duplicate systems.
- Simulate only registered/generated regions at coarse resolution, no new map generation for background ticks; never simulate individual off-screen combat turns or pathfind each NPC per turn.
- Larger/noisier settlements attract larger and more evolved hordes, but dangerous communities earn real survivability through defenses, not automatic destruction or population scaling alone.
- All new systems configurable; safe opt-in for unfinished features; no irreversible changes to existing worlds without backup/migration notice.

## Status at audit

| Area | Existing in inspected code/data | Proposed |
| --- | --- | --- |
| Attachments | Firearm/tool MOD pockets, +N item-name segment, item group modifiers | Reusable melee profiles, new mod category, loot and stats |
| Light | Scalar brightness/transparency, direction, colored symbols, red/blue emergency parts and alternating turn flags | True colored illumination of tiles, cached RGB light, vanilla emitter audit |
| World | Nearby overmap NPC movement and persistent NPCs, camps, factions, map files | Shared sparse scheduler, off-screen population/resource/claim records |
| Horde | Existing mongroup simulation, nearby migration, spawn/despawn | Distant/cross-region migration, composition accounting, settlements as stimuli |
| Long Siege | Optional JSON recurring local attack mod | Per-settlement pressure, off-screen resolution, real regional population reservation |
| Build | Windows workflow exists; a successful launch and gameplay test are not certified by this design | Establish successful clean release, test before shipping features |

## Read these documents

- [MELEE_ATTACHMENTS.md](MELEE_ATTACHMENTS.md): storage, gameplay, UI and tests
- [WEAPON_PROFILES.md](WEAPON_PROFILES.md): slots, category mapping, new weapon contract and planned content
- [LOOT_BALANCE.md](LOOT_BALANCE.md): exact probabilities, deterministic generation guards and loot distribution
- [RGB_LIGHTING.md](RGB_LIGHTING.md): conversion, rendering and compatibility
- [WORLD_SIMULATION.md](WORLD_SIMULATION.md): persistence and scheduler architecture
- [NPC_SCAVENGERS.md](NPC_SCAVENGERS.md): travel, claims, settlement progression and autonomy
- [HORDE_MIGRATION.md](HORDE_MIGRATION.md): migration, materialization and ledger
- [LONG_SIEGE.md](LONG_SIEGE.md): current versus future siege model
- [PERFORMANCE.md](PERFORMANCE.md): limits, benchmark and release gates
- [MODDING_GUIDE.md](MODDING_GUIDE.md): forward-compatible generation checklist

## Implementation order and release gates

1. Get a working Windows release from unmodified source and test 23 optional mods; fix data/API compatibility independently. Keep `baseline-0.I` untouched.
2. RGB prototype with default neutral and visual-only behavior; verify red/blue vehicle, occlusion, existing tilesets and speed; audit vanilla emitters and only then enable default.
3. Attachment profile parser and storage, unmodified parity, UI/removal, deterministic loot, content and balance. Add mod support docs when schema is actually accepted.
4. World save format, bounded scheduler, deterministic clocks, migration from existing worlds, feature-off fallback.
5. Horde ledger and transition hooks; cross-overmap movement and simulation equivalence tests.
6. Scavengers, settlement economy/claims, construction abstractions and NPC materialization.
7. Integrate Long Siege, disable duplicate EOC spawning only when engine owns this feature, benchmark populated worlds incl. time skip and quest protection.

Each phase: separate development commits, automated tests, clean baseline comparisons, portable Windows build, smoke test in a disposable world, then promote to main. No release should claim features implemented solely because a document exists. The current branch has no implementation of these proposed systems added by this docs commit.

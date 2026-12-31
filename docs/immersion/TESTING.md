# Immersion validation and playtest order

The structural script checks the 23 expected packs (plus future everyday_* packs), JSON syntax, duplicate object keys, conflicting IDs, nested map dimensions, recipe-group concrete IDs, decimal item units, vehicle frame order and disconnected vehicle footprint. Repeated additive vehicle/monster groups are allowed. It is not a substitute for the engine's JSON schema or mapgen.

From repository root:
```
python build-scripts/validate_immersion_data.py
```

The Immersion fast data validation workflow runs this without compiling. The Windows workflow builds the actual test executable and runs two seeded Catch2 passes before packaging: core with default options, then all Immersion mods with Living World, wandering hordes, migration, settlement census and sieges enabled. The test harness treats game-data initialization errors and debug errors as failures. Test results and logs are uploaded as a separate artifact. New builds no longer cancel an in-progress Windows build; the latest pending run waits.

PowerShell, if the Release test binary is built locally:
```powershell
$test = Get-ChildItem -File -Filter 'Cataclysm-test-vcpkg-static*.exe' | Select-Object -First 1
$mods = (python build-scripts/validate_immersion_data.py --mods-only).Trim()
& $test.FullName '[immersion]' --rng-seed 12345 --drop-world --user-dir immersion-test-core
& $test.FullName '[immersion],[immersion_enabled]' --mods $mods --option_overrides 'IMM_LIVING_WORLD:true,IMM_HORDE_MIGRATION:true,IMM_DYNAMIC_SETTLEMENTS:true,IMM_LONG_SIEGE:true,WANDER_SPAWNS:true' --rng-seed 12345 --drop-world --user-dir immersion-test-all-mods
```

These tests check core/mod boot, basic melee attachment functions, naming, no wear, incompatible slots, item stacking, versioned world save state, group metadata, size-based siege demand, option gates and a scheduler invocation. They do not constitute a complete gameplay test or measure rendering/performance.

Manual verification after a green Windows build:
1. Extract the build ZIP to a new folder, separate from Steam and existing savegames. Do not overwrite an existing installation.
2. Launch the tiles executable. Create a disposable world with DDA + all 23 Immersion mods first, without unrelated optional mods. Verify world and character creation produce no debug errors.
3. Make a second disposable world: enable Wander Spawns and Living World and retain the three enabled subordinate options. Verify the RGB lighting option is on and choose regular Ultica.
4. Debug-spawn a baseball bat, grip and compatible end cap; install/remove and inspect the name/stat changes. Save/reload and verify attachments persist.
5. Test a light source indoors, outside in daylight and at night under moonlight. Compare RGB on/off. Inspect colored lights and tileset rendering visually; headless unit tests cannot certify the appearance.
6. Use naturally spawned NPCs for scheduler playtests (debug-created NPCs are deliberately not enrolled). Wait/sleep and revisit locations. Save/reload. Check travel, membership and absence of duplicates. Compare long waits with the parent option enabled vs disabled.
7. With Wander Spawns enabled, use overmap debug visibility to observe persistent hordes; make camps with differing population and watch their activity over days. A siege requires real nearby infected and cooldown/grace, so is not guaranteed on a short test.
8. Check a camp and the prerequisite refugee center separately. Test player-away behavior; only independent shelters may evacuate abstractly. Use actual combat near the player to test active waves and losses.
9. Test a representative location and vehicle from each expansion in the debug menu; check stairs/roof exits, vehicle parts and tiles. Full procedural worldgen coverage and visual assets still need gameplay testing.
10. Record the build commit, active mod list, exact debug message and reproduction steps if an error occurs. Preserve the test save separately.

Do not move a valued Steam save to the fork until compile, core/mod initialization and save/reload checks pass; keep independent backups.

## JSON-only location overhaul

See [LOCATION_OVERHAUL.md](LOCATION_OVERHAUL.md) for this pass's placement
changes, scope, static checks, and repeatable 20-seed location-coverage test.
Reuse an existing executable for mapgen-only playtests. The Windows workflow
may run after pushes; its unchanged engine cache key allows reuse of binaries
when an engine cache is available.

### Architectural room overhaul (JSON-only)

Run `build-scripts/validate_immersion_architecture.py` in addition to
`validate_immersion_data.py` and `validate_immersion_furniture.py`.
The architecture checker tests all 600 nested layouts, 200 furniture IDs in
actual location rows, old authored placements, new spawn/loot references,
preserved vertical transition cells, prior walkability connectivity (including
whole residential floors), and custom atlas indices. It does not establish
real-time lighting, engine spawn behavior, newly generated overmap coverage,
or room aesthetic quality. Use the existing executable on ungenerated
submaps; no build is required for this JSON-only pass.

### Architectural benchmark regression

Run `python build-scripts/validate_benchmark_architecture.py` alongside the
normal structure preflight. Both the fast preflight and Windows regression
workflow run it. The all-mod engine stage includes the hidden
`[immersion_enabled][architecture]` test that selects four Blacksite
architectures plus missing/retired selector values and checks two neighboring
generated chunks. Verify the actual Windows regression result before treating
the engine change as tested. Use a fresh world to inspect updated layouts.


See [whole-building furnishing generation standards](FURNISHING_GENERATION.md) for approved scoped rarity budgets, five-pass arrangements, architectural variant policy and verification gates.

### Whole-floor quality pass regression

Run `python build-scripts/validate_immersion_quality.py --base 86080c6 --report build-scripts/immersion_quality_validation.json`.
The baseline-relative checker validates 699 selectable floor options, preserves
existing loot/monster/vehicle records, stairs, doors, light terrain, fixed
furniture and rare-fixture counts, and checks changed sprite IDs. It also
reports bedless recognized bedrooms, furnished-area coverage and candidate
wall/door faults; these are objective metrics, not a subjective 8.5/10 rating.
Unresolved jamb flags require manual architectural review. Existing variants
remain intact; this pass does not replace every variant's footprint or
simulate runtime NPC/monster or lighting behavior.

# Shelter resident movement regression

## Windows build
Run 52667465547 failed while compiling `npcmove.cpp`: the Windows SDK's
legacy `near` macro collides with an exploration lambda's loop variable.
Use `nearby_tile` instead.

## Actual loaded NPC dispatcher
Previously, hungry or thirsty shelter residents could not select any local
objective, even if the native consumption attempt failed for lack of supplies.
An exact minute boundary and three-tile minimum also made checks fragile in
small or obstructed rooms. The starting NPC's native shelter mission is not
removed; its local objective check now uses the persisted cooldown directly,
chooses a safe local inspection before discretionary rest, and can inspect
nearby reachable floor. Hungry residents may seek supplies, prepare owned
food/water, organize inventory or return home; hobbies remain deferred.
Native combat, sleep, player orders, guard assignments, sound alerts, valid
home, occupancy, terrain, traps and dangerous fields still take priority.
No extra offscreen AI or map loading is introduced. The NPC profile reports
the last unsuccessful local objective check for the starting resident.

## Verification
- Pure policy tests cover hunger-compatible resident movement and hard safety
  gates.
- Native regression constructs a real loaded shelter resident, sets hunger
  and thirst at the former blocking thresholds, calls its normal move
  dispatcher and checks displacement without changing mission or overmap tile.
- Windows CI compilation and native regression execution remain required;
  manual playtesting the actual six-hour wait is not yet verified.

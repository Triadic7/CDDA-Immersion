# NPC behavior reliability – uncommitted draft

Baseline: development 5f58ed88e488cd40ee874688a38acc108b7af198 (local source copy).
No repository writes or game builds authorized for this iteration.

## Design

- Native needs and combat run before local autonomy. Independent survivors may search
  despite hunger/thirst. Safe hostile solo NPCs may select travel only when the player is
  not visible; their native hostility is not changed. Fleeing, guarding, scripted,
  ordered and allied behavior remains protected. Native pickup has a bounded, no-bash route.
- Water is now a separate reserve and shortage, appended to existing enum values for
  save compatibility. Candidate potable drinks and recognizable water containers use
  native food eligibility and pickup capacity checks. No invented water, no drinking from
  terrain or simulation of liquid pouring; offscreen loot still reconciles only actual fresh
  items, with clean bottled water added to the narrow whitelist.
- Socialization remains physical (hearing/visibility, pair cooldowns and native speech).
  Remove player sleeping/crouching and global cooldown blockers; never socialize hostile
  participants. Native speech may be audible to a sleeping player.
- Daylight excursions may cross the home OMT if within eight map squares of a loaded
  saved home anchor; local routes remain bounded. Indoor room movement need not return
  immediately to the original tile. Native orders, danger and nighttime retreat are preserved.
- Existing enrolled actors remain eligible after being introduced to the player;
  authored, recruited, camp and assigned mission NPCs remain protected. No automatic
  re-enrollment of previously deleted scheduler records. Existing world settings preserved;
  proposed default for new worlds is Living World on.
- A sustained food/water shortage (12h) can cause an enrolled actor without a stockpile
  to establish a different home at a physically reached preferred ordinary site. 24h
  cooldown, evacuation and camp restrictions respected. This is a search lead, not a
  guarantee of supplies. Starting NPCs and authored shelters remain protected.
- Native tests: loaded hungry shelter resident movement; two neutral residents can chat
  while the avatar sleeps, and a zombie interrupt suppresses socialization. Native tests
  not executed. Additional hostile combat, pickup, unload/reload and multi-day saves
  require the real game engine.

## Local test results
The policy replay compiled only a standalone C++ harness, not the game. 640 scenario/ID
combinations (10 x 64, each compared before/after) over six simulated hours.
Eligible exploration selections for hungry independent NPCs: 0 -> 40 average.
Hostile safe fixture: 0 -> 40. Danger fixture: 0 -> 27, none during initial danger.
Social fixed-range six-pair fixture: 18 -> 36 awake, 0 -> 36 asleep.
Offscreen timing replay: six enrolled known survivors 0 -> 6 moving when enabled and
routes exist; unloaded regions and nonexistent routes remain 0.
The replay assumes task prerequisites and instantaneous selection, not native actual
movement, combat, resource consumption, activity duration, or world generation.
Native integration remains uncompiled/unverified by request.

## Completion replay follow-up

See `completion-tests/README.md` and `completion-tests/results.txt` in the local
draft. 896 six-hour independent fixture runs and one 24-hour run passed
resource-conservation and protected-item assertions. All 64 overloaded
fixtures deposited items; 62/64 fixtures with a stored book read it. Safe
hostiles still cannot do chores, and actual engine task completion remains
unverified. No new game build or repository write.

## Shared-environment replay follow-up

See `group-tests/README.md`, `group-tests/group.cpp` and `group-tests/results.txt`.
160 three-day multi-actor policy replays (10 scenarios x 16 seeds) plus a trace
and focused supply tests. Main remaining problem is communal resource
coordination: private stockpile ownership, rare food gifting and a native
gift safety gate that rejects ordinary bottled water. Source review also
confirmed the current social gift selector can prioritize food over urgent
thirst. These tests do not execute native combat, task actors, maps, save/load,
or actual offscreen reconciliation. No engine changes or new CI.

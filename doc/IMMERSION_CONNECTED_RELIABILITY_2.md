# Connected reliability update (base af10ca1)
This is a source integration pass, not a claim of verified native gameplay.
The previous Windows run 52684758552 compiled both binaries and failed the
same safety fixture in core and all-mod tests. The fixture now explicitly
creates a hostile zombie, refreshes the map cache and tests the discretionary
safety gate. Native combat engagement remains unchanged. Discretionary safety
also considers perceived hostiles when native no-engage makes total_danger zero.

## Implemented connections
- Idle observers may remember danger without a current personal objective.
  Active evacuation uses actual local paths, a bounded retry and a persistent
  destination. Native combat, orders and sleeping take precedence. Crossing
  the old home records departure; only a suitable indoor arrival records a
  new shelter. Offscreen handoff reuses the existing route scheduler.
- Settlement census counts bounded food/water charge portions, medicine,
  tools and materials from carried inventory and observed owned/shared storage.
  Shared tiles count once; no offscreen map access. Communal shortages use
  observed residents only, and are rebuilt rather than saved. Personal urgent
  hunger/thirst preempts communal collection. Persistent shortage can allow
  abandoning a stockpile after 48h, without deleting property.
- Independent survivors share recent observed site knowledge in physical,
  trusted conversations, separate from their own testimony. Local exploration
  scores knowledge; offscreen resource search avoids remembered danger, treats
  known scavenged areas as lower priority and prioritizes known potable water.
  No automatic map markers or remote loot guarantees.
- Shared storage permits safe surplus medical/material/tool deposits and
  completed borrowed books. Duplicate tools and private reserve safeguards
  remain; native crafting consumes real inventory. Hostile discretionary
  behaviors are allowed in safe circumstances, not while fighting or seeing
  the player. Observed direct hostility/negative affinity revokes local
  communal access, without deleting physical supplies.
- Compatible mechanical entrance checks reuse native closing and locking,
  count visible undamaged locks in the settlement defense proxy, and avoid
  autonomously locking communal exits whose remote occupants cannot be
  verified. This is deliberately conservative, not a whole-building guard AI.
- Radio retains 4–8 opportunities/day, 6–10 contacts, sleep/power/tuning rules.
  Twelve evidence entries, 3h threat, 6h survival shortages, 12h routine and
  discoveries, 2h chatter. New personal evacuation/arrival events have
  separate NPC-scoped keys and no additional global cooldown. Exact observed
  duplicates remain blocked. Future-dated cooldowns cannot cover present events.
  Native completed reading, cooking, successful repair, actual water pickup
  and lock events produce reports. Starting resident can transmit when eligible.
- Existing concrete monster vectors are partitioned at dispatch, retaining
  disjoint actual monsters and remaining budget. Noise is sampled for all
  nearby settlements instead of being consumed by whichever is processed first.
- Existing danger audio can start with visible hostiles during recent local
  siege evidence; native shelter/night/rain tracks remain, and sleep mutes
  themes. No fabricated footsteps or enemies, no new audio assets.

## Verification
Standalone tools rebuilt with C++17, warnings as errors; see
connected-policy-results.txt. 255879 community combinations, 421301 dispatch
budget combinations, 64 x 365-day and 128 x 90-day modeled regional runs.
Models use policy headers and supplied observations/routes/resource units;
they do not execute actual CDDA maps, combat, audio, NPC actors or concrete
monster identity serialization. Added engine test assertions and updated
existing regression expectations for the new policy. Windows CI must still
compile and execute them. No extra offscreen map loading or combat simulation.

## Limitations
Actual evacuation through difficult loaded geometry and crossing the bubble,
monster-vector identity conservation in engine, reserve dietary suitability
and exact calorie/volume accounting, full shared facility scheduling, and
sound output need native tests. Shared resource counts are charge estimates;
nothing claims an unobserved item exists. Facility use is an extension of
existing storage/cooking/repair/study rather than a new UI or room reservation
system. Community locks remain disabled when the whereabouts of distant
members cannot be verified. Audio uses existing ambience rather than a
dedicated new settlement soundscape.

# Survivor Network / Long Siege / Dynamic Settlements integration

Base development: 6109d43366b6970c5da6e2ab4c0395072eed4c93.

## Radio
* Stable roster still capped at 6–10 and scheduled opportunities at 4–8/day.
  Out-of-range or ineligible contacts now free vacancies; sleeping contacts
  remain known. No new NPCs, maps, catch-up messages, or duplicate receivers.
* Across reachable contacts, select the highest-priority fresh unreported
  observation. Danger and settlement events cannot be evicted by low-priority
  routine reports; reported entries are replaceable first. Evacuation supersedes
  older local shelter threat/shortage memories for that NPC.
* Persist bounded semantic cooldowns (category/coordinate or chatter ID,
  timestamp; no transcript/UI history) in optional version-2 world save data.
  Routine event cooldown 24h, urgent evidence 12h, ordinary landmarks and live
  supplies/vehicles and chatter 48h; fallback horde/creature warning 12h.
  An older observation already covered by a matching broadcast is not replayed.
  Try another eligible speaker rather than repeating a fallback; silence if
  none has something new. At most one rare meetup roll per slot; no invitation
  takes precedence over critical evidence. Preserve audio, manual map marking,
  sleep/deafness, natural power and tuning rules.
* Visible items/creatures/vehicles use broad reports instead of exact names.
  Landmark names are still based on actual existing terrain. No claim that
  doors are shut unless actually known.

## Settlement events and siege
* A present dispatched horde at the actual independent settlement perimeter
  sets a bounded near-threat observation; an eligible resident reports it.
  A real loaded shelter census with fewer than two counted food portions/stacks
  per resident can produce a shortage observation, not an assertion of an
  unseen stockpile's contents. Count eligible shared stockpile food once per
  actual loaded tile, not once per NPC. This remains a readiness proxy, not
  complete nutritional or water accounting. Native camps/hubs retain their
  existing census behavior.
* Evacuation planning is not a report. An actual successful first movement
  records the old shelter and clears stale anchor, stockpile and community
  references (physical property is not erased). A real arrival at a suitable
  safe ordinary shelter records resettlement and an anchor; arrival in open
  terrain does not claim a new shelter. Explicit path failures or native
  handoff clear pending markers. No new offscreen map loading or combat.
* If an existing purely abstract horde exceeds remaining siege demand, use
  the native population splitting helper to send only the permitted quantity,
  leaving the remainder. Concrete monster groups remain indivisible; no
  copying or deleting their identities. Do not generate monsters to fill
  demand. Existing grace, cooldown, materialization budget and perimeter
  handoff retained.

## Verification
Standalone:
  g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc tools/immersion-radio-siege-policy.cpp -o /tmp/immersion-radio
  /tmp/immersion-radio

128 x 90-day modeled region replays, 421,301 group population/budget cases,
protected danger buffer, semantic dedup across speakers, range/vertical gates,
event encoding, cooldown expiry. See radio-siege-policy-results.txt. The
model supplies successful route steps and arrivals; it does not execute CDDA
actor routing, real maps, monster groups, audio, or JSON engine save/load.
Added engine test sources for save roundtrip, protected danger and population
admission; Windows CI must still compile and execute them.

Further native verification needed: physical meetup, mixed real horde
splitting/iteration and materialization, danger during the reality-bubble
handoff, true evacuation path recovery, shared storage census of partially
loaded maps, NPC speech/audio, actual repeated in-game radio reports. A
too-large concrete group is deliberately still rejected. No additional map
loading, fabrication of supplies or distant combat implemented.

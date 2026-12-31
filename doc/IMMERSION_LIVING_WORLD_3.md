# Living World 3.0 — local autonomy and event-backed radio

Development implementation built on native NPC routines and the existing bounded
living-world scheduler. No additional offscreen tick, submap generation, or
remote interior inspection is introduced.

| Phase | Implemented |
| --- | --- |
| Shelter Life 2.0 | Authored starting NPC eligible for local home routines while retaining its shelter mission and introductory quest. Loaded, visible excursions, ordinary door routing, indoor return intent. Existing owned-book, repair, cooking and stockpile routines reused. |
| Scavenging 2.0 | Count real carried food, medicine and tools; favor matching visible supplies and ordinary grocery/pharmacy/hardware destinations within existing 169-cell route budget. Preserve pickup restrictions and fresh-map reconciliation. |
| Ambitions 1.0 | Persist personality-derived keeper, scholar, maker, explorer, neighbor or provider priorities; reorder discretionary existing tasks only. |
| Awareness 1.0 | Record recent native danger during discretionary tasks, discourage revisits for 30 minutes, prefer indoor exploration at night, preserve emergency priority. |
| Relationships 2.0 | Mutual affinity can enable real food sharing and native medical assistance between safe nearby independent survivors, without changing global faction alliances. |
| Communities 1.0 | Trusted survivors physically sharing an established ordinary home may record a shared-home affiliation; continue using existing shelter convergence and distinct private stockpiles. |
| Survivor Network 2.0 | Prefer recent actual observations from existing eligible regional contacts: visits, successful pickup, danger, return, food sharing, shared shelter or physical shelter arrival. Existing landmark reports are fallback. |

## Radio contract

The existing default channel, 4–8 daily opportunities, 6–10 contact cap, rare
real meetups, coordinate format, event log and static sound are unchanged.
Sleeping/missed receiver opportunities do not replay; no map markers or
player-accessible message history are created. Up to four observations per
NPC are kept in existing serialized creature variables, expire after 24 hours,
and repeated identical events within one hour are suppressed. A sent
observation cannot broadcast again. Coordinates are event positions rather than
the sender's current position. A site visit does not imply loot; an acquired
supply report only follows an actual transfer. No exact contents or hidden
interiors are disclosed. A survivor without recent observations can still send
the existing cautious terrain or visible-entity reports.

## Scope and limits

- Local excursions use existing safety checks and short, loaded same-level paths.
  The starter remains within its native shelter OMT; permanent authored-NPC
  relocation is deliberately deferred to preserve mission continuity.
- Food, medicine and tools are simple stack/category shortages; no imaginary
  consumption, weather-specific routines, autonomous factions, shared ownership
  or large-scale settlement construction.
- Community affiliation is lightweight, not a faction membership or new
  offscreen simulation. Existing settlement migration remains native to the
  prior scheduler. A quest NPC is never enrolled solely because it now has
  local autonomy.
- Existing options and old saves remain supported; new fields are optional.
- No UI redesign or dual wielding.

## Verification

Catch2 regression cases cover event bounds, duplicate suppression, expiry,
reported persistence, priority, coordinates, shortage selection and ambitions.
Windows CI must compile and run the full existing immersion regression suite.
Manual playtest: starting shelter NPC moves, completes owned chores, returns
after short trips, preserves quest and dialogue; danger interrupts chores;
trusted NPCs share real supplies; radio report coordinates correspond to
observed actions and no message replays after sleep or save/load.

# The Long Siege: population-aware threats

**Status: proposal, not implemented by this documentation.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. All proposed identifiers and numbers are design contracts subject to implementation and tests; do not use new JSON keys in playable mods until enabled by the engine.

## Current optional mod (verified data)

`data/mods/long_siege/siege_events.json` and `monster_groups.json` exist; not a real offscreen siege. Camp EOC checks every 21600 turns, outdoors at FACTION_CAMP_ANY, game age >=12 days, shared last-attack variable >=10d, 1-in-12 check; allies thresholds 0–1 => 2–4, 2–4 => 4–7, 5–9 => 7–12, 10+ => 12–20. Early/mid/late group selected at 30/90 days. Refugee EOC checks every 43200 turns at selected exterior map locations after day 20, shared variable >=21d, 1-in-20, 2–4 basic infected. Success updates shared timestamp; outdoor-only spawns radius 26–44 and weighted enemy lists, not actual traveling groups. No per-settlement state, no real wealth, no offscreen combat. [src/condition.cpp:1159](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/condition.cpp#L1159) confirms npc_allies uses g->allies().size(); global counterpart uses overmap NPC list. Local active allies are not a settlement membership count. Existing group content: EARLY basic/runner/tough; MID additional grabber/brute, LATE stronger mix incl. smoker, REFUGEE mainly ordinary; preserve JSON-only compatibility mode.

## Engine successor

Use Living World population/activity, nearby existing hordes, and settlement records. Keep original mod as optional compatibility fallback: only one owner. When engine feature enabled and Long Siege is present, disable only its two recurring spawn EOCs through an explicitly supported runtime guard/migration; do not double trigger. If disabled or on vanilla engine, original EOCs behave unchanged. Engine may offer independently selectable siege option, but document mode and avoid duplicate registration. Per-settlement stable ID, independent next eligibility/cooldown, warning/buildup, reserved horde ID, status and history. Never use global last attack for independent settlements. Refugee Center and essential quest hubs exempt from destructive abstract outcomes by default (opt-in only with migration/test). Respect player preference for significant threats to growing communities.

## Threat and defense

Threat depends on resident population P (not all allied NPCs), sustained activity/noise A, nearby available infected D, regional evolution, industrial and vehicle activity and footprint. First calibration: target N = round(2 * P * A * D), A quiet .55 / ordinary 1 / industrial 1.8, D low .5 / normal 1 / high 1.7. Actual N clamped to available reachable regional horde reservation, no fabricated population; N=0 means no siege. Use smoothed activity from daily noise/machinery/traffic, cap outliers and prevent single gunshot generating a major siege. Size and recent battles can nudge threat/routing, not create zombies; evolution selects composition not just numerical multiplier. Defensive strength assesses survival (guards, barriers, resources, weapons, morale/escape ability), not automatic threat escalation.
| Tier | desired total population | mix policy |
| --- | ---: | --- |
| I | 5–15 | mostly ordinary, stragglers |
| II | 15–40 | ordinary + minor evolution |
| III | 40–100 | mixed evolved |
| IV | 100–250 | substantial evolved, dangerous structural threats |
| V | 250–600+ | late-game major horde, rare high evolution if regional stock exists |

For deterministic tiers avoid ambiguous overlapping bounds: N <=15 I, <=40 II, <=100 III, <=250 IV, >250 V; threshold labels are illustrative. Below 5 consider incidental stragglers, not formal siege. 600 initially soft cap planned event unless playtests support bigger; never guaranteed 600. Days before initial threats at least camp 12/refuge 20 as current behavior unless explicit mode; start cooldown 10d local, 21d quest hub, longer (14–30d) for big sieges on outcome. Additional warning 6–24 hours if detection plausible, reserve from neighbors, visible cues/radio/rumors only when actually available; no omniscient reports. Mix follows world age and region evolution, no new boss class artificially spawning solely due population. Water enemies remain water compatible; optional monster packs use valid existing group IDs. Dangerous settlements may collapse if defenses poor, but no scheduled wipe just because population large.

## Resolution

Approach -> warning -> contact -> active assault or abstract resolution -> recovery/dispersal. If bubble loaded use actual monsters in waves (see [HORDE_MIGRATION.md](HORDE_MIGRATION.md)); no offscreen damage rolled simultaneously. Abstract fights use strength vs reserved infected, supply depletion and defense damage at coarse intervals; casualties bounded by actual residents, infected losses bounded by reserved count; survivors flee/hold, remaining horde rejoins landscape on resolution. Named NPCs not arbitrarily killed; protect quest-critical hubs and player-owned bases (player-away abstract destructive siege is a separate opt-in; default warn/hold at boundary or resolve non-destructive consequences). Never erase player's map/inventory. Reconcile damage only to settlement-owned eligible terrain, idempotent events; if not safe, record narrative and preserve map. Offscreen losses/supplies are persistent, not simulated twice on reentry. Large communities can survive when defenses/supplies prepared, setbacks reduce activity and future pressure.

## Tests and tuning

Run seeded scenarios small camp vs 150 quiet vs industrial residents, no hordes, rare mutated region, recently attacked camp, separate camps independent cooldown, quest refuge protection, player present/away transitions, save mid-siege, toggles old EOC exclusivity, group casualty conservation, waves cap, no spawn indoors or behind sealed structures. Track attacks/month, mortality, population growth and lasting impact independent of player. Balance until quiet communities can live and noisy huge ones face genuine danger without inevitable failure. All numerical models provisional.

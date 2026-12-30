# Survivor Network 4.0 — Regional communications reliability

- Range is 180 overmap terrain tiles, two Z-levels vertically; no reception below Z=-1. The receiver must remain powered, carried, awake, and able to hear.
- 12–20 deterministic daily regular slots, five-minute attempts for up to 20 minutes per slot. One report per regular slot across receivers, regions and saves. No queued replay outside a live window.
- Critical recorded danger, artifact, siege and evacuation observations may interrupt the schedule on a five-minute poll, subject to 15 minutes of silence since the previous report and one-hour danger cooldown. Ordinary chatter never bypasses the schedule.
- Four-hour landmark and routine observation, two-hour shortage, 30-minute chatter, one-hour danger cooldowns. Check-ins prefer unused lines and have both speaker and line cooldowns. No repeated claims from the same observation.
- Radio eligibility is independent of chores, factions and ordinary NPC missions. Real stationary, camp, specialist, independent and hostile survivors may broadcast; dead, fake, hallucinated, sleeping active, following, out-of-range and away-on-companion-mission NPCs cannot. Existing movement, meetup and settlement-census rules remain unchanged.
- Stable local rosters still have 6–10 slots, with real reachable contacts only; critical observations may come from outside the regular roster. Only the current and adjacent already-loaded overmaps are scanned. No generation, offscreen interior loading, forced spawning or map markers.
- Radio station selector exposes **Survivor network diagnostics (debug)** while debug mode is enabled. It shows loaded overmaps, reachable contacts, filters, current slot and last attempt. It neither sends a report nor consumes a slot.
- New optional save field `radio_last_slot` prevents duplicate regular reports after reload. Old saves default to no completed slot under the new schedule.
- Native tests cover daily cadence, live retries, cooldowns, save roundtrip and a powered receiver running for 24 hours with an independent stationary resident and chores disabled.

The number of ordinary reports is an opportunity budget, not a guarantee. A genuinely empty region may remain silent. The player receives no fabricated intel, map discovery, or historical transcript.

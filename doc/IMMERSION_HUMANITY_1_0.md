# Humanity 1.0 — NPC personalities, relationships and profiles

Base: development 24b508badd4f5341795dd4ddfd8c2f5031bf16d0.
This is an initial implementation of the eight-stage source audit. The native
NPC faction, opinion of the avatar, combat, jobs, trade, health and persistence
systems remain authoritative.

| Phase | Implementation |
| --- | --- |
| 1 | Stable identity-derived habits; no new player mutations or changes to character generation. |
| 2 | Bounded directed NPC-to-NPC affinity, keyed by native character ID; never overrides faction rules. |
| 3 | Four recent event records per contact and per-event cooldown; existing creature variables persist the ledger without a new save schema. |
| 4 | Local, audible optional chatter with actual nearby listeners; completed treatment, native on-hit attack hooks and conservative same-faction spare-food transfer. |
| 5 | Grief from confirmed, witnessed local deaths of known friends, not hallucinations or deaths prevented by EoCs. |
| 6 | Organized survivors unload earlier; bookworms and curious survivors get extra safe study opportunities. Uses native stockpile items and reading checks. |
| 7 | Themed NPC overview, selected skills, social, health, carried gear summary and native actions. Classic F8 and camp resident profile entry. |
| 8 | Policy regression suite and documentation. |

## Boundaries and compatibility

- Behavior is controlled by existing IMM_LIVING_WORLD. Profile follows existing
  IMM_INVENTORY_UI; F8 returns to the original action list. No new CI workflows.
- Contact cap 24, memory cap 4, affinity -100..100; malformed/oversized data
  is rejected or bounded. Old saves default to no contact history; habits are
  deterministically derived from ID, not rerolled or added to player traits.
- Social events run only on loaded NPCs and scan a radius-two tile neighborhood
  when safe and idle. The avatar's saved local chatter timestamp limits optional
  speech to once per 20 game minutes; NPC cooldowns vary by habit.
- Native speaker sound propagation, listener hearing, LOS, sleep, stealth,
  vehicle, danger and eligibility checks apply. No new map loads or offscreen
  simulation. Existing native warnings and missions are unchanged.
- Player opinion remains native. No private profile sections for untrusted NPCs.
  Exact medical details are delegated to existing native examination commands.
- Sharing is intentionally conservative: a known same-faction hungry ally,
  a kind donor with food reserves and native insertion without drop/wield
  fallback. No player inventory transfers or fabricated cooperation.
- Habits are descriptive where the existing native routine has no suitable
  behavior hook. Homebody/wanderer, disorganized, hardworking and laid-back
  are not a new roaming/job simulator. No unverified NPC-to-NPC combat rescue
  credit or ranged attack memory is assumed. No forced romances.
- The profile is a compact first version, not a copy of another game's UI.
  It does not replace dialogue, follower command trees or the vehicle menu.
  Inactive contact IDs are shown as unresolved survivors; no overmap fetch.

## Validation

Standalone (no engine linkage):
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -I src \
  tools/immersion_humanity_policy_test.cpp -o /tmp/humanity-policy-test
/tmp/humanity-policy-test
```
The standalone test passed normally and with address/undefined-behavior
sanitizers (LeakSanitizer disabled because the execution sandbox does not
support it). Morale JSON passes JSON syntax parsing. The existing Catch2
[immersion][humanity] regression is added for the next full engine build.

The source-only workspace lacks the full checkout, build prerequisites and
cached engine binaries. Full compilation, engine data loading, game
regressions, Windows packaging, manual UI/keyboard tests, actual in-game
item transfers, NPC pathfinding and long-running save/performance tests
remain unverified. Before promoting a build, run the native immersion suite
and manually test nearby idle survivors, failed/complete treatment, full
recipient pockets, non-allied survivors, sleep/combat interruption, grief,
save/reload and classic menu access. No existing build was started or changed.

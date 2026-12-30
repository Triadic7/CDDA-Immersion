# NPC Community & Reliability update

Base: development 5f58ed88e488cd40ee874688a38acc108b7af198.
Run 52671827910 compiled the game but failed to compile the regression
test due to unqualified `profession` (C2872). Qualify the Immersion enum.

## Changes
- Carry forward the local reliability draft: hunger/thirst-driven resource
  search, independent social encounters while the avatar sleeps, known independent
  survivors remain eligible, cached routes and persistent shortage/relocation
  checks, and bounded shelter excursions. Native safety and assigned tasks win.
- Shared resource storage uses actual tagged map items and a verified community
  home coordinate. It is not a player-managed zone UI or a virtual resource pool.
  Residents choose existing nearby shared piles when possible. Personal ownership
  stays valid for preexisting storage; no mass migration or deletion. A legacy
  nonempty personal pile may delay formation of a shared pile. No map loading.
  Only established nonhostile residents with matching home membership can
  retrieve communal items. No taking player/mission property or other unrelated
  piles. Existing native capacity and item transfer checks remain in effect.
- Safe donors can contribute surplus supplies to the community; preserve at
  least two food/water reserves. Water gifts use eligible whole bottles rather
  than loose liquids or arbitrary filled containers. Respect thirst priority,
  allow lower mutual trust in urgent situations, and preserve native edible checks.
- Preserve useful reading books; avoid repeating recent inspection targets;
  back off after failed stockpile routes. Safe hostile survivors may store
  items locally, but cannot start autonomous activity missions (these alter
  combat attitude), join communities or socialize. Native combat is preserved.
- Urgent water/meal activities are exempted from the blanket discretionary
  hunger/thirst cancellation, but actual danger/native orders still cancel them.
- NPC activity messages enabled by default: visible successful gifts, deposits,
  pickups from storage and finished book chapters. Native audible speech,
  ordinary consumption and existing water treatment/repair messages remain,
  avoiding duplicate lines and offscreen omniscience.

## Validation
Historical standalone tests: 896 six-hour task fixtures and 160 three-day
shared-environment fixtures. Their task effects and routes were modeled;
they did not execute game actors. The latter showed private ownership, no
ordinary bottled water gifts, failed supply competition, and hostile travel
without chores. New standalone shared-resource policy replay: 64 seeds,
conservation, reserve protection, token scoping, urgency and hostile gates
passed. Native regression test source added, not executed locally. Use the
Windows CI for actual engine compile and native test execution. Do not assume
gameplay success based on standalone replay.

## Remaining
Full zone-management UI, a single explicitly managed zone per settlement,
migration of old personal stockpiles, actual cooking from communal ingredients,
multiple shared tiles and blocked route recovery in a real map, hostile reading/
crafting with safe combat attitude restoration, persistent scarcity scavenging
and save/reload integration still require native playtesting and further work.
No fabricated supplies or additional distant simulation.

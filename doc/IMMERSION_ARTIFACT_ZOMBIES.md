# Artifact Zombies 1.0

Development base: 8d45e9e14da35d2a36f59d3c72b0ee1beb927aab.

The Zombie Diversity Expanded mod adds an extremely rare roaming zombie (weight 2
in the ordinary zombie group, whose base weights total roughly ten thousand).
The native evolution system uses half-lives of 90 and 135 days, subject to
world evolution settings. All three IDs have native monster descriptions and
two UltiCa appearances, chosen once per individual.

| Stage | Base HP | Base speed | Relic drop | Poor / average / good / exceptional given a drop |
| --- | ---: | ---: | ---: | --- |
| Artifact Zombie | 120 | 95 | 5% | 80 / 18 / 2 / 0% |
| Strange Zombie | 210 | 115 | 12% | 45 / 40 / 14 / 1% |
| Bizarre Zombie | 360 | 140 | 25% | 15 / 40 / 40 / 5% |

## Persistent individual powers

A saved nonzero seed selects appearance, a single drop roll, quality percentile,
and ordered sets of traits. Later stages preserve previous traits while adding
and strengthening powers. The artifact is an actual native relic item held by
the monster, not a separate randomized drop. Its native enchantment and spell
effects are generated from the same profile. Player activation of a recovered
artifact is intentionally not identical to an NPC or monster pulse: vanilla
artifact activation is authoritative. Native cooldown/charge mechanics remain
in place; negative and positive powers can coexist without balance filtering.

Positive traits: speed, strength, regeneration, armor, dexterity, perception,
vitality, radiation, teleportation, acceleration, electricity, paralysis,
stamina drain, mutation, light, darkness, mass, quiet movement, nether
manifestation, acid.

Negative traits: sluggishness, weakness, decay, fragility, dulled senses,
unstable attack timing, noise, erratic displacement, electrical discharge and
burden. Strength affects normal melee damage and bashing; paralysis, stamina
drain and mutation occur on damaging ordinary melee hits, not every special
attack. Armor, regeneration, vision, speed and weight use native enchantment
calculations; vitality affects the monster's maximum HP. Loaded monster pulses
use native map fields, audio events, and short-distance valid-tile movement.
Nether manifestations use the existing shadow monster and native summon
expiration; summoned creatures cannot spawn artifacts. The active pulse is
never simulated in unloaded terrain.

Only a single relic can be recovered from an original host. Its first death
consumes the drop opportunity even if the roll fails. A revived corpse retains
its visual identity but no longer manifests a bound relic, and any already
dropped relic remains ordinary physical loot. Native corpses, corpse inventory,
loot, evolution and save/load remain authoritative. Hallucinations do not
manifest powers, generate loot, or trigger radio sightings.

## Connected systems

NPCs account for dangerous artifact hosts in their existing combat threat
calculation. Actual loaded, visible hostile hosts can enter the existing
Survivor Network observation log (coordinate and danger priority); trusted
knowledge sharing and route avoidance recognize the new observation. Existing
settlement defense, retreat and safety AI can react through normal danger
assessment. This does not invent offscreen sightings, add a new global horde
simulation, create a dedicated settlement defense system, or expose precise
artifact effects/drop quality through radio. Electrical effects use the
existing humming/electric sound variant. Native monster descriptions are
available through the existing monster information interface.

## Verification

Standalone policy regression: compile
`g++ -std=c++17 -O2 tools/immersion_artifact_sim.cpp -o /tmp/artifact_sim`
and run it. It tests 200,000 seeds across 600,000 profiles, retained traits,
appearance, drop-roll continuity, rarity, quality distribution and all 30 traits.
It passed locally; observed drop percentages were 5.0625%, 12.0735% and
25.1565%. JSON parsed and six nonempty 32x64 RGBA sprite cells verified.
Native Catch2 regressions exercise the real relic, save round-trip, continued
evolution and spent-host behavior; full engine compilation and runtime tests
require Windows CI or a complete local source/build environment. Manual testing
should examine every sprite, each field and spell, movement occupancy,
NPC observations and the physical corpse loot/revival path.

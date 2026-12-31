EVERYDAY CATACLYSM — ZOMBIE DIVERSITY EXPANDED (stable 0.I)
Extract this folder to data/mods, enable in world creation. 24 new
zombies: 14 variants on existing evolution branches and 10 occupational
shamblers. Existing upgrade paths stay available. Professions appear in
existing worker, civilian, park, grocery and school groups as appropriate;
not exclusively in a single location type. No new wound mechanics.
Frostlung/scaldskin use the existing cold/hot fields, Lantern uses the
dazzling field, Ravel uses webbing. Scree uses a two-tile stretching
attack, not a new projectile. No guaranteed high-value drops.
Version 1.1: 24 original gritty sprite designs in a 32x64 atlas,
with 8px ground clearance, aimed at UltiCa (also enabled for Chibi Ultica).
Vanilla looks_like fallback remains for other tilesets. All gameplay
content is unchanged. Static data/ID validation only;
game runtime and balance still need testing.
zombie heelhook: The legs of this corpse have withered into useless cords. Its overlong fingers rake the ground, curling around anything that comes within reach. It seems to favor your ankles.
zombie ravel: Shreds of gray skin hang from a flattened body, woven into translucent strands that drape over its shoulders and trail behind its fingers. The strands catch on the floor and cling to it like old glue.
zombie ballast: The swollen torso of this corpse hangs between two thick, bowed legs. Heavy folds of flesh sway almost independently as it advances. It looks more like an obstruction than a creature built for pursuit.
zombie rampart: An immense torso braced by legs as thick as tree trunks. Its forearms have spread into heavy slabs of callused flesh. It lurches toward you with both arms raised like a warped barricade.
zombie frostlung: A pallid corpse with an enormous ribcage. Frost clings to the cracks around its mouth, and a faint cloud of cold vapor escapes with each convulsive heave of its chest.
zombie rimehide: Pale crusts of ice have formed across its slack skin, especially around the swollen chest. Every movement sheds small flakes, and the air immediately around it feels unnaturally cold.
zombie pitchgut: Black, viscous liquid wells up through seams in its distended abdomen. Each drag of its feet leaves a tacky smear behind the corpse.
zombie grout: Its work clothes have been incorporated into a chalk-colored crust over its torso. Powder drifts from the creases of its limbs as it moves, clouding the air close to the body.
zombie scree: Angular ridges protrude through its ash-gray skin. Its arms are grotesquely elongated, dangling near the ground and sweeping in broad, ponderous arcs that scatter dust wherever they strike.
zombie lantern: Light pulses through the translucent skin of this corpse in irregular bursts. Its eyes are lost behind two white patches of tissue, and the glare is unpleasant to look at directly.
zombie glassbone: Its bones have grown into a thin lattice of angular, almost translucent protrusions. It moves with an uncanny lightness, each step accompanied by the sound of cracking glass.
zombie rivet: Small corroded knobs are clustered over this corpse's wrists, shoulders and spine. Bare skin between them remains soft. Its arms swing awkwardly under the additional weight.
zombie scaldskin: The melted fabric across its chest is mottled with patches of bright red tissue. Waves of warm air ripple immediately around it, and its ruined mask seems fused into the flesh.
zombie kiln: This corpse is broad, bowed and coated in a dark crust of fused fabric. Orange light shows through cracks in its swollen chest. Heat radiates from it in steady, oppressive waves.
sanitation worker zombie: A corpse in a stained reflective vest and filthy work gloves. Clumps of old refuse cling to the material, and its face is barely recognizable beneath the grime.
groundskeeper zombie: A weathered corpse in torn outdoor work clothes. Grass and dried leaves are caught in the seams of its trousers, and its boots are caked with old mud.
welder zombie: The raised face shield on this shambling corpse is streaked with soot. Scorched work clothes hang loosely over its wasted shoulders.
postal worker zombie: A corpse dressed in the faded remains of a postal uniform. A torn mail satchel hangs uselessly from one shoulder, dragging against its leg as it walks.
road worker zombie: Tattered strips of fluorescent fabric stand out against a filthy hard hat and scuffed work boots. It looks as though it wandered away from a road crew.
baggage handler zombie: A shambling corpse in a dark work uniform and torn high-visibility vest. A useless identification badge still hangs from its chest.
warehouse worker zombie: Its work gloves are torn at the fingertips and the knees of its uniform are badly scuffed. The remains of a worn lifting belt slump around its abdomen.
line cook zombie: The stained remains of a white kitchen coat and a torn apron cover this corpse. A crumpled cap remains perched on its matted hair.
logger zombie: Damp flannel hangs from its shoulders, and thick work trousers are ripped open at the knees. Mud and bark cling to its heavy boots.
janitor zombie: A decayed figure in a faded work jumpsuit. One trouser leg is soaked with a dried stain, and a loose key-ring clip swings from its belt.

ARTIFACT HOSTS (native Immersion engine)
The rare Artifact Zombie -> Strange Zombie -> Bizarre Zombie line has
independent randomized monster powers and native procedural artifact loot.
The monster does not consume its loot artifact's enchantments. Both are
stored for the host; death attempts the existing 5/12/25% drop roll.
On evolution the loot retains its form and gets a new native relic roll at
the destination tier budget, while selected host traits persist and grow.

artifact_zombies.json is the extension point:
- artifact_profile.abilities: arbitrary unique IDs, positive or negative.
  Set enchantments using CDDA enchantment modifier IDs and per-power
  add/multiply values. monster_modifiers uses MELEE_SKILL, DODGE, STABILITY,
  GRAB, BASH, FOOTSTEP and MAX_HP_PERCENT per-power additions.
- pulse: periodic field, emission, self_damage, sound, teleport or summon.
  interval_seconds, one_in, base + per_power * trait magnitude, cap, radius,
  radius_threshold and duration_seconds set action parameters.
- on_move: a field or emission on the vacated tile. Water is a cosmetic
  noncollectible field, not an infinite source of drinking water.
- on_hit: effect, stamina, sleepiness or mutation; one_in controls chance.
- native_attacks: names from the monster's normal special_attacks list.
  Add registered native attacks, or standard JSON monster attack objects,
  using the base monster's extend.special_attacks. Normal cooldown and
  targeting behavior still applies; only rolled candidates are eligible.
- artifact_rules: tier, trait counts, quality thresholds, drop chance,
  native relic_procgen_data ID and resonance budget range, max_attributes,
  max_negative_power. Actual resonance can overshoot/undershoot its target
  due to native generation. Roll slots are deterministic binary RNG draws.
- generation / introduced: append new abilities and increment the profile
  generation; mark new entries introduced at that generation. Saved hosts
  keep their generation and existing seeded choices. Preserve previous
  ability order/IDs to avoid altering existing profiles.
No artifact item IDs or individual monster power names are required in C++.
The water field uses a vanilla field visual fallback.

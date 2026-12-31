EVERYDAY CATACLYSM 11 — SPECIALIST SURVIVORS (stable 0.I)
Extract specialist_survivors into data/mods and enable Everyday Cataclysm:
Specialist Survivors in a new world. Standalone; prior mods not required.

Eight recruitable specialist NPC types, each with unique introduction, background,
profession dialogue and one native item-delivery recruitment mission:
  Field Medic: firstaid 5, survival 2, speech 2, dodge 1; quest: three bandages.
  Vehicle Mechanic: mechanics 5, fabrication 2, driving 3, bashing 2, melee 1; quest: an adjustable wrench.
  Electronics Technician: electronics 5, mechanics 2, computer 2, fabrication 2; quest: a soldering iron.
  Carpenter: fabrication 5, survival 2, mechanics 2, bashing 2, melee 1; quest: a hammer.
  Trail Scout: survival 5, dodge 3, melee 2, bashing 1, firstaid 1; quest: a pair of binoculars.
  Grower: survival 4, cooking 2, fabrication 2, mechanics 1; quest: a trowel.
  Camp Cook: cooking 5, survival 2, firstaid 1, speech 2; quest: a cooking pot.
  Clothing Repairer: tailor 5, fabrication 2, survival 2, speech 1; quest: a sewing kit.


Each NPC gets a random normal name and a role suffix. They are not globally
unique named story characters. They start with simple clothes, backpack, stick
and a few everyday supplies, not professional toolkits or guns. On completing
their mission, the required item(s) are consumed by the native mission system
and the specialist joins as a normal follower, with standard follower dialogue.
They can use native follower/camp systems and teach applicable skills where the
game supports it; there is no new autonomous crafting, healing or farming AI.
No special cash/item reward and no generic random missions assigned by this mod.

Four rare optional worldgen shelter types, each max 0–1 per overmap; each
individual shelter has one occupant from two equally weighted alternatives:
  Occupied relief shelter: medic or clothing repairer.
  Survivor repair shed: vehicle mechanic or electronics technician.
  Woodland survivor holdout: carpenter or trail scout.
  Survivor garden shelter: grower or camp cook.
These have matching roofs, modest furnished rooms and almost no loose loot.
They are visible on the overmap once discovered. Initial static zombie generation
is suppressed for these shelters through the standard SAFE_AT_WORLDGEN flag;
the surrounding world and later threats remain normal. No guaranteed placement.
Existing generated areas are unchanged.

Uses vanilla equipment and Chibi Ultica sprites. Verified static JSON IDs,
skill/proficiency prerequisites, recruitment mission links, map dimensions,
reachable NPC placement, and stable source mission-consumption behavior.
Not playtested in the running game; native dialogue/camp behavior not modified.

# Attachment loot and balance

**Status: mapgen loot implementation present; distribution and gameplay tests pending.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. All proposed identifiers and numbers are design contracts subject to implementation and tests; do not use new JSON keys in playable mods until enabled by the engine.

## Probability contract

Eligible initial naturally generated weapon only, default **1%** any modification. First attachment tier is selected jointly with the initial successful roll (unconditional percentages):

| Rarity | Chance per eligible weapon | Conditional if modified |
| --- | ---: | ---: |
| common | 0.70% | 70% |
| uncommon | 0.20% | 20% |
| rare | 0.09% | 9% |
| exceptional | 0.01% | 1% |
| no modification | 99.00% | — |

Rare plus exceptional = 0.10% overall. Use a single integer draw 0..9999 (70/20/9/1 outcomes; 9900 no modification). Then conditional 10% continuation after each installed mod until four or eligible slots exhausted. Uncapped distribution: +1 0.900%, +2 0.090%, +3 0.009%, +4 0.001%. A weapon with fewer than four slots stops early; resulting frequencies differ. Additional slots use common/uncommon-only weighted draws by default (e.g. 80/20) so the first-roll rare budget is not inflated by continuation. If requested rarity has no compatible candidates, stop or fall back to lower rarity (never reroll upward); never retry failed first rolls. The actual rare rate can only decrease for ineligible items. Use eligible/available slots as denominator in tests, and state this cap. Higher odds at specialist vendor/workshop groups may be opt-in and capped at 3% total with rare + exceptional still <=0.10% absolute unless a special authored unique weapon explicitly overrides, documented.

## Eligible contexts and audit

- Initial world/item-group spawns from natural loot, specifically tagged NPC stock and weapon drops only if designed; never crafting output, debug spawn, loading, handling, serialization, stack split, trading, or repeated map activation. Existing weapons remain stock unless player installs parts.
- Source [src/item_group.cpp:193](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/item_group.cpp#L193) constructs leaf items and also recursively creates nested groups; [src/item_group.cpp:496](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/item_group.cpp#L496) applies explicit item modifiers. Add scoped spawn context and a single roll per final eligible leaf after authored modifiers; do not simply roll on every item constructor or every recursive call. [src/mapgen.cpp:3011](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/mapgen.cpp#L3011) places group loot via map::place_items; [src/mapgen.cpp:7424](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/mapgen.cpp#L7424) invokes item_group::items_from in map loot. Audit direct mapgen spawn, monster death, trader restock and crafting separately; explicitly disable unknown contexts. Save a generation marker only when necessary; ensure marker does not affect ordinary stacking inadvertently.
- Integrate into existing groups by reviewed item-group additions, not global inventory scans. Existing item-group spawn weights are relative weights, NOT percentages unless an isolated distribution has known denominator. Preserve existing distributions and uniqueness.
- Authored weapons with predefined attachments do not roll random additions unless explicitly allowed; respect item blacklist, mod dependencies and profiles.

## Loose loot

Suggested starting probability of at least one attachment on an eligible container/loot opportunity, not an item group weight: general garage/hardware 2–5%, sporting/hunting 3–8%, blacksmith/shop supply 5–12%, museum/mansion 1–4%, military equipment stores 2–5%, lab specialist 0.5–2%. If opportunity succeeds choose 1 item most of the time, 2 only in deliberate stock crates. Common 65–75%, uncommon 20–30%, rare 3–8%, exceptional <=1% of those successful draws. Avoid unrelated rooms, generic zombie pockets and magic availability in ordinary houses. Survivor workshops/traders may sell or craft basic parts; rare gear should have location/skill tradeoffs rather than be mandatory. Audit overlap with Lost Prototypes, No Hope and all optional mods. 
- Hardware/garage: cheap grips, collars, straps; sports/hunting: bat/knife grips and caps; blacksmith: heads, blades, guards, shafts; museums: uncommon historical parts; military: specialist grip/knife components; survivor settlements: crafted/salvaged; labs: exceptional materials only with context.
- Spawn parts using standard item IDs and loot groups, not guaranteed full upgraded weapons. Do not duplicate recipe resources when removing a mod. Crafting basic parts optional and balanced against ordinary stock weapons.

## Tests

Use seeded tests for exact boundaries and distribution tests on >=1,000,000 eligible rolls (expect ~10,000 modified, ~900 rare and ~100 exceptional before incompatibility; tolerate random sampling using binomial intervals, test deterministic fixtures for rare cases). Test nested item groups, no eligible mods, authored mods, calendar time change, save/reload, merchant restock as new inventory only, no re-roll on pickup. Track opportunity rates separately from loose loot counts. Use item_group_test.cpp, item_spawn_test.cpp and new fixed-seed tests. Document observed rates by biome/location and compare vanilla loot value; rebalance without changing stock weapon stats.

## Implemented v1 scope

`spawn_flags::natural_melee_attachments` is explicitly set at existing mapgen item-group call sites only. The outer `Item_spawn_data::create` wrapper performs a single roll for each eligible final item, after nested group creation, modifiers and packing, with no rolls for maximized debug checks, mission items, already modified weapons, direct constructors, ordinary crafting, pickup or save loading. Nested containers discard an upgrade if mass or volume grows, so actual rates cannot exceed the stated targets. Non-mapgen NPC vendors, monster drops and direct/debug item spawning have not been opted in. No seeded million-roll benchmark has been executed yet. Missing rarity candidates stop rather than reroll upward. Rare budget first roll 0.09% rare + 0.01% exceptional; additional slots only common/uncommon with 10% continuation, hard cap four.

Loose part groups are isolated one-item weighted distributions: 70 common / 24 uncommon / 5 rare / 1 exceptional when all tiers are available. Reviewed existing vanilla groups: tools_blacksmith (+60 relative weight), tools_hunting (+16), tools_mechanic (+25), metal_workshop (+22), and collection entries tools_workshop (4%) and tools_toolbox (2%). Distribution weights are not literal chances. The actual nearby loot rate depends on mapgen and item spawn rate; no new loot guarantees. Parts may overlap with existing shop stock because these are standard item groups; only naturally map-generated weapons receive random installed parts. No new recipes or scripted NPC traders yet.

# Melee weapon profiles and content

**Status: v1 profiles and catalog implemented; runtime verification pending.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. See actual schema below; the earlier conceptual MELEE_ATTACHMENT object is not a standalone JSON type.

## Profiles

| Profile | Slots | Notes |
| --- | --- | --- |
| sword | grip, pommel, blade, guard, optional edge treatment | straight/curved and size tags; blade replacement count one |
| knife | grip, blade, optional pommel/guard | integral handles may exclude replacement |
| axe | grip, shaft, head, optional end_cap | only appropriate detachable heads |
| spear | grip, shaft, head, end_cap, optional guard | reach preserved unless explicit tested changes |
| hammer | grip, shaft, head, optional end_cap | tool functionality remains |
| bat | grip, end_cap, striking_surface | no separate blade/head slot |
| mace | grip, shaft, head, end_cap, optional guard | alternative head profiles |
| crowbar | grip only | integral steel bar, no stock pommel |
| improvised_club | grip, striking_surface, optional end_cap | evaluate actual construction |
| misc | none unless explicitly assigned | no heuristic for furniture/food/guns as melee tools |

Canonical slots: grip, pommel, end_cap, blade, head, guard, shaft, striking_surface, retention, reinforcement, edge_treatment. Pommel/end_cap mutually exclusive by default; blade/head similarly. A grip wrap may be a modification even if stock grip is integral. Retention, reinforcement and edge treatment optional only when meaningful; one per slot, no unrestricted slot creation.

## Assignment and compatibility

Add one reusable profile per family, inherited in item type definitions; explicit opt-out, override/exclusions and required construction tags. Profile assignment precedence: explicit disabled > explicit profile/slot overrides > inherited profile > audited conservative family mapping > none. Do not infer from display name or every wieldable object; `is_maybe_melee_weapon` ([src/item.h:394](https://github.com/Triadic7/CDDA-Immersion/blob/51be254022262f2f371261c3e871b62b1af7192d/src/item.h#L394)) is a heuristic, insufficient. Audit item IDs under data/json/items/melee as well as relevant tool/weapon and mod definitions. Assign to common abstract parents when safe; otherwise explicit assignments for exceptions. Record audit list and unclassified items; no forced profile on integral/odd weapons, ranged weapons, powered chainsaws or artifacts without explicit approval. Modded weapons without profiles remain fully usable and unmodified.

Future schema sketch (non-runnable; field names not accepted yet):
```json
{
  "id": "imm_example_sword",
  "melee_attachment_profile": "sword",
  "melee_attachment_slots_exclude": ["edge_treatment"],
  "melee_attachment_tags": ["sword_medium", "replaceable_blade"]
}
```
Future standalone attachment definition sketch (conceptual, not an existing JSON type):
```json
{
  "type": "MELEE_ATTACHMENT",
  "id": "imm_grip_leather",
  "slot": "grip",
  "compatible_profiles": ["sword", "knife", "axe", "spear", "hammer", "bat", "mace", "crowbar", "improvised_club"],
  "rarity": "common",
  "effects": {"attack_moves_multiplier": 0.97}
}
```
The engine must define and document actual loader schema/units before content authors use it. Parent defaults, unknown tags, duplicate lists and malformed values must be validated. Prefer stable IDs with `imm_` prefix; never rename them without migrations.

## Original catalog plan: 80 content targets

The names below are game items, not real construction recipes. Each needs an item ID, profile/tags, one slot, bounded stats, rarity, location groups, game skill/tool/time metadata and optional Ultica sprite. End caps and pommels share their content budget but use distinct compatibility.

| Category | Count | Candidate variants |
| --- | ---: | --- |
| Grips | 12 | cloth, tape, cord, leather, padded leather, rubber, textured rubber, shaped hardwood, checkered wood, cork, textured polymer, ergonomic polymer |
| Pommels/end caps | 10 | plain steel, brass balance, weighted, lightweight, reinforced striking, spiked, rounded, flanged, retention, low-profile cap |
| Blades | 12 | service steel, hardened, lightweight, chopping, thrusting, broad, narrow, corrosion-resistant, balanced, salvaged, historical, precision-forged |
| Heads | 12 | standard replacement axe, heavy axe, light axe, durable axe, hammer, flat striking, light striking, flanged mace, rounded mace, studded, spear, precision spear |
| Guards | 6 | plain cross, reinforced cross, knuckle, compact, curved, low-profile |
| Shafts | 8 | wooden, hardwood, flexible wood, reinforced wood, fiberglass, light alloy, steel, balanced |
| Striking surfaces | 8 | steel band, reinforced collar, small studs, blunt plate, rounded surface, roughened, heavy band, spiked surface |
| Retention | 4 | cord loop, leather loop, cloth strap, quick-release |
| Reinforcement | 8 | reinforced joint, metal sleeve, protective collar, shank support, shock pad, corrosion finish, edge polish, reinforced fitting |

The edge treatment variants can be allocated from the reinforcement budget to retain 80 total. No duplicate variants that only change name; stock-like replacements need an explicit meaningful trade or remain cosmetic fallback. Exotic prototypes excluded by default. See [melee rules](MELEE_ATTACHMENTS.md), [loot](LOOT_BALANCE.md).

## Actual schema for future mod generation

Host item JSON accepts `melee_attachment_profile` (one of sword, knife, axe, spear, hammer, bat, mace, crowbar, improvised_club; empty string opts out), `melee_attachment_tags` (array of strings), and `melee_attachment_slots_exclude` (array of canonical slot strings). These inherit through copy-from; arrays replace when explicitly specified. Primary part fit requires matching tag where specified; avoid fitting fake, integral or powered equipment. Use the actual base copy-from profiles rather than re-declaring on every variant. Slots are resolved in `itype::melee_slots()`. The v1 profile/slot assignment audit includes improvised_club: 23, bat: 5, axe: 16, hammer: 12, mace: 12, sword: 118, knife: 46, spear: 48, crowbar: 4 concrete definitions across the reviewed files (static resolution, not engine-tested).

Parts are ordinary stable `ITEM` definitions with a `melee_attachment` object. Example from the actual catalog:

```json
{
  "type": "ITEM",
  "id": "imm_melee_tape_wrap",
  "name": {
    "str": "taped grip wrap"
  },
  "description": "A salvaged or purpose-made taped grip wrap for compatible melee equipment. It changes only the weapon's handling or combat properties when fitted.",
  "category": "spare_parts",
  "symbol": ";",
  "color": "light_gray",
  "material": [
    "plastic"
  ],
  "weight": "35 g",
  "volume": "40 ml",
  "price": "12 USD",
  "price_postapoc": "2 USD",
  "looks_like": "plastic_chunk",
  "melee_attachment": {
    "slot": "grip",
    "profiles": [
      "sword",
      "knife",
      "axe",
      "spear",
      "hammer",
      "bat",
      "mace",
      "crowbar",
      "improvised_club"
    ],
    "rarity": 0,
    "moves_percent": -3,
    "weight_grams": 15,
    "volume_ml": 5,
    "install_seconds": 30,
    "fabrication": 0,
    "tool_quality": "CUT"
  }
}
```

- Required: slot, profiles. Optional: fit_tag; rarity (0 common, 1 uncommon, 2 rare, 3 exceptional), bash/cut/stab integer deltas (-5..5), hit (-1..1), moves_percent (-10..10), weight_grams (-500..500), volume_ml (-250..250), install_seconds (1..1800; built-in catalog <=180), fabrication (0..10), tool_quality (valid stable quality ID or empty). Do not use count-by-charges or nested containers for components. Use integer gram/mL/price strings for regular item fields. Each fitting is a stock-component replacement delta, not the entire stand-alone object's mass. No arbitrary techniques or effect scripts in v1. Existing item IDs and fit tags are stable authoring contracts.
- Fit tags in this catalog: axe_head_large, axe_head_small, blade_curved_long, blade_curved_medium, blade_knife, blade_straight_long, blade_straight_medium, hammer_head_large, hammer_head_small, mace_head, shaft_long, shaft_short, spear_head. Assign only when compatible with the actual fictional host. For example a crowbar has grip only; bats cannot accept blades; a curved large sword cannot accept a medium straight blade.
- Catalog: `data/json/items/melee/immersion_attachments.json`, groups: `data/json/itemgroups/immersion_melee_attachments.json`. Use these groups for future compatible locations. Existing fallback sprites via looks_like; new sprites optional. When adding content ensure compatible concrete hosts, one part per slot, meaningful tradeoffs, and preserve stock balance. The old sketch is superseded by this section.

### Actual 80-part ID index

| ID | Slot | Rarity | Required fit |
| --- | --- | --- | --- |
| `imm_melee_cloth_wrap` | grip | common | — |
| `imm_melee_tape_wrap` | grip | common | — |
| `imm_melee_cord_wrap` | grip | common | — |
| `imm_melee_leather_wrap` | grip | common | — |
| `imm_melee_padded_leather` | grip | uncommon | — |
| `imm_melee_rubber_grip` | grip | common | — |
| `imm_melee_textured_rubber` | grip | uncommon | — |
| `imm_melee_hardwood_grip` | grip | common | — |
| `imm_melee_checkered_wood` | grip | uncommon | — |
| `imm_melee_cork_grip` | grip | uncommon | — |
| `imm_melee_polymer_grip` | grip | rare | — |
| `imm_melee_ergonomic_grip` | grip | exceptional | — |
| `imm_melee_steel_pommel` | pommel | common | — |
| `imm_melee_brass_pommel` | pommel | uncommon | — |
| `imm_melee_weighted_pommel` | pommel | uncommon | — |
| `imm_melee_light_pommel` | pommel | rare | — |
| `imm_melee_rounded_pommel` | pommel | common | — |
| `imm_melee_steel_end_cap` | end_cap | common | — |
| `imm_melee_spiked_end_cap` | end_cap | rare | — |
| `imm_melee_flanged_cap` | end_cap | uncommon | — |
| `imm_melee_retention_cap` | end_cap | common | — |
| `imm_melee_low_profile_cap` | end_cap | uncommon | — |
| `imm_melee_knife_service_blade` | blade | common | blade_knife |
| `imm_melee_knife_precision_blade` | blade | exceptional | blade_knife |
| `imm_melee_knife_broad_blade` | blade | uncommon | blade_knife |
| `imm_melee_straight_service_blade` | blade | common | blade_straight_medium |
| `imm_melee_straight_thrust_blade` | blade | uncommon | blade_straight_medium |
| `imm_melee_straight_precision_blade` | blade | exceptional | blade_straight_medium |
| `imm_melee_long_service_blade` | blade | common | blade_straight_long |
| `imm_melee_long_balanced_blade` | blade | rare | blade_straight_long |
| `imm_melee_curved_service_blade` | blade | common | blade_curved_medium |
| `imm_melee_curved_chopping_blade` | blade | uncommon | blade_curved_medium |
| `imm_melee_long_curved_blade` | blade | common | blade_curved_long |
| `imm_melee_long_curved_precision` | blade | rare | blade_curved_long |
| `imm_melee_hatchet_head` | head | common | axe_head_small |
| `imm_melee_light_hatchet_head` | head | uncommon | axe_head_small |
| `imm_melee_heavy_axe_head` | head | uncommon | axe_head_large |
| `imm_melee_precision_axe_head` | head | exceptional | axe_head_large |
| `imm_melee_flat_hammer_head` | head | common | hammer_head_small |
| `imm_melee_light_hammer_head` | head | uncommon | hammer_head_small |
| `imm_melee_heavy_hammer_head` | head | uncommon | hammer_head_large |
| `imm_melee_rounded_mace_head` | head | common | mace_head |
| `imm_melee_flanged_mace_head` | head | rare | mace_head |
| `imm_melee_studded_mace_head` | head | uncommon | mace_head |
| `imm_melee_service_spear_head` | head | common | spear_head |
| `imm_melee_precision_spear_head` | head | rare | spear_head |
| `imm_melee_cross_guard` | guard | common | — |
| `imm_melee_reinforced_guard` | guard | uncommon | — |
| `imm_melee_knuckle_guard` | guard | uncommon | — |
| `imm_melee_compact_guard` | guard | common | — |
| `imm_melee_curved_guard` | guard | rare | — |
| `imm_melee_low_profile_guard` | guard | rare | — |
| `imm_melee_wood_short_shaft` | shaft | common | shaft_short |
| `imm_melee_hardwood_short_shaft` | shaft | uncommon | shaft_short |
| `imm_melee_flex_short_shaft` | shaft | uncommon | shaft_short |
| `imm_melee_alloy_short_shaft` | shaft | rare | shaft_short |
| `imm_melee_wood_long_shaft` | shaft | common | shaft_long |
| `imm_melee_reinforced_long_shaft` | shaft | uncommon | shaft_long |
| `imm_melee_fiberglass_long_shaft` | shaft | rare | shaft_long |
| `imm_melee_balanced_long_shaft` | shaft | exceptional | shaft_long |
| `imm_melee_steel_band` | striking_surface | common | — |
| `imm_melee_reinforced_collar` | striking_surface | uncommon | — |
| `imm_melee_stud_surface` | striking_surface | uncommon | — |
| `imm_melee_blunt_plate` | striking_surface | common | — |
| `imm_melee_rounded_surface` | striking_surface | common | — |
| `imm_melee_rough_surface` | striking_surface | common | — |
| `imm_melee_heavy_band` | striking_surface | uncommon | — |
| `imm_melee_spiked_surface` | striking_surface | rare | — |
| `imm_melee_cord_loop` | retention | common | — |
| `imm_melee_leather_loop` | retention | common | — |
| `imm_melee_cloth_strap` | retention | common | — |
| `imm_melee_quick_release` | retention | rare | — |
| `imm_melee_reinforced_joint` | reinforcement | common | — |
| `imm_melee_metal_sleeve` | reinforcement | uncommon | — |
| `imm_melee_protective_collar` | reinforcement | common | — |
| `imm_melee_shank_support` | reinforcement | uncommon | — |
| `imm_melee_shock_pad` | reinforcement | uncommon | — |
| `imm_melee_reinforced_fitting` | reinforcement | rare | — |
| `imm_melee_edge_polish` | edge_treatment | common | — |
| `imm_melee_precision_edge` | edge_treatment | rare | — |

# Melee weapon profiles and content

**Status: proposal, not implemented by this documentation.** Source audit: `51be254022262f2f371261c3e871b62b1af7192d` (development); upstream baseline `588986c1f8542ca74b7efd8ffd84594ff065b6de`. All proposed identifiers and numbers are design contracts subject to implementation and tests; do not use new JSON keys in playable mods until enabled by the engine.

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

## Planned initial catalog: 80 content targets, not implemented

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

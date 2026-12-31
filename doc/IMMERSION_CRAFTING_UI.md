# Immersion crafting 1.0 — opt-in preview

Enable **Immersion crafting (preview)** next to the inventory option in Tilesets.
Both use the configured monospace font, active tileset icons, shared category
palette, black background and resizable columns. F8 or the vanilla-menu button
returns to the existing crafting screen without switching game rules. Camp
crafting and inventory-overridden special crafting remain vanilla.

The recipe list retains native category/subcategory tabs, recipe group
expansion, unread and favorite state, search, batch, related recipes and crafter
selection. The requirements column displays native availability, skill, time,
failure chances and alternative requirements. Result details are the original
iteminfo output, grouped by the actual iteminfo type; ASCII illustrations can
be expanded independently. The craft button uses existing confirmation,
container availability, skills, lighting and the normal crafting activity.

## Prerequisites

For a missing recipe, expand **Craft missing components** to find known
currently craftable component recipes, including candidates found recursively
through up to five levels. Choose a candidate to produce a single native craft
and revisit the target recipe. This is a guided one-step planner, **not** an
automatic multi-recipe queue: candidate lists do not reserve shared materials,
solve every combination of alternatives, or promise completion of the final
recipe. Recheck after each step. The native engine enforces container
eligibility and availability before crafting. No automatic actions are
performed merely by opening the planner.

## Verification

The Windows CI workflow runs existing Immersion data/audio/architecture checks
and native smoke tests (including pocket and ammunition conservation) and the
new body-coverage regression. Native GUI rendering and mouse interaction still
need hands-on testing. Sidebar is unchanged. No save or recipe simulation
format changes are introduced by this preview.

## 1.1 follow-up
The crafting and inventory previews share configurable accent colors. Native actions and category colors remain intact. The existing prerequisite selection is a one-step helper, not a fully automatic recursive chain. NPC workbench selection now preserves an explicit target rather than replacing it with a nearby preferred bench.

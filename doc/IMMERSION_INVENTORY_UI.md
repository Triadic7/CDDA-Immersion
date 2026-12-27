# Immersion inventory 1.4 — opt-in preview

Enable **Immersion inventory (preview)** in the tileset options. Keyboard inventory
and pickup open the new three-panel inventory. Mouse-targeted pickup, pickup-all,
advanced inventory, specialized selectors and the vanilla menus remain available.
The new window has no title bar, is centered at 90% width and 85% height by default,
and uses the configured native CDDA monospace font and twice-height rows. The bottom
Options popup remembers width and height; the three columns remain independently resizable.

## Interaction

- Inventory and Environment default to **Containers**, which shows actual items directly
  under the clothing, bag, corpse, or other physical container. Nested containers
  remain expandable. Empty internal pockets are not displayed. Select **Pockets (advanced)**
  to see each individual numbered pocket, its capacity and its contents. Both views
  operate on the same backing item locations. Worn keeps the clothing and wielded list;
  hover equippables for native coverage and layer information, and storage items for capacity.
- Each panel offers its own filter, order, expand/collapse and select/clear actions.
  Inventory and Environment can also display categories or a flat list independently.
  Search looks inside collapsed roots. Equipment shows layer labels;
  environment shows ground/vehicle source and relative tile coordinates.
- Identical non-charge, non-container items at the same source or in the same pocket
  can display as one counted row. Selection represents the real item locations.
  Quantity 0 means all; a positive quantity limits a single selected stack.
- Mark rows with a checkbox, sweep across checkboxes with left mouse held, Ctrl-click
  to toggle and Shift-click to mark a range. Drag from a marked row to move the
  selected items in that panel. Selection of a container takes precedence over
  selection of its children.
- Drag an item or a marked group onto a **container** to automatically choose an
  eligible pocket for each item at delivery, or directly onto a **named storage pocket**
  in advanced view to select it precisely. The existing insertion activity validates reach, item ownership, pocket
  whitelist/blacklist, volume, weight, length, parent capacity, liquids/spillage,
  sealed/restricted containers and cycles. It removes source items only after
  successful insertion. Charges can be partially transferred when space is limited.
  Other rejected items stay where they were. Exact insertion into a magazine well
  or ammo magazine must use native reload instead. Items owned by other factions
  require the normal pickup path; nested moves may conservatively reject capacity
  when the source and target share an already-full enclosing container.
- Drag nearby items to inventory without a specific pocket to use native pickup;
  drag carried items to environment to drop them at the player's feet. Wear or wield
  individual items using the normal configured keybindings or the context buttons.
- **Take all** selects the immediate contents of a corpse or container, including
  clothing and bags with their contents; **Take contents** recursively selects accessible
  leaves; **Take magazine ammo** takes reachable ammo in unsealed magazine pockets.
  **Unload all** invokes native container unloading; **Unload magazines** schedules
  a native batch for marked carried magazines or their accessible containers;
  cancellation stops later magazines. Liquid handling remains in the vanilla menu.
- After a transfer, the same inventory session is resumed by the native menu
  continuation once the activity finishes. Instant or rejected actions reopen
  immediately. This deliberately does not block normal world ticks, movement costs
  or interruption checks. If the player moves or dies, the continuation is discarded.
  Filter, selection, expansion and scroll state survive these transfers where the
  original item locations survive. On ordinary close/reopen, **Remember inventory layout**
  retains expansion, active panel and scroll for still-valid item locations during
  the running game. Checked transfer selections are intentionally cleared on manual
  reopen. Width, height, panel proportions, view modes, sort, filters and details
  persist in world UI state. The latest native game message is visible in the footer.
- Native colored item names/condition markers and actual active tileset sprites are
  rendered in the left-hand slot of each item row, including nested contents.
  Missing atlas entries stay blank, rather than substituting unrelated icons.

## Validation and limitations

Windows CI checks all existing data, soundpack and architecture, then builds and runs
the native Immersion smoke tests including exact-pocket insertion, failed/disabled
pocket rejection, cancellation, recursive transfer and magazine conservation.
Changed C++ requires one new native build; identical source hashes can use the
compiled-cache branch. The opt-in preview remains disabled by default until mouse
and graphical behavior has been tested in-game. Group rows are represented by a
quantity selector rather than expandable individual subrows; per-window size is
set via sliders. Pocket-specific drop acceptance is checked by the activity, not
guaranteed by the drag preview. Advanced pocket rules can still use the vanilla
menu. No engine-side simulation guarantee is made based solely on syntax checks.

## Inventory 1.3 and shared presentation

- The compact bottom **Options** popup is closed by default in inventory and crafting;
  the existing shared accent presets (Classic blue, Charcoal/gray, Forest, Amber,
  Slate, Purple and Custom RGB) remain available. Very bright custom accents are
  dimmed so text remains visible.
- The shared RGB palette now has 13 light, distinguishable category groups. Change
  each group in the popup with an RGB color picker, see a live text preview, and reset
  the palette to its defaults. The global game options store these choices; overly
  dark colors are lightened for legibility. Colored status segments and item sprites
  remain native. Disable category coloring without affecting the vanilla UI.
- Subtle dotted ancestor guides follow the projected tree. Collapse all in either
  hierarchical view hides every descendant including empty pocket rows.
- A corpse's ordinary CONTAINER storage is intentionally forbidden for insertion by
  the base game. The Immersion extraction check now distinguishes that from truly
  restricted storage; normal corpse loot can be picked up or dragged in either view.
  Dissection-only CORPSE pockets are never displayed or extracted. Sealed/forbidden
  non-corpse pockets, ownership, non-removable items and liquid restrictions still apply.
- During a drag, explicit pockets retain their existing green/yellow fit preview.
  Automatic container placement chooses at execution time, prefers whole charge stacks
  and checks actual remaining space after each item. It does not guarantee every
  item will fit; rejected items stay at their source.
- F8 remains a configurable vanilla fallback. Inventory and Crafting opt-in settings
  remain unchanged.

### Verification

The native smoke tests add coverage for actual corpse extraction and automatic
storage when multiple pockets fit, hidden/advanced tree projection, collapse
behavior and RGB contrast. The standalone projection and color math can be tested
without a full engine build. Native activity regressions and graphical Windows
playtesting require a rebuilt executable with SDL tiles; a syntax check alone
does not certify gameplay.


## Inventory 1.4 — equipment comparison

Hover unworn armor or clothing in any panel. The existing coverage and storage
tooltip gains the closest currently worn item that shares actual body parts and
armor layers; ties use worn order. It shows worn → hovered coverage, encumbrance,
warmth, and nominal bash, cut and bullet resistance per overlapping body part.
Identical limb rows are grouped; multiple matches are identified by count.
There is no recommendation to automatically remove gear and no prediction of
total outfit protection, layering penalties or wearability. Worn and non-armor
items do not receive a comparison. If no same-layer item is worn, the tooltip says
so. Disable the default-on comparison through the existing Inventory Options
popup; the setting is stored globally. All other hover and layout features remain.

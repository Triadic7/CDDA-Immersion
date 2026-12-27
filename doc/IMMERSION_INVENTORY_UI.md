# Immersion inventory 1.2 — opt-in preview

Enable **Immersion inventory (preview)** in the tileset options. Keyboard inventory
and pickup open the new three-panel inventory. Mouse-targeted pickup, pickup-all,
advanced inventory, specialized selectors and the vanilla menus remain available.
The new window has no title bar, is centered at 90% width and 85% height by default,
and uses the configured native CDDA monospace font and twice-height rows. The Window
size menu remembers width and height; the three columns are independently resizable.

## Interaction

- Inventory displays storage gear and its individually expandable pockets; Worn
  displays clothing and wielded items. Pocket names identify the owning item, pocket
  number, item count and used/total volume. Hover for free volume and weight.
- Each panel offers its own filter, order, expand/collapse and select/clear actions.
  Inventory can also display categories or a flat list. Equipment shows layer labels;
  environment shows ground/vehicle source and relative tile coordinates.
- Identical non-charge, non-container items at the same source or in the same pocket
  can display as one counted row. Selection represents the real item locations.
  Quantity 0 means all; a positive quantity limits a single selected stack.
- Mark rows with a checkbox, sweep across checkboxes with left mouse held, Ctrl-click
  to toggle and Shift-click to mark a range. Drag from a marked row to move the
  selected items in that panel. Selection of a container takes precedence over
  selection of its children.
- Drag an item or a marked group directly onto a **named storage pocket** to insert
  there. The existing insertion activity validates reach, item ownership, pocket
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
- **Take contents** recursively selects accessible leaves; **Take magazine ammo**
  takes reachable ammo in unsealed magazine pockets. **Unload magazines** schedules
  a native batch for marked carried magazines or their accessible containers;
  cancellation stops later magazines. Liquid handling remains in the vanilla menu.
- After a transfer, the same inventory session is resumed by the native menu
  continuation once the activity finishes. Instant or rejected actions reopen
  immediately. This deliberately does not block normal world ticks, movement costs
  or interruption checks. If the player moves or dies, the continuation is discarded.
  Filter, selection, expansion and scroll state survive these transfers where the
  original item locations survive. Width, height, sort, filters and details persist
  through UI state. The latest native game message is visible in the footer.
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

## Inventory 1.2 and shared presentation

- Category colors are loaded from `data/raw/immersion_ui_palette.json`; unknown
  categories use native colors. Disable category coloring in tileset options.
- Dotted tree branches, short indented pocket names, weight and volume columns
  when there is enough width, and coverage pictograms with native coverage,
  encumbrance and layer tooltips.
- During a drag, green denotes all whole selected items fit the pocket preview,
  yellow denotes some fit and gray denotes none fit. Hover for projected free
  weight/volume. Preview is intentionally conservative for partial charge
  stacks; the actual transfer continues through native insertion checks.
- F8 is a configurable vanilla fallback in inventory and crafting.

## 1.3 follow-up
Collapse all collapses the container roots as well as individual pockets. Visible hierarchical rows display dotted ancestor guides. Dragging worn or wielded items into exact pockets is allowed only when native removal and pocket restrictions permit it; dropping on a container with exactly one fully eligible pocket can target that pocket directly. Ambiguous container drops require selecting a pocket. Actions still consume native game time and return to the inventory when possible. Shared accent presets and custom RGB live under Options → Tileset.

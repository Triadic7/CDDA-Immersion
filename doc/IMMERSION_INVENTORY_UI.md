# Immersion inventory 1.0 – opt-in preview

Enable **Immersion inventory (preview)** in the tileset options. The normal inventory
and keyboard pickup commands open the three-column screen. Mouse-targeted pickup,
pickup-all, advanced inventory, specialized selectors and the vanilla menus are unchanged.
The bottom Vanilla menu button returns to the original inventory or pickup menu.
Disable the option to restore the original behavior globally; it is disabled by default
until graphical and runtime validation has been completed.

## Using the preview

- Inventory opens with separately expandable gear and pocket rows. Category and flat
  modes are available. The middle pane displays actual worn/wielded gear.
- Filters and sort modes are independent. Category/flat mode, filter text, sorting,
  adjacent-tile scope and the optional detail strip are stored in UI state, rather than
  character save data. The table dividers can be dragged to resize the panes.
- Environment can show the player's tile or all reachable adjacent tiles, including
  vehicle cargo. Select an item with the mouse or arrow keys; switch panels using
  left/right or tab. Check multiple nearby rows to act on them together.
- Take contents recursively selects accessible leaves; Take magazine ammo selects ammo
  in unsealed magazine pockets. A selected ancestor takes precedence over descendants
  to avoid duplicate targets. Sealed, forbidden, irremovable and liquid/gas contents
  are skipped. This is not a replacement for the vanilla liquid handling or unload menu.
- Drag nearby items to inventory to pick them up, carried items to environment to drop
  at the player's feet, or items onto worn to wear. Drag a carried nested item onto a
  carried container item to queue native insertion. Exact pocket-target drag is not
  implemented; use the native pocket organizer. Existing pocket settings, restrictions
  and native interruptible activities remain authoritative.
- Native item names, their condition markers, actual active tileset atlas foreground
  sprites (with looks-like resolution), and the normal monospace UI font are used.
  Items without a matching sprite have no custom icon.
- Wield, wear and unload use native actions (including configured w/W). No default
  Space or Shift+Space action was introduced. Other advanced operations remain in
  vanilla menus. The menu closes when an action is scheduled.

## Validation and release

The source introduces no item, save, simulation or mod schema changes. UI state fields
are optional when loading old user state. The Windows CI checks source data and audio,
runs the existing Immersion smoke tests plus the recursive-loot test, and packages the
complete game with the current soundpack and mod data. A changed C++ source hash requires
one fresh native compile; subsequent identical engine hashes reuse compiled binaries.
Windows rendering, interactive input and gameplay testing are still required before
enabling the interface by default. In particular, exact pocket targeting, bulk unloading
of carried magazines, full keyboard parity and persistent per-item expansion are
not complete in this preview.

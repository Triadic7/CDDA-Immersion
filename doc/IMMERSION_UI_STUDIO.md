# Immersion UI Studio 1.0 (foundation)

A separate Windows desktop editor for the four modern Immersion menus. The game
and editor consume the same versioned presentation-only JSON and share native
Dear ImGui styling, size and order helpers. It does not require launching CDDA
to edit or render a representative layout.

## Quick start

1. Download the ZIP from the **Immersion UI Studio Windows x64** GitHub Actions
   workflow and extract it.
2. Start `ImmersionUIStudio.exe`, select Inventory, Crafting, NPC or Camp.
3. Enter the active game's config directory followed by `/ui` in Config folder
   (e.g. `C:/Games/CDDA/config/ui`; a custom user directory may differ).
4. Use Load to open the corresponding JSON, check fields to override them, and
   Apply / save to export. Reset stages inherited defaults; apply to save them.
5. On a compatible game build with the modern menu enabled, reopen the menu or
   let the open menu redraw. It polls the file once per second when idle, without
   interrupting dragging, active widgets or popups. Missing files inherit the
   existing menu; invalid edits retain the previous valid layout until corrected.
   Existing options and keybindings remain available; explicit Studio overrides
   take precedence. The editor has its own preview state, not your save game.
6. To revert without the editor, delete only the corresponding layout file or
   replace with `{"version":1,"menu":"inventory"}` (substitute menu as appropriate).

## Text / assistant workflow

Layouts are small JSON files, suitable for source control, review, rapid edits
and screenshot-driven iteration. The CLI runs without launching the game:

```powershell
.\ImmersionUIStudio.exe validate examples/inventory.json
.\ImmersionUIStudio.exe render examples/inventory.json inventory.bmp 1600 900
.\ImmersionUIStudio.exe export examples/inventory.json "C:/Games/CDDA/config/ui"
.\ImmersionUIStudio.exe normalize examples/inventory.json
```

The render command uses the same ImGui renderer as the app in a software
surface, without a game world or game executable. BMP output is intentional;
convert to PNG using an ordinary image tool if desired. Preview data is
representative, not live player data. Font metrics, localization, real item
sprites, item availability, dynamic state and platform DPI can differ from the
live menu. For pixel-accurate feedback, use a live game screenshot too.

### Version 1 schema

Required: integer `version: 1` and one `menu` identifier. All other fields are
optional; omit a field to inherit the current native preference.

- `width`, `height`: percentages, 60–100.
- `padding` 0–16, `spacing` 0–12, `frame_padding` 0–10, `rounding` 0–8,
  `font_scale` 0.85–1.15; inventory/crafting `row_scale` 1.5–2.6.
- `background`, `panel_background`, `accent`, `border`, `text`: `#RRGGBB`.
  Window/panel backgrounds cap channels at 96; accents and text are contrast
  adjusted. Existing category color enable/disable option is retained.
- `color_clothing`, `color_weapons`, `color_ammo`, `color_medical`, `color_food`,
  `color_drink`, `color_tools`, `color_containers`, `color_electronics`,
  `color_books`, `color_materials`, `color_corpses`, `color_misc`.
  These affect native category-colored item text wherever that renderer is used.
- `order` must be a complete permutation of the menu's native slots:
  - inventory: carried, worn, environment
  - crafting: recipes, requirements, result
  - npc: overview, skills, social, health, gear, actions
  - camp: overview, residents, architect, zones, work, schedule, production
- `panel_weights`: three 0.65–1.6 relative weights, indexed by native slot, only
  inventory and crafting. If explicitly set, native resizing is disabled for
  this layout; remove field to return to user-adjustable widths.
- `toolbar`: inventory and crafting only; full permutation of their supported
  action slots, not arbitrary commands. Contextual availability and native
  validation are retained. Classic, close, options and other conditional
  buttons remain native and are not reorderable. See
  `src/immersion_ui_studio_layout.h` for the action IDs.

Unknown fields, duplicate keys, out-of-range numbers, incomplete orders,
unknown actions and files over 64 KiB are rejected. No scripting, arbitrary
asset loading, item IDs, network calls or gameplay logic exist in the schema.

## Integration and verification

Modern inventory and crafting retain native sources, selections, drag/drop,
equipment comparisons, pocket views, craft availability and confirmations.
Inventory row context menu dispatches through existing native action code and
does not mutate items while drawing. NPC and camp preserve trust gating and
existing tab/action implementations. No additional map loading or simulation.
Classic menus remain available, and the original world context menu is
unchanged. Existing appearance presets and keybindings are preserved.

The Studio build is a separate workflow; layout exports require **no rebuild**.
Changes to shared C++ or native action adapters still require a game build.
Run the standalone schema test with `g++ -std=c++17 -Isrc tools/ui_studio/layout_test.cpp -o layout_test`
from the repository root. Windows CI compiles the portable editor, runs schema
and CLI regression tests, software-renders each representative menu, and
packages the executable plus example JSON and BMPs. Existing game regression
tests include schema roundtrip coverage.

**Scope:** this is the first foundation, not a universal vanilla menu
replacement. Vehicle, character creation, advanced inventory, construction,
map, dialogue and every other classic screen still use their original engine
interfaces. Layout files cannot add a new game action or redesign an unadapted
menu. Native adapters, fixtures, advanced drag/reorder operations, localization
and live visual parity can be extended in later releases. GUI previews are
sample data; game-save compatibility, native hot reload during actual play,
and precise pixel parity require manual validation in the Windows game build.

Build compatibility: corrected the previous MSVC failure in NPC leisure reading
by supplying an lvalue ereader location to the existing read activity actor.

## Studio 1.1: expanded preview fixtures

The preview uses the game's Terminus font and the actual UltiCa atlas sprites
for fixture inventory and recipe items, extracted during Studio CI. Extract the
entire ZIP, including its assets directory. Inventory now follows the native
three-panel filters, views, expansion and selection controls. Crafting has
category/subcategory bars, filtered recipe rows, selected-recipe requirements
and collapsible result sections. NPC and Camp use separate interactive tab
fixtures, including social trees, resident selection, priorities, schedules,
production and a schematic construction/zone planner. These are sample
interaction and presentation states, not actual NPCs, recipes, map terrain or
engine actions; the game remains the authority for gameplay and data.

Render specific tabs, e.g.:

```powershell
.\ImmersionUIStudio.exe render examples/camp.json schedule.bmp 1600 900 schedule
.\ImmersionUIStudio.exe render examples/crafting.json food.bmp 1600 900 Food
.\ImmersionUIStudio.exe verify-assets
```

CI verifies that the bundled textures and font load and that every NPC and Camp
tab and the populated crafting categories render distinct previews. This
update touches only the standalone editor and its workflow, not the engine.

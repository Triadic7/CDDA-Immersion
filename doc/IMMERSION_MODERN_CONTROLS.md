# Immersion Modern Controls 1.0 — preview

Enable **Options → Graphics → Tileset options → Immersion modern controls**.
The default is **Classic (off)**, matching other Immersion UI previews.

- **Basic:** common visible-tile actions, character actions and a categorized More actions submenu.
- **Most actions:** adds situational commands and disabled entries with reasons; otherwise-unbound
  right-clicks in supported modal lists open registered commands for the current selection.
- **All actions:** adds category shortcuts on the world menu and more character shortcuts.
  On supported modal lists, a right-click bound only to Quit opens the action list (Quit remains
  selectable; Escape retains native cancellation). Custom native right-click interactions win.
- **Classic:** original mouse behavior and bindings, without modern-control interception.

## Mouse and cancellation

Single left click previews the native safe route; a second click on the same destination
commits it. Right-click shows the selected visible tile's context menu, or cancels a pending
route preview. Choose Move here to request the same native safe route explicitly.
Middle click opens native look mode at the selected tile; wheel zooms over the terrain.
There are no Shift-click or Ctrl-click shortcuts. Out-of-view tiles do not expose actions.
The menu itself does not execute a world-changing command until one is selected.

Escape (the normal main-menu command) stops active hauling/autohaul and releases an active
grab before it opens the main menu. This also applies during automatic movement and activity
polling. Alternatively right-click any visible tile and select Release grabbed object or
Stop hauling. They call the existing grab/haul functions, not new persistent state.
Menus and dialogs retain their own cancellation behavior; close them before releasing in
the world. No automatic grabbing or hauling is performed by opening the menu.

## Native interaction coverage

Native door opening, closing, pickup, examining, grabbing, smashing/pulping and peeking
receive the exact clicked tile with a fresh same-level reach/visibility check. Visible
hostile adjacent creatures can be attacked through native movement/collision logic.
Ranged/reach aiming uses a temporary target-cursor hint rather than rewriting last-target
or recoil state. Native targeting remains responsible for aim and attack confirmation.
Stairs and butchery/hauling retain original current-tile requirements, including disabled hints.
Water sources, pickable locks, curtains, peepholes and harvestable terrain/furniture are
recognized through native examine functions. Vehicle and appliance interaction opens their
native actions and equipment selection; the world menu never moves/steers a vehicle automatically.
Tool, crafting, dialogue, vehicle, and other complex commands retain their native submenus
and prompts rather than bypassing native selection or validation.

More actions gets its gameplay identifiers from the live input registry (including unbound
ordinary commands), categorized by native action ID rather than simulated keypresses.
Raw input events, invalid actions and gated developer/abandon/quickload actions are excluded
unless their native conditions allow them. Screen-specific fallback menus dispatch their own
registered string IDs; read-only navigation, text entry, ordinary keyboard input and existing
screen-specific mouse bindings are not converted into world actions.

## Verification scope

The prior audit mapped 683 default keybinding definitions across 75 contexts. This preview
implements a runtime gameplay fallback and modal command fallback for supported contexts.
It does not claim that every modal command has a separate object-specific entry or that
custom ImGui-only screens expose all commands through the generic input context.
Complex tool-based construction/prying and stacked objects may still need their native
selection screen. Mouse-based world movement is disabled while controlling a vehicle.
No fake interaction logic, new game-save fields, or custom activity cost model was added.

Regression tests in immersion_smoke_test.cpp cover option parsing, command/group policy,
targeted routing, modal safety and the real grab/haul release methods. The manual Windows
Tiles pass should verify Basic/Most/All, exact-target opening/closing, corpse/loot stacks,
windows, toilets, NPCs, ladders, vehicles, aim cancellation, mouse-wheel focus, activity
interruptions, Classic mode, and custom inventory/crafting/camp compatibility. The existing
queued builds are not affected by a [skip ci] source commit.

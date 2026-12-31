#pragma once
#ifndef CATA_SRC_IMMERSION_CONTROLS_H
#define CATA_SRC_IMMERSION_CONTROLS_H

#include <string_view>
#include "action.h"

namespace immersion_controls
{
// Keep this type distinct from the global translation-cache namespace detail.
enum class menu_detail { classic, basic, most, all };

/// Decode the saved Tileset option; unknown values retain classic behavior.
constexpr menu_detail parse_detail( std::string_view value )
{
    return value == "basic" ? menu_detail::basic : value == "most" ? menu_detail::most :
           value == "all" ? menu_detail::all : menu_detail::classic;
}

/// Raw input events and invalid identifiers must never be offered as commands.
constexpr bool menu_action( action_id act )
{
    return act > ACTION_NULL && act < NUM_ACTIONS && act != ACTION_TIMEOUT &&
           act != ACTION_SELECT && act != ACTION_SEC_SELECT && act != ACTION_CLICK_AND_DRAG;
}

/// Native actions that require an exact selected tile and native adjacency validation.
constexpr bool targeted_action( action_id act )
{
    return act == ACTION_OPEN || act == ACTION_CLOSE || act == ACTION_SMASH ||
           act == ACTION_EXAMINE || act == ACTION_EXAMINE_AND_PICKUP ||
           act == ACTION_PICKUP || act == ACTION_GRAB || act == ACTION_PEEK;
}

/// Only these explicitly selected context actions may execute on arrival.
constexpr bool may_arrive( action_id act, bool reachable, bool visible, bool same_tile,
                           bool corpse, bool reviving_corpse, bool unchanged )
{
    return reachable && visible &&
           ( ( act == ACTION_EXAMINE && unchanged ) ||
             ( act == ACTION_BUTCHER && same_tile && corpse ) ||
             ( act == ACTION_SMASH && reviving_corpse ) );
}

/// Categorize runtime-registered gameplay commands without duplicating the key table.
enum class group { movement, view, interact, inventory, combat, craft, info, game, developer };
constexpr group action_group( action_id act )
{
    if( act >= ACTION_PAUSE && act <= ACTION_OPEN_MOVEMENT ) {
        return group::movement;
    }
    if( act >= ACTION_TOGGLE_MAP_MEMORY && act <= ACTION_SHIFT_NW ) {
        return group::view;
    }
    if( act >= ACTION_OPEN && act <= ACTION_LOOT ) {
        return group::interact;
    }
    if( act == ACTION_PICK_STYLE || ( act >= ACTION_THROW && act <= ACTION_RECAST_SPELL ) ||
        act == ACTION_AUTOATTACK ) {
        return group::combat;
    }
    if( act >= ACTION_INVENTORY && act <= ACTION_SORT_ARMOR ) {
        return group::inventory;
    }
    if( act >= ACTION_CRAFT && act <= ACTION_DISASSEMBLE ) {
        return group::craft;
    }
    if( act == ACTION_DEBUG || act == ACTION_TOGGLE_DEBUG_MODE ||
        act == ACTION_DISPLAY_SCENT || act == ACTION_DISPLAY_SCENT_TYPE ||
        act == ACTION_TOGGLE_HOUR_TIMER ||
        ( act >= ACTION_DISPLAY_TEMPERATURE && act <= ACTION_DISPLAY_TRANSPARENCY ) ||
        act == ACTION_DISPLAY_NPC_ATTACK_POTENTIAL ) {
        return group::developer;
    }
    if( act >= ACTION_PL_INFO && act <= ACTION_BODYSTATUS ) {
        return group::info;
    }
    if( act == ACTION_ZOOM_IN || act == ACTION_ZOOM_OUT ||
        act == ACTION_TOGGLE_PIXEL_MINIMAP || act == ACTION_TOGGLE_FULLSCREEN ||
        act == ACTION_TOGGLE_PREVENT_OCCLUSION || act == ACTION_RELOAD_TILESET ||
        act == ACTION_TOGGLE_PANEL_ADM ) {
        return group::view;
    }
    return group::game;
}

/// Restrict modal action menus to known list/map contexts; never intercept text or confirmation dialogs.
constexpr bool modal_context( std::string_view c )
{
    return c == "INVENTORY" || c == "CRAFTING" || c == "IMM_CAMP" ||
           c == "ADVANCED_INVENTORY" || c == "PICKUP" || c == "SORT_ARMOR" ||
           c == "OVERMAP" || c == "OVERMAP_NOTES" || c == "TARGET" ||
           c == "VEHICLE" || c == "VEH_INTERACT" || c == "APP_INTERACT" ||
           c == "CONSTRUCTION" || c == "BIONICS" || c == "MUTATIONS" ||
           c == "MEDICAL" || c == "LOOK" || c == "LIST_ITEMS" ||
           c == "LIST_MONSTERS" || c == "ZONES_MANAGER" || c == "AUTO_PICKUP" ||
           c == "AUTO_NOTES" || c == "SAFEMODE" || c == "PLAYER_INFO" ||
           c == "SPELL_MENU" || c == "FACTIONS" || c == "FACTION_MANAGER" ||
           c == "DIALOGUE_CHOOSE_RESPONSE" || c == "VENDING_MACHINE" ||
           c == "DIARY" || c == "MELEE_STYLE_PICKER" || c == "PROFICIENCY_WINDOW" ||
           c == "PANEL_MGMT" || c == "ITEM_ACTIONS" || c == "EXTENDED_DESCRIPTION" ||
           c == "MODMANAGER_DIALOG" || c == "WORLDGEN_CONFIRM_DIALOG" ||
           c == "NEW_CHAR_DESCRIPTION" || c == "NEW_CHAR_PROFESSIONS" ||
           c == "NEW_CHAR_TRAITS" || c == "NEW_CHAR_SCENARIOS" || c == "NEW_CHAR_SKILLS" ||
           c == "MAIN_MENU" || c == "OPTIONS" || c == "COLORS" ||
           c == "PICK_WORLD_DIALOG" || c == "DEFENSE_SETUP" || c == "CARAVAN" ||
           c == "SCORES_UI" || c == "MA_DETAILS_UI" || c == "CALENDAR_UI" ||
           c == "SOKOBAN" || c == "MINESWEEPER" || c == "LIGHTSON" ||
           c == "OVERMAP_EDITOR" || c == "EDITMAP" || c == "EDITMAP_FEATURE" ||
           c == "EDITMAP_SHAPE" || c == "DEBUG_SPELLS" || c == "WISH_ITEM";
}
/// In All mode, replace screen-level right-click Quit with a menu containing Quit.
/// Native specialized mouse actions (e.g. a row-specific context menu) always win.
constexpr bool modal_right_click( menu_detail mode, std::string_view existing_action )
{
    return ( mode == menu_detail::most || mode == menu_detail::all ) &&
           ( existing_action == "ERROR" ||
             ( mode == menu_detail::all && existing_action == "QUIT" ) );
}

constexpr bool modal_command( std::string_view id )
{
    return id != "ANY_INPUT" && id != "COORDINATE" && id != "MOUSE_MOVE" &&
           id != "SELECT" && id != "SEC_SELECT" && id != "CLICK_AND_DRAG" &&
           id != "TIMEOUT" && id != "ERROR";
}

// Defined alongside native grab/haul handlers. No additional persistent hauling state.
bool enabled();
bool release_active_drag();
} // namespace immersion_controls
#endif

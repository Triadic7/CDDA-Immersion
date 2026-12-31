#pragma once
#ifndef CATA_SRC_IMMERSION_AUTONOMY_H
#define CATA_SRC_IMMERSION_AUTONOMY_H

#include <cmath>
#include <limits>
#include "calendar.h"
#include "math_parser_diag_value.h"
#include "item.h"
#include "immersion_autonomy_policy.h"
#include "npc.h"
#include "player_activity.h"
#include "options.h"

namespace immersion_autonomy
{
inline int number( const npc &who, const char *key, int fallback = 0 )
{
    const diag_value *v = who.maybe_get_value( key );
    return v && v->is_dbl() && std::isfinite( v->dbl() ) &&
           v->dbl() >= std::numeric_limits<int>::min() &&
           v->dbl() <= std::numeric_limits<int>::max() ? static_cast<int>( v->dbl() ) : fallback;
}
inline goal current( const npc &who )
{
    const int value = number( who, goal_key );
    return valid_goal( value ) ? static_cast<goal>( value ) : goal::none;
}
inline int now()
{
    return to_turn<int>( calendar::turn );
}
inline void finish( npc &who, bool success )
{
    who.remove_value( goal_key );
    who.remove_value( target_key );
    who.remove_value( anchor_key );
    who.remove_value( deadline_key );
    who.remove_value( activity_key );
    who.remove_value( "imm_auto_facility" );
    who.set_value( next_key, now() + ( success ? successful_pause : retry_seconds ) );
}
inline void begin( npc &who, goal kind, int seconds )
{
    who.set_value( goal_key, static_cast<int>( kind ) );
    who.set_value( deadline_key, now() + seconds );
}
inline bool marked_activity( const npc &who )
{
    const diag_value *v = who.maybe_get_value( activity_key );
    return v && v->is_str() && who.activity && who.activity.id().str() == v->str();
}
inline void mark_activity( npc &who )
{
    who.set_value( activity_key, who.activity.id().str() );
}
inline bool owned_leaf( const Character &who, const item &it )
{
    return it.is_owned_by( who, true ) && it.get_old_owner().is_null() &&
           !it.is_favorite && !it.active && it.mission_id < 0 &&
           !it.has_flag( flag_id( "MISSION_ITEM" ) ) && it.all_items_top().empty();
}
inline bool safe_identity( const npc &who, bool hostile_travel = false )
{
    // A randomly generated starting resident can have a merchant-capable class
    // (doctor, trader, etc.) without being assigned a shopkeeper mission.
    const bool starting_resident = who.has_trait( trait_id( "NPC_STARTING_NPC" ) ) &&
                                   who.get_unique_id().empty() &&
                                   ( who.mission == NPC_MISSION_SHELTER ||
                                     ( who.mission == NPC_MISSION_ACTIVITY &&
                                       who.get_previous_mission() == NPC_MISSION_SHELTER ) );
    return who.is_active() && who.getID().is_valid() && !who.is_dead() &&
           !who.is_hallucination() && !who.is_fake() &&
           ( !who.is_enemy() || ( hostile_travel && who.get_attitude() == NPCATT_KILL ) ) &&
           !who.has_companion_mission() && ( !who.is_shopkeeper() || starting_resident ) &&
           !who.is_guarding() && !who.is_mounted() && !who.in_vehicle;
}
// Explicit waiting companions only; never silently replace a guard or following order.
inline bool companion_allowed( const npc &who )
{
    return get_option<bool>( "IMM_NPC_COMPANION_AUTONOMY" ) && who.is_player_ally() &&
           ( who.get_attitude() == NPCATT_WAIT ||
             ( marked_activity( who ) && who.get_previous_mission() == NPC_MISSION_NULL &&
               who.is_player_ally() ) );
}
} // namespace immersion_autonomy
#endif

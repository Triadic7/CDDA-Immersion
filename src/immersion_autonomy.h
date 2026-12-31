#pragma once
#ifndef CATA_SRC_IMMERSION_AUTONOMY_H
#define CATA_SRC_IMMERSION_AUTONOMY_H

#include <cmath>
#include <limits>
#include <string>
#include "calendar.h"
#include "math_parser_diag_value.h"
#include "item.h"
#include "immersion_autonomy_policy.h"
#include "immersion_npc_brain_policy.h"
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
inline std::string task_key( goal task )
{
    return "imm_auto_task_" + std::to_string( static_cast<int>( task ) );
}
inline void finish( npc &who, immersion_npc_brain::outcome result )
{
    using namespace immersion_npc_brain;
    const goal active = current( who );
    goal finished = active;
    // Travel to a workbench, kitchen or seat is only preparation for the task.
    const int intended = number( who, "imm_auto_facility", -1 );
    if( active == goal::explore && valid_goal( intended ) && intended != 0 ) {
        finished = static_cast<goal>( intended );
    }
    if( result == outcome::unconfirmed && finished != goal::none &&
        number( who, confirmed_key, -1 ) == static_cast<int>( finished ) ) {
        result = outcome::completed;
    }
    who.remove_value( confirmed_key );
    if( finished != goal::none ) {
        who.set_value( last_goal_key, static_cast<int>( finished ) );
        who.set_value( last_outcome_key, static_cast<int>( result ) );
        who.set_value( last_result_time_key, now() );
        who.set_value( task_key( finished ), retry_at( now(), finished, result ) );
        if( resumable( finished, result ) ) {
            who.set_value( resume_key, static_cast<int>( finished ) );
            who.set_value( resume_until_key, deadline_after( now(), resume_seconds ) );
        } else if( result == outcome::completed &&
                   number( who, resume_key, -1 ) == static_cast<int>( finished ) ) {
            who.remove_value( resume_key );
            who.remove_value( resume_until_key );
        }
    }
    if( finished == goal::care ) {
        who.remove_value( "imm_care_patient" );
        who.remove_value( "imm_care_until" );
    }
    who.remove_value( started_key );
    who.remove_value( goal_key );
    who.remove_value( target_key );
    who.remove_value( anchor_key );
    who.remove_value( deadline_key );
    who.remove_value( activity_key );
    who.remove_value( "imm_auto_facility" );
    who.remove_value( "imm_facility_claim" );
    who.remove_value( "imm_facility_resource" );
    who.remove_value( "imm_facility_expiry" );
    who.remove_value( "imm_facility_pending" );
    who.remove_value( "imm_facility_pending_until" );
    const bool urgent_wake = result == outcome::interrupted && who.maybe_get_value( "imm_stock_urgent" );
    who.set_value( next_key, deadline_after( now(), urgent_wake || result == outcome::arrived ?
                                     0 : result == outcome::completed ? successful_pause : retry_seconds ) );
}
inline void finish( npc &who, bool success )
{
    finish( who, success ? immersion_npc_brain::outcome::completed :
            immersion_npc_brain::outcome::interrupted );
}
inline void record_immediate( npc &who, goal kind )
{
    if( kind == goal::none || current( who ) != goal::none || who.activity ) { return; }
    who.set_value( immersion_npc_brain::last_goal_key, static_cast<int>( kind ) );
    who.set_value( immersion_npc_brain::last_outcome_key,
                   static_cast<int>( immersion_npc_brain::outcome::completed ) );
    who.set_value( immersion_npc_brain::last_result_time_key, now() );
}
inline void begin( npc &who, goal kind, int seconds )
{
    who.remove_value( immersion_npc_brain::confirmed_key );
    who.set_value( goal_key, static_cast<int>( kind ) );
    who.set_value( immersion_npc_brain::started_key, now() );
    who.set_value( deadline_key, immersion_npc_brain::deadline_after( now(), seconds ) );
}
inline bool marked_activity( const npc &who )
{
    const diag_value *v = who.maybe_get_value( activity_key );
    return v && v->is_str() && who.activity && who.activity.id().str() == v->str();
}
inline void mark_activity( npc &who )
{
    who.set_value( activity_key, who.activity.id().str() );
    if( who.maybe_get_value( "imm_facility_claim" ) ) {
        who.set_value( "imm_facility_expiry", now() + 600 );
    }
}
// Native action adapters call this only after an observable successful result.
inline void confirm( npc &who, goal expected )
{
    if( expected != goal::none && current( who ) == expected ) {
        who.set_value( immersion_npc_brain::confirmed_key, static_cast<int>( expected ) );
    }
}
inline bool owned_leaf( const Character &who, const item &it )
{
    return it.is_owned_by( who, true ) && it.get_old_owner().is_null() &&
           !it.is_favorite && !it.active && it.mission_id < 0 &&
           !it.has_flag( flag_id( "MISSION_ITEM" ) ) && it.all_items_top().empty();
}
inline bool safe_identity( const npc &who, bool hostile_travel = false )
{
    return who.is_active() && who.getID().is_valid() && !who.is_dead() &&
           !who.is_hallucination() && !who.is_fake() &&
           ( !who.is_enemy() || ( hostile_travel && who.get_attitude() == NPCATT_KILL ) ) &&
           !who.has_companion_mission() && !who.is_shopkeeper() &&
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

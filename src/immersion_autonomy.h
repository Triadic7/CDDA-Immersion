#pragma once
#ifndef CATA_SRC_IMMERSION_AUTONOMY_H
#define CATA_SRC_IMMERSION_AUTONOMY_H

#include <cmath>
#include <limits>
#include <string>
#include "calendar.h"
#include "math_parser_diag_value.h"
#include "item.h"
#include "itype.h"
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
// A facility lease is local physical state. An expired or abandoned lease
// must never survive an authority change or reserve a tile for a nonexistent job.
inline void release_facility( npc &who )
{
    for( const char *key : { "imm_auto_facility", "imm_facility_claim",
                           "imm_facility_resource", "imm_facility_expiry",
                           "imm_facility_pending", "imm_facility_pending_until" } ) {
        who.remove_value( key );
    }
}
inline void clear_resume( npc &who )
{
    who.remove_value( immersion_npc_brain::resume_key );
    who.remove_value( immersion_npc_brain::resume_until_key );
    who.remove_value( immersion_npc_brain::resume_origin_key );
}
inline goal resume_intent( npc &who )
{
    using namespace immersion_npc_brain;
    const int task = number( who, resume_key, -1 );
    const diag_value *origin = who.maybe_get_value( resume_origin_key );
    const bool same_site = origin && origin->is_tripoint() &&
                           project_to<coords::omt>( origin->tripoint() ) == who.pos_abs_omt();
    if( valid_goal( task ) && resumable( static_cast<goal>( task ), outcome::interrupted ) &&
        resume_live( now(), number( who, resume_until_key ), same_site ) ) {
        return static_cast<goal>( task );
    }
    clear_resume( who );
    return goal::none;
}
inline goal intended_goal( const npc &who )
{
    const goal active = current( who );
    const int intended = number( who, active == goal::explore ?
                                 "imm_auto_facility" : "imm_facility_pending", -1 );
    if( ( active == goal::explore || ( active == goal::none &&
          number( who, "imm_facility_pending_until" ) > now() ) ) &&
        valid_goal( intended ) && intended != 0 ) {
        return static_cast<goal>( intended );
    }
    return active;
}
inline void finish( npc &who, immersion_npc_brain::outcome result )
{
    using namespace immersion_npc_brain;
    const goal finished = intended_goal( who );
    result = resolve_outcome( result, finished != goal::none &&
                              number( who, confirmed_key, -1 ) == static_cast<int>( finished ) );
    who.remove_value( confirmed_key );
    if( finished != goal::none ) {
        // Task outcomes change worker availability, not necessarily supplies.
        // Request a coalesced census rather than claiming that work delivered goods.
        if( work_outcome_refresh( finished, result ) && number( who, community_job_key ) > 0 ) {
            who.set_value( community_dirty_key, 1 );
        }
        who.set_value( last_goal_key, static_cast<int>( finished ) );
        who.set_value( last_outcome_key, static_cast<int>( result ) );
        who.set_value( last_result_time_key, now() );
        who.set_value( task_key( finished ), retry_at( now(), finished, result ) );
        if( resumable( finished, result ) ) {
            who.set_value( resume_key, static_cast<int>( finished ) );
            who.set_value( resume_until_key, deadline_after( now(), resume_seconds ) );
            who.set_value( resume_origin_key, who.pos_abs() );
        } else if( result == outcome::completed &&
                   number( who, resume_key, -1 ) == static_cast<int>( finished ) ) {
            clear_resume( who );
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
    release_facility( who );
    const bool urgent_wake = ( result == outcome::interrupted || result == outcome::unconfirmed ) &&
                             who.maybe_get_value( "imm_stock_urgent" );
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
    if( kind == goal::none || intended_goal( who ) != goal::none || who.activity ) { return; }
    if( number( who, immersion_npc_brain::resume_key, -1 ) == static_cast<int>( kind ) ) {
        clear_resume( who );
    }
    if( immersion_npc_brain::work_outcome_refresh( kind, immersion_npc_brain::outcome::completed ) &&
        number( who, immersion_npc_brain::community_job_key ) > 0 ) {
        who.set_value( immersion_npc_brain::community_dirty_key, 1 );
    }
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
// Native food and drinks are active merely to maintain temperature/rot.
// Distinguish this passive processing from a running device or timed item;
// do not deactivate a transferred food item or bypass native edibility.
inline bool safe_supply_activity( const item &it )
{
    if( it.ethereal ) { return false; }
    if( !it.active ) { return true; }
    // Native DECAYS_IN_AIR uses item_counter for elapsed exposure and revert_to
    // for passive spoilage (e.g. clean water becomes untreated water).
    const bool air_decay = it.has_flag( flag_id( "DECAYS_IN_AIR" ) ) &&
                           it.type->revert_to && it.item_counter >= 0;
    return it.is_food() && it.has_temperature() && !it.is_tool() && !it.is_relic() &&
           ( air_decay || ( it.item_counter == 0 && !it.type->revert_to ) ) &&
           it.countdown_point == calendar::turn_max && !it.type->countdown_action &&
           it.type->tick_action.empty() && !it.type->drop_action &&
           !it.has_flag( flag_id( "RADIO_ACTIVATION" ) );
}
inline bool owned_leaf( const Character &who, const item &it )
{
    return it.is_owned_by( who, true ) && it.get_old_owner().is_null() &&
           !it.is_favorite && safe_supply_activity( it ) && it.mission_id < 0 &&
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

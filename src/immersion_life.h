#pragma once
#ifndef CATA_SRC_IMMERSION_LIFE_H
#define CATA_SRC_IMMERSION_LIFE_H

#include "immersion_life_policy.h"
#include "immersion_autonomy.h"
#include "immersion_humanity.h"
#include "immersion_living_world.h"
#include "item_location.h"

namespace immersion_life
{
inline constexpr const char *events_key = "imm_life_events";
inline constexpr const char *ambition_key = "imm_life_ambition";
inline constexpr const char *return_key = "imm_life_excursion_return";
inline constexpr const char *danger_key = "imm_life_danger_tile";
inline constexpr const char *danger_time_key = "imm_life_danger_time";
inline constexpr const char *community_key = "imm_life_community";
inline constexpr const char *need_key = "imm_life_need";
inline constexpr const char *request_key = "imm_life_request_time";
inline constexpr const char *vehicle_key = "imm_life_vehicle_seen";
inline profession role( const npc &who )
{
    return profession_for( who.myclass.str() );
}

// The authored starting resident may do local chores even with an introductory
// quest. Never change its shelter mission or enroll it in offscreen simulation.
inline bool shelter_resident( const npc &who )
{
    return who.has_trait( trait_id( "NPC_STARTING_NPC" ) ) &&
           who.get_unique_id().empty() && !who.is_player_ally() &&
           !who.is_following() && !who.assigned_camp &&
           immersion_autonomy::safe_identity( who ) &&
           ( who.mission == NPC_MISSION_SHELTER ||
             ( who.mission == NPC_MISSION_ACTIVITY &&
               who.get_previous_mission() == NPC_MISSION_SHELTER &&
               ( immersion_autonomy::marked_activity( who ) ||
                 ( who.maybe_get_value( immersion_living_world::study_key ) &&
                   who.activity.id() == activity_id( "ACT_READ" ) &&
                   immersion_living_world::marked_study( who.activity.str_values ) ) ) ) );
}
// Authored specialist missions are preserved: local work is permitted only
// at a designated specialist shelter, with no active assigned quest or order.
inline bool specialist_resident( const npc &who )
{
    return role( who ) != profession::general && immersion_autonomy::safe_identity( who ) &&
           !who.is_player_ally() && !who.is_following() && !who.assigned_camp &&
           who.chatbin.missions_assigned.empty() &&
           ( who.mission == NPC_MISSION_SHELTER || who.mission == NPC_MISSION_NULL ||
             ( who.mission == NPC_MISSION_ACTIVITY && immersion_autonomy::marked_activity( who ) &&
               ( who.get_previous_mission() == NPC_MISSION_SHELTER ||
                 who.get_previous_mission() == NPC_MISSION_NULL ) ) );
}
inline std::vector<event> observations( const npc &who )
{
    const diag_value *saved = who.maybe_get_value( events_key );
    return saved && saved->is_str() ? decode( saved->str() ) : std::vector<event>{};
}
inline void record( npc &who, event_kind kind, const tripoint_abs_omt &where )
{
    if( !get_option<bool>( "IMM_SURVIVOR_NETWORK" ) || !who.getID().is_valid() ||
        who.is_fake() || who.is_hallucination() || who.is_dead_state() ) {
        return;
    }
    auto events = observations( who );
    if( remember( events, { kind, immersion_autonomy::now(), where.x(), where.y(), where.z() } ) ) {
        who.set_value( events_key, encode( events ) );
    }
}
inline bool matches( need wanted, const item &it )
{
    return ( wanted == need::food && it.is_food() && !it.is_medication() ) ||
           ( wanted == need::medicine && it.is_medication() ) ||
           ( wanted == need::tools && it.is_tool() ) ||
           ( wanted == need::materials && material( it.typeId().str() ) );
}
inline bool wanted_resource( const npc &who, const item &it )
{
    const auto wanted = static_cast<need>( immersion_autonomy::number( who, need_key ) );
    return matches( wanted, it ) && !prototype( it.typeId().str() ) &&
           !it.active && it.mission_id < 0 && it.get_owner().is_null() &&
           it.get_old_owner().is_null() && !it.has_flag( flag_id( "MISSION_ITEM" ) ) &&
           ( wanted != need::food || who.will_eat( it ).success() );
}
inline reserves carried( npc &who )
{
    reserves r;
    for( const item_location &loc : who.all_items_loc() ) {
        if( !loc || loc->mission_id >= 0 || loc->active || !loc->get_old_owner().is_null() ||
            ( !loc->get_owner().is_null() && loc->get_owner() != who.get_fac_id() ) ||
            prototype( loc->typeId().str() ) ) {
            continue;
        }
        r.food += matches( need::food, *loc ) &&
                  ( !who.is_active() || who.will_eat( *loc ).success() ) ? 1 : 0;
        r.medicine += matches( need::medicine, *loc ) ? 1 : 0;
        r.tools += matches( need::tools, *loc ) ? 1 : 0;
        r.materials += matches( need::materials, *loc ) ? 1 : 0;
    }
    return r;
}
inline need shortages( npc &who )
{
    const need wanted = resource_need( carried( who ), role( who ) );
    who.set_value( need_key, static_cast<int>( wanted ) );
    return wanted;
}
// At most one request per six hours. A request describes carried shortages,
// not claimed knowledge about unobserved storage or guaranteed trade inventory.
inline void note_shortage( npc &who, need wanted )
{
    if( wanted == need::none || !get_option<bool>( "IMM_SURVIVOR_NETWORK" ) ) {
        return;
    }
    const int now = immersion_autonomy::now();
    if( now >= immersion_autonomy::number( who, request_key, -6 * 60 * 60 ) + 6 * 60 * 60 ) {
        record( who, request_event( wanted ), who.pos_abs_omt() );
        who.set_value( request_key, now );
    }
}
inline bool mutual_trust( const npc &a, const npc &b, int affinity )
{
    auto left = immersion_humanity::load( a );
    auto right = immersion_humanity::load( b );
    const auto *ab = immersion_humanity::find( left, b.getID().get_value() );
    const auto *ba = immersion_humanity::find( right, a.getID().get_value() );
    return ab && ba && ab->affinity >= affinity && ba->affinity >= affinity &&
           !a.is_enemy() && !b.is_enemy();
}
} // namespace immersion_life
#endif

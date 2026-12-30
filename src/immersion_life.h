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
inline need shortages( npc &who )
{
    int food = 0;
    int medicine = 0;
    int tools = 0;
    for( const item_location &loc : who.all_items_loc() ) {
        if( loc ) {
            food += loc->is_food() && ( !who.is_active() || who.will_eat( *loc ).success() ) ? 1 : 0;
            medicine += loc->is_medication() ? 1 : 0;
            tools += loc->is_tool() ? 1 : 0;
        }
    }
    return supply_need( food, medicine, tools );
}
inline bool matches( need wanted, const item &it )
{
    return ( wanted == need::food && it.is_food() ) ||
           ( wanted == need::medicine && it.is_medication() ) ||
           ( wanted == need::tools && it.is_tool() );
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

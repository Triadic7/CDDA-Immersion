#pragma once
#ifndef CATA_SRC_IMMERSION_LIFE_H
#define CATA_SRC_IMMERSION_LIFE_H

#include <set>
#include "immersion_life_policy.h"
#include "immersion_community_policy.h"
#include "immersion_autonomy.h"
#include "immersion_humanity.h"
#include "immersion_living_world.h"
#include "item_location.h"
#include "itype.h"

namespace immersion_life
{
inline constexpr const char *events_key = "imm_life_events";
inline constexpr const char *ambition_key = "imm_life_ambition";
inline constexpr const char *return_key = "imm_life_excursion_return";
inline constexpr const char *danger_key = "imm_life_danger_tile";
inline constexpr const char *danger_time_key = "imm_life_danger_time";
// Saved through native character variables. Voluntary work preferences never
// override native hunger, thirst, combat, direct orders or mission duties.
inline std::string priority_key( need resource )
{
    return "imm_work_priority_" + std::to_string( static_cast<int>( resource ) );
}
inline int work_priority( const npc &who, need resource )
{
    const auto key = priority_key( resource );
    return std::clamp( immersion_autonomy::number( who, key.c_str(), 1 ), 0, 3 );
}
inline bool may_suggest_work( const npc &who )
{
    return who.is_active() && !who.is_enemy() && !who.is_dead_state() &&
           !who.is_hallucination() && !who.is_fake() && !who.has_companion_mission() &&
           ( who.is_player_ally() || ( who.get_known_to_u() && who.op_of_u.trust >= 5 &&
             !who.is_shopkeeper() && !who.is_guarding() && who.get_unique_id().empty() &&
             who.chatbin.missions_assigned.empty() && who.mission == NPC_MISSION_NULL ) );
}
inline constexpr const char *community_key = "imm_life_community";
inline constexpr const char *work_home_key = "imm_community_work_home";
inline constexpr const char *work_until_key = "imm_community_work_until";
inline constexpr const char *work_local_pending_key = "imm_community_work_revalidate";
inline constexpr const char *work_requested_key = "imm_work_requested";
inline constexpr const char *work_collected_key = "imm_work_collected";
inline constexpr const char *work_delivered_key = "imm_work_delivered";
inline constexpr const char *work_stage_key = "imm_work_stage";
inline constexpr const char *work_target_key = "imm_work_target";
inline immersion_community::work_progress work_progress( const npc &who )
{
    using immersion_community::work_stage;
    const int quota = std::clamp( immersion_autonomy::number( who, work_requested_key, 4 ), 1, 4 );
    const int delivered = std::clamp( immersion_autonomy::number( who, work_delivered_key ), 0, quota );
    return { quota, std::clamp( immersion_autonomy::number( who, work_collected_key ), 0, 100 ),
        delivered, delivered == quota ? work_stage::complete :
        static_cast<work_stage>( std::clamp( immersion_autonomy::number( who, work_stage_key ),
                                    0, static_cast<int>( work_stage::blocked ) ) ) };
}
inline void save_work_progress( npc &who, const immersion_community::work_progress &p )
{
    who.set_value( work_requested_key, p.requested );
    who.set_value( work_collected_key, p.collected );
    who.set_value( work_delivered_key, p.delivered );
    who.set_value( work_stage_key, static_cast<int>( p.stage ) );
}
inline void clear_work_ticket( npc &who )
{
    who.remove_value( immersion_npc_brain::community_job_key );
    who.remove_value( work_home_key );
    who.remove_value( work_until_key );
    who.remove_value( work_local_pending_key );
    for( const char *key : { work_requested_key, work_collected_key, work_delivered_key,
                            work_stage_key, work_target_key } ) { who.remove_value( key ); }
}
// Only a complete physical census issues or renews a ticket. Native saves
// retain the identity and expiry, never a map pointer or a physical claim.
inline void publish_work_ticket( npc &who, need resource, const tripoint_abs_omt &home, int observed, int requested = 4 )
{
    if( !immersion_community::valid_work_resource( static_cast<int>( resource ) ) ) {
        clear_work_ticket( who );
        return;
    }
    using immersion_community::work_stage;
    const auto *old_home = who.maybe_get_value( work_home_key );
    const auto old = work_progress( who );
    const bool same = old_home && old_home->is_tripoint() &&
        project_to<coords::omt>( old_home->tripoint() ) == home &&
        immersion_community::work_ticket_live( immersion_autonomy::number( who, immersion_npc_brain::community_job_key ),
            observed, immersion_autonomy::number( who, work_until_key ), true, true, work_priority( who, resource ) ) &&
        immersion_autonomy::number( who, immersion_npc_brain::community_job_key ) == static_cast<int>( resource ) && !old.complete();
    immersion_community::work_progress updated;
    if( same ) {
        updated = old;
        updated.requested = old.delivered + std::min( old.requested - old.delivered, std::clamp( requested, 1, 4 ) );
        if( updated.stage == work_stage::regional_planned || updated.stage == work_stage::regional_travelling ||
            immersion_community::regional_finished( updated.stage ) ) { updated.stage = work_stage::requested; }
    } else { updated.requested = std::clamp( requested, 1, 4 ); }
    save_work_progress( who, updated );
    who.remove_value( work_target_key );
    who.remove_value( work_local_pending_key );
    who.set_value( immersion_npc_brain::community_job_key, static_cast<int>( resource ) );
    who.set_value( work_home_key, project_to<coords::ms>( home ) );
    who.set_value( work_until_key, immersion_npc_brain::deadline_after( observed,
                   immersion_community::work_ticket_seconds ) );
}
inline need work_ticket( const npc &who, int now, bool eligible )
{
    const auto *membership = who.maybe_get_value( community_key );
    const auto *home = who.maybe_get_value( work_home_key );
    const bool same_home = membership && membership->is_tripoint() && home && home->is_tripoint() &&
                           project_to<coords::omt>( membership->tripoint() ) ==
                           project_to<coords::omt>( home->tripoint() );
    const int resource = immersion_autonomy::number( who, immersion_npc_brain::community_job_key );
    if( !immersion_community::valid_work_resource( resource ) || work_progress( who ).complete() ) { return need::none; }
    const auto job = static_cast<need>( resource );
    return immersion_community::work_ticket_live( resource, now,
        immersion_autonomy::number( who, work_until_key ), same_home,
        eligible, work_priority( who, job ) ) ? job : need::none;
}
inline bool note_work( npc &who, need resource, immersion_community::work_evidence evidence, int portions )
{
    if( resource == need::none || !who.is_active() || who.is_enemy() ||
        who.maybe_get_value( work_local_pending_key ) ||
        work_ticket( who, immersion_autonomy::now(), true ) != resource || portions <= 0 ) { return false; }
    const auto prior = work_progress( who );
    const auto p = immersion_community::progress( prior, evidence, portions, true );
    if( p.stage != prior.stage || p.delivered != prior.delivered || p.collected != prior.collected ) {
        save_work_progress( who, p );
    }
    return true;
}
inline bool regional_work( npc &who, immersion_community::work_stage stage,
                           const tripoint_abs_omt &target )
{
    using immersion_community::work_stage;
    if( who.is_active() || work_ticket( who, immersion_autonomy::now(), true ) == need::none ) {
        return false;
    }
    auto p = work_progress( who );
    const auto *old = who.maybe_get_value( work_target_key );
    if( stage == work_stage::regional_planned ) {
        if( immersion_community::regional_finished( p.stage ) ) { return false; }
        who.set_value( work_target_key, project_to<coords::ms>( target ) );
    } else if( !old || !old->is_tripoint() || project_to<coords::omt>( old->tripoint() ) != target ||
               ( p.stage != work_stage::regional_planned && p.stage != work_stage::regional_travelling ) ) {
        return false;
    }
    if( p.stage == stage ) { return false; }
    p.stage = stage;
    save_work_progress( who, p );
    return true;
}
inline bool set_work_priority( npc &who, need resource, int priority )
{
    if( !may_suggest_work( who ) || resource == need::none ||
        static_cast<int>( resource ) < 0 ||
        static_cast<int>( resource ) > static_cast<int>( need::water ) ) {
        return false;
    }
    who.set_value( priority_key( resource ), std::clamp( priority, 0, 3 ) );
    if( priority <= 0 && immersion_autonomy::number( who, immersion_npc_brain::community_job_key ) ==
        static_cast<int>( resource ) ) {
        clear_work_ticket( who );
    }
    return true;
}
inline constexpr const char *rebuild_supply_site_key = "imm_build_supply_site";
inline constexpr const char *rebuild_supply_until_key = "imm_build_supply_until";
inline bool rebuild_supply_live( const npc &who )
{
    const auto *site = who.maybe_get_value( rebuild_supply_site_key );
    const auto *home = who.maybe_get_value( community_key );
    return who.is_active() && !who.is_dead_state() && !who.is_enemy() &&
           site && site->is_tripoint() && home && home->is_tripoint() &&
           project_to<coords::omt>( site->tripoint() ) == who.pos_abs_omt() &&
           project_to<coords::omt>( home->tripoint() ) == who.pos_abs_omt() &&
           who.get_hunger() < 100 && who.get_thirst() < 80 &&
           work_priority( who, need::materials ) > 0 &&
           immersion_community::lease_live( immersion_autonomy::now(),
               immersion_autonomy::number( who, rebuild_supply_until_key ), true );
}
inline void clear_rebuild_supply( npc &who )
{
    who.remove_value( rebuild_supply_site_key );
    who.remove_value( rebuild_supply_until_key );
}
// Shared physical conflict view for facility, storage, sleep and construction
// adapters. The caller excludes itself; no additional map or actor is loaded.
inline void append_physical_claims( const npc &who, int at, std::set<tripoint_abs_ms> &out )
{
    namespace aut = immersion_autonomy;
    if( !who.is_active() || who.is_dead_state() || who.is_fake() || who.is_hallucination() ||
        who.in_vehicle || who.maybe_get_value( "imm_brain_wait_safe" ) ) { return; }
    const auto append = [&]( const char *key ) {
        const auto *claim = who.maybe_get_value( key );
        if( claim && claim->is_tripoint() && claim->tripoint().z() == who.posz() ) {
            out.insert( claim->tripoint() );
        }
    };
    if( aut::facility_claim_live( who, at ) ) {
        append( "imm_facility_claim" );
        append( "imm_facility_resource" );
    }
    if( rebuild_supply_live( who ) ) { append( rebuild_supply_site_key ); }
    if( immersion_community::lease_live( at, aut::number( who, "imm_stock_claim_until" ),
        who.maybe_get_value( immersion_living_world::return_key ) ||
        who.maybe_get_value( immersion_living_world::retrieve_key ) ) ) {
        append( "imm_stock_claim" );
    }
    if( immersion_community::lease_live( at, aut::number( who, "imm_sleep_claim_until" ), true ) ) {
        append( "imm_sleep_claim" );
    }
}
inline bool mutually_nonhostile( const npc &a, const npc &b )
{
    return a.attitude_to( b ) != Creature::Attitude::HOSTILE &&
           b.attitude_to( a ) != Creature::Attitude::HOSTILE;
}
inline constexpr const char *need_key = "imm_life_need";
inline constexpr const char *request_key = "imm_life_request_time";
inline constexpr const char *shortage_since_key = "imm_life_shortage_since";
inline constexpr const char *relocation_key = "imm_life_relocated";
inline constexpr const char *knowledge_key = "imm_life_knowledge";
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
    if( ( !get_option<bool>( "IMM_SURVIVOR_NETWORK" ) && !get_option<bool>( "IMM_NPC_AUTONOMY" ) ) || !who.getID().is_valid() ||
        who.is_fake() || who.is_hallucination() || who.is_dead_state() ) {
        return;
    }
    if( get_option<bool>( "IMM_NPC_AUTONOMY" ) && kind == event_kind::prepared_food ) {
        note_work( who, need::food, immersion_community::work_evidence::produced, 1 );
    }
    auto events = observations( who );
    if( remember( events, { kind, immersion_autonomy::now(), where.x(), where.y(), where.z() } ) ) {
        who.set_value( events_key, encode( events ) );
    }
}
inline bool drink_candidate( const item &it )
{
    // Do not count untreated/salt water as a potable reserve. Native will_eat
    // remains authoritative for actual consumption and pickup.
    return it.is_food() && !it.is_medication() && it.get_comestible() &&
           it.get_comestible()->quench > 0 && it.typeId() != itype_id( "water" ) &&
           it.typeId() != itype_id( "water_salt" ) && it.typeId() != itype_id( "water_pool" );
}
inline bool packaged_drink( const item &it )
{
    if( !it.is_watertight_container() ) {
        return false;
    }
    const auto contents = it.all_items_top();
    return contents.size() == 1 && contents.front() &&
           drink_candidate( *contents.front() ) && immersion_autonomy::safe_supply_activity( *contents.front() ) &&
           contents.front()->mission_id < 0 &&
           contents.front()->get_owner().is_null() && contents.front()->get_old_owner().is_null();
}
// A whole bottle may be transferred without touching its liquid separately.
// Never transfer mixed, protected, stolen, active or nested cargo.
inline bool transferable_drink( const item &bottle, const faction_id &owner )
{
    if( !bottle.is_watertight_container() ) {
        return false;
    }
    const auto contents = bottle.all_items_top();
    if( contents.size() != 1 || !contents.front() ) {
        return false;
    }
    const item &drink = *contents.front();
    return drink_candidate( drink ) && drink.all_items_top().empty() &&
           immersion_autonomy::safe_supply_activity( drink ) && !drink.is_favorite && drink.mission_id < 0 &&
           !drink.type->drop_action && !drink.has_flag( flag_id( "MISSION_ITEM" ) ) &&
           drink.get_old_owner().is_null() &&
           ( drink.get_owner().is_null() || drink.get_owner() == owner );
}
inline bool matches( need wanted, const item &it )
{
    return ( wanted == need::food && it.is_food() && !it.is_medication() &&
             !it.made_of_from_type( phase_id::LIQUID ) ) ||
           ( wanted == need::water && ( drink_candidate( it ) || packaged_drink( it ) ) ) ||
           ( wanted == need::medicine && ( it.is_medication() || it.type->get_use( "heal" ) != nullptr ) ) ||
           ( wanted == need::tools && it.is_tool() ) ||
           ( wanted == need::materials && material( it.typeId().str() ) );
}
// Categorized community storage is a routing preference, not an item or
// ownership conversion. Mixed or protected cargo is checked by native callers.
inline bool storage_accepts( immersion_community::storage_kind kind, const item &it )
{
    using immersion_community::storage_kind;
    switch( kind ) {
        case storage_kind::general: return true;
        case storage_kind::food: return matches( need::food, it );
        case storage_kind::water: return drink_candidate( it ) ||
                    transferable_drink( it, it.get_owner() );
        case storage_kind::medicine: return matches( need::medicine, it );
        case storage_kind::tools: return matches( need::tools, it );
        case storage_kind::materials: return matches( need::materials, it );
        case storage_kind::books: return it.is_book();
    }
    return false;
}
inline bool wanted_resource( const npc &who, const item &it )
{
    const auto wanted = static_cast<need>( immersion_autonomy::number( who, need_key ) );
    return matches( wanted, it ) && !prototype( it.typeId().str() ) &&
           immersion_autonomy::safe_supply_activity( it ) && it.mission_id < 0 && it.get_owner().is_null() &&
           it.get_old_owner().is_null() && !it.has_flag( flag_id( "MISSION_ITEM" ) ) &&
           ( wanted != need::food || who.will_eat( it ).success() ) &&
           ( wanted != need::water ||
             ( drink_candidate( it ) && who.will_eat( it ).success() ) ||
             ( packaged_drink( it ) && who.will_eat( *it.all_items_top().front() ).success() ) );
}
// Only the exact unowned physical source is collected. Capacity and ownership
// are revalidated after walking to it; source removal happens after insertion.
inline bool collectable_unowned( const item &it )
{
    return !it.is_null() && immersion_autonomy::safe_supply_activity( it ) &&
           !it.is_favorite && it.mission_id < 0 && !it.type->drop_action &&
           !it.has_flag( flag_id( "MISSION_ITEM" ) ) && it.get_owner().is_null() &&
           it.get_old_owner().is_null() && !it.has_var( immersion_living_world::stockpile_key ) &&
           !prototype( it.typeId().str() );
}
inline bool collect_unowned( npc &who, item_location &source )
{
    if( !source || ( source.where() != item_location::type::map &&
         source.where() != item_location::type::vehicle ) ||
        !collectable_unowned( *source ) || !who.can_take_that( *source ) ) {
        return false;
    }
    item cargo = *source;
    const bool bottle = packaged_drink( cargo );
    cargo.set_owner( who );
    if( bottle ) { cargo.all_items_top().front()->set_owner( who ); }
    return immersion_living_world::transfer_after_insert( [&]() {
        return static_cast<bool>( who.i_add( std::move( cargo ), false, nullptr, nullptr, false, false ) );
    }, [&]() {
        source.remove_item();
    } );
}
inline int item_portions( const item &it )
{
    return portions( it.count_by_charges(), it.charges );
}
inline int work_portions( need resource, const item &it )
{
    if( resource == need::water && it.is_watertight_container() &&
        it.all_items_top().size() == 1 && drink_candidate( *it.all_items_top().front() ) ) {
        return item_portions( *it.all_items_top().front() );
    }
    return matches( resource, it ) ? ( resource == need::tools ? 1 : item_portions( it ) ) : 0;
}
inline reserves carried( npc &who )
{
    reserves r;
    for( const item_location &loc : who.all_items_loc() ) {
        if( !loc || loc->mission_id >= 0 || !immersion_autonomy::safe_supply_activity( *loc ) || !loc->get_old_owner().is_null() ||
            ( !loc->get_owner().is_null() && loc->get_owner() != who.get_fac_id() ) ||
            prototype( loc->typeId().str() ) ) {
            continue;
        }
        r.food += matches( need::food, *loc ) &&
                  ( !who.is_active() || who.will_eat( *loc ).success() ) ? item_portions( *loc ) : 0;
        // Nested liquids appear separately in all_items_loc; do not double-count bottles.
        r.water += drink_candidate( *loc ) &&
                   ( !who.is_active() || who.will_eat( *loc ).success() ) ? item_portions( *loc ) : 0;
        r.medicine += matches( need::medicine, *loc ) ? item_portions( *loc ) : 0;
        r.tools += matches( need::tools, *loc ) ? 1 : 0;
        r.materials += matches( need::materials, *loc ) ? item_portions( *loc ) : 0;
    }
    return r;
}
inline need shortages( npc &who, need communal = need::none )
{
    const reserves r = carried( who );
    const need wanted = community_objective( resource_need( r, role( who ), who.get_hunger(), who.get_thirst() ),
                        communal, r, who.get_hunger(), who.get_thirst() );
    if( immersion_autonomy::number( who, need_key, -1 ) != static_cast<int>( wanted ) ||
        !who.maybe_get_value( shortage_since_key ) ) {
        who.set_value( shortage_since_key, immersion_autonomy::now() );
    }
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
    const std::string kind_key = std::string( request_key ) + "_" + std::to_string( static_cast<int>( wanted ) );
    if( now >= immersion_autonomy::number( who, kind_key.c_str(), -6 * 60 * 60 ) + 6 * 60 * 60 ) {
        record( who, request_event( wanted ), who.pos_abs_omt() );
        who.set_value( kind_key, now );
    }
}
// Knowledge is separate from broadcast evidence: hearing a warning does not
// make the listener a witness. Copy only bounded, actual observed events.
inline std::vector<event> knowledge( const npc &who )
{
    const diag_value *saved = who.maybe_get_value( knowledge_key );
    return saved && saved->is_str() ? decode( saved->str() ) : std::vector<event>{};
}
inline void exchange_knowledge( npc &listener, const npc &speaker )
{
    auto known = knowledge( listener );
    std::vector<event> combined = known;
    const auto share = [&]( const std::vector<event> &source ) {
        for( event e : source ) {
            if( fresh( e, immersion_autonomy::now() ) &&
                ( e.kind == event_kind::danger || e.kind == event_kind::artifact_seen || e.kind == event_kind::siege_near ||
                  e.kind == event_kind::scavenged || e.kind == event_kind::water_source ) ) {
                e.reported = true;
                combined.push_back( e );
            }
        }
    };
    share( observations( speaker ) );
    std::stable_sort( combined.begin(), combined.end(), []( const event &a, const event &b ) { return a.when < b.when; } );
    known.clear();
    for( const event &e : combined ) {
        if( fresh( e, immersion_autonomy::now() ) ) { remember( known, e ); }
    }
    listener.set_value( knowledge_key, encode( known ) );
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
// Community care is a consent-based extension of native allied treatment.
inline constexpr const char *care_permission_key = "imm_allow_community_care";
inline bool community_care_enabled( const npc &who )
{
    return immersion_autonomy::number( who, care_permission_key, 1 ) != 0;
}
inline bool community_care_allowed( const npc &medic, const npc &patient )
{
    if( &medic == &patient || medic.is_enemy() || patient.is_enemy() ||
        !mutually_nonhostile( medic, patient ) ||
        !medic.is_active() || !patient.is_active() || medic.is_dead_state() || patient.is_dead_state() ||
        medic.is_fake() || patient.is_fake() || medic.is_hallucination() || patient.is_hallucination() ||
        medic.has_companion_mission() || patient.has_companion_mission() ||
        !community_care_enabled( medic ) || !community_care_enabled( patient ) ||
        medic.posz() != patient.posz() ) { return false; }
    const auto l = immersion_humanity::load( medic );
    const auto r = immersion_humanity::load( patient );
    const auto *ab = immersion_humanity::find( l, patient.getID().get_value() );
    const auto *ba = immersion_humanity::find( r, medic.getID().get_value() );
    if( ( ab && ab->affinity <= -15 ) || ( ba && ba->affinity <= -15 ) ) { return false; }
    const diag_value *home = medic.maybe_get_value( community_key );
    const diag_value *their = patient.maybe_get_value( community_key );
    return ( home && home->is_tripoint() && their && their->is_tripoint() &&
             home->tripoint() == their->tripoint() ) ||
           ( ab && ba && ab->affinity >= 20 && ba->affinity >= 20 );
}
} // namespace immersion_life
#endif

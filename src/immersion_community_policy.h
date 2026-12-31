#pragma once
#ifndef CATA_SRC_IMMERSION_COMMUNITY_POLICY_H
#define CATA_SRC_IMMERSION_COMMUNITY_POLICY_H
#include <algorithm>
#include <array>
#include <string>
#include <cstddef>
#include <vector>
#include "immersion_life_policy.h"

namespace immersion_community
{
using immersion_life::need;
using immersion_life::profession;
using immersion_life::reserves;
struct member {
    int id = 0;
    profession role = profession::general;
    need job = need::none;
    bool available = true;
    int motivation = 0;
    // By need enum; measured native skill, not assumed profession skill.
    std::array<int, 6> skill{};
    // 0 disables voluntary work in this category; 1 normal, 2 preferred, 3 high.
    std::array<int, 6> priority{{ 1, 1, 1, 1, 1, 1 }};
    need previous_job = need::none;
    // The adapter confirms live matching intent; a saved job alone is not a claim.
    need committed_job = need::none;
    int requested = 0;
};
// One persisted order; only confirmed physical delivery credits the quota.
enum class work_stage { requested, collecting, produced, regional_planned, regional_travelling,
                        surveyed, blocked, complete };
enum class work_evidence { collected, produced, delivered };
struct work_progress {
    int requested = 4;
    int collected = 0;
    int delivered = 0;
    work_stage stage = work_stage::requested;
    bool complete() const { return delivered >= requested; }
};
inline work_progress progress( work_progress p, work_evidence evidence, int portions, bool local )
{
    if( !local || portions <= 0 || p.complete() ) { return p; }
    if( evidence == work_evidence::collected ) {
        p.collected = std::min( 100, p.collected + std::min( portions, 100 ) );
        p.stage = work_stage::collecting;
    } else if( evidence == work_evidence::produced ) {
        p.stage = work_stage::produced;
    } else {
        p.delivered += std::min( portions, p.requested - p.delivered );
        p.stage = p.complete() ? work_stage::complete : work_stage::collecting;
    }
    return p;
}
inline bool regional_finished( work_stage s )
{
    return s == work_stage::surveyed || s == work_stage::blocked;
}
inline bool community_conflict( bool hostile, int own, int other )
{
    return hostile || own <= -35 || ( own <= -15 && other <= -15 );
}
// A work ticket is an observed shortage request, not a physical item claim.
inline constexpr int work_ticket_seconds = 6 * 60 * 60;
inline bool valid_work_resource( int resource )
{
    return resource > static_cast<int>( need::none ) && resource <= static_cast<int>( need::water );
}
inline bool work_ticket_live( int resource, int now, int until, bool same_home,
                              bool eligible, int priority )
{
    return valid_work_resource( resource ) && same_home && eligible && priority > 0 &&
           until > now && static_cast<long long>( until ) - now <= work_ticket_seconds;
}
// One authority gate for the local planner and regional route scheduler.
enum class work_authority { none, awaiting_observation, local, regional };
inline work_authority authority( bool valid_ticket, bool active, bool regional_control,
                                 bool matching_board, bool revalidation_pending )
{
    if( !valid_ticket ) { return work_authority::none; }
    if( active ) {
        return matching_board && !revalidation_pending ? work_authority::local :
               work_authority::awaiting_observation;
    }
    return regional_control ? work_authority::regional : work_authority::none;
}
// Try actual local production before a generic acquisition trip. Native
// adapters still determine feasibility; the request is not a promised yield.
inline bool workshop_resource( need resource )
{
    return resource == need::medicine || resource == need::tools || resource == need::materials;
}
// Small verified list of ordinary recipes; native eligibility and ingredient
// checks still decide what can actually be made. No batch or free output.
inline std::array<const char *, 4> workshop_recipes( need resource )
{
    switch( resource ) {
        case need::medicine: return {{ "bandages_makeshift", "bandages", "adhesive_bandages", nullptr }};
        case need::tools: return {{ "hammer", "screwdriver", nullptr, nullptr }};
        case need::materials: return {{ "thread", "nail", nullptr, nullptr }};
        default: return {{ nullptr, nullptr, nullptr, nullptr }};
    }
}
inline bool prefer_local_production( need resource, bool rebuild_available,
                                     bool workshop_available = false )
{
    return resource == need::food || resource == need::water ||
           ( resource == need::materials && rebuild_available ) ||
           ( workshop_available && workshop_resource( resource ) );
}
inline bool assignment_changed( need old_job, need new_job )
{
    return old_job != new_job;
}
struct demand {
    need resource = need::none;
    int available = 0;
    int target = 0;
    int deficit() const {
        return std::max( 0, target - std::max( 0, available ) );
    }
    int slots() const {
        return ( deficit() + 3 ) / 4;
    }
};
inline std::array<demand, 5> demands( const reserves &r, int residents )
{
    const int n = std::clamp( residents, 0, 512 );
    return {{ { need::water, r.water, n * 2 }, { need::food, r.food, n * 2 },
              { need::medicine, r.medicine, n }, { need::tools, r.tools, ( n + 1 ) / 2 },
              { need::materials, r.materials, n } }};
}
inline int aptitude( profession role, need resource )
{
    if( role == profession::scout ) {
        return 2;
    }
    if( resource == need::medicine && role == profession::medic ) {
        return 4;
    }
    if( ( resource == need::food || resource == need::water ) &&
        ( role == profession::cook || role == profession::farmer ) ) {
        return 4;
    }
    if( ( resource == need::tools || resource == need::materials ) &&
        ( role == profession::mechanic || role == profession::carpenter ||
          role == profession::electrician || role == profession::tailor ) ) {
        return 4;
    }
    return 0;
}
inline int aptitude( const member &resident, need resource )
{
    const auto index = static_cast<std::size_t>( resource );
    return aptitude( resident.role, resource ) +
           ( index < resident.skill.size() ? std::clamp( resident.skill[index], 0, 10 ) : 0 );
}
inline int work_priority( const member &resident, need resource )
{
    const auto index = static_cast<std::size_t>( resource );
    return index < resident.priority.size() ? std::clamp( resident.priority[index], 0, 3 ) : 0;
}
inline int work_score( const member &resident, need resource )
{
    return aptitude( resident, resource ) + ( work_priority( resident, resource ) - 1 ) * 20 +
           ( resident.previous_job == resource ? 3 : 0 );
}
// A shortage generates finite work slots instead of sending every resident
// after the same item. These are requests, not fabricated delivered supplies.
inline std::vector<member> assign( const reserves &r, std::vector<member> residents )
{
    std::sort( residents.begin(), residents.end(), []( const member &a, const member &b ) {
        return a.id < b.id;
    } );
    residents.erase( std::unique( residents.begin(), residents.end(),
    []( const member &a, const member &b ) { return a.id == b.id; } ), residents.end() );
    for( member &m : residents ) { m.job = need::none; m.requested = 0; }
    if( residents.size() < 2 ) { return residents; }
    const int count = static_cast<int>( residents.size() );
    const auto shortages = demands( r, count );
    std::array<int, 5> remaining{};
    for( std::size_t i = 0; i < shortages.size(); ++i ) {
        remaining[i] = shortages[i].slots();
        for( member &m : residents ) {
            if( remaining[i] > 0 && m.job == need::none &&
                m.committed_job == shortages[i].resource &&
                m.previous_job == m.committed_job && work_priority( m, m.committed_job ) > 0 ) {
                m.job = m.committed_job;
                --remaining[i];
            }
        }
    }
    const auto assign_one = [&]( const demand &d ) {
        const auto alternative = [&]( const member &resident ) {
            int best = 0;
            for( const demand &later : shortages ) {
                if( later.resource != d.resource && later.deficit() > 0 &&
                    work_priority( resident, later.resource ) > 0 ) {
                    best = std::max( best, work_score( resident, later.resource ) );
                }
            }
            return best;
        };
        auto best = residents.end();
        for( auto it = residents.begin(); it != residents.end(); ++it ) {
            if( it->available && it->job == need::none && work_priority( *it, d.resource ) > 0 &&
                ( best == residents.end() ||
                work_score( *it, d.resource ) > work_score( *best, d.resource ) ||
                ( work_score( *it, d.resource ) == work_score( *best, d.resource ) &&
                  ( alternative( *it ) < alternative( *best ) ||
                    ( alternative( *it ) == alternative( *best ) &&
                      it->motivation > best->motivation ) ) ) ) ) {
                best = it;
            }
        }
        if( best == residents.end() ) { return false; }
        best->job = d.resource;
        return true;
    };
    // Alternate water/food demand while either is short. A severe water
    // deficit must not monopolize every worker when food is also exhausted.
    while( remaining[0] > 0 || remaining[1] > 0 ) {
        bool assigned = false;
        for( std::size_t i = 0; i < 2; ++i ) {
            if( remaining[i] > 0 && assign_one( shortages[i] ) ) {
                --remaining[i];
                assigned = true;
            }
        }
        if( !assigned ) { break; }
    }
    for( std::size_t i = 2; i < shortages.size(); ++i ) {
        for( int j = 0; j < remaining[i]; ++j ) {
            if( !assign_one( shortages[i] ) ) { break; }
        }
    }
    for( const demand &d : shortages ) {
        int outstanding = d.deficit();
        for( member &m : residents ) {
            if( m.job == d.resource ) {
                m.requested = std::min( 4, outstanding );
                outstanding -= m.requested;
            }
        }
    }
    return residents;
}
// Keep private surplus separate from resources available to other residents.
// Credits represent at most one member's individual share of the target.
inline reserves private_credit( const reserves &r )
{
    return { std::clamp( r.food, 0, 2 ), std::clamp( r.medicine, 0, 1 ),
             std::clamp( r.tools, 0, 1 ), std::clamp( r.materials, 0, 1 ),
             std::clamp( r.water, 0, 2 ) };
}
inline void add_reserves( reserves &r, const reserves &a )
{
    const auto add = []( int x, int y ) {
        return std::clamp( x, 0, 1000000 ) + std::min( std::clamp( y, 0, 1000000 ),
                1000000 - std::clamp( x, 0, 1000000 ) );
    };
    r.food = add( r.food, a.food );
    r.water = add( r.water, a.water );
    r.medicine = add( r.medicine, a.medicine );
    r.tools = add( r.tools, a.tools );
    r.materials = add( r.materials, a.materials );
}
// Exploration is only a resource task when the planner selected that resource.
inline bool matches_commitment( need job, immersion_autonomy::goal task, need selected )
{
    using immersion_autonomy::goal;
    switch( task ) {
        case goal::meal: return job == need::food;
        case goal::water: return job == need::water;
        case goal::repair: return job == need::tools;
        case goal::care: return job == need::medicine;
        case goal::rebuild: return job == need::materials;
        case goal::fabricate: return workshop_resource( job ) && job == selected;
        case goal::explore: return job != need::none && job == selected;
        default: return false;
    }
}
// Prioritize immediate blood loss and infection over routine dressings.
inline int triage_score( bool bleed, bool infect, bool bite, bool bandage,
                         bool disinfect, int hp, int distance )
{
    return ( bleed ? 1000 : 0 ) + ( infect ? 250 : 0 ) + ( bite ? 100 : 0 ) +
           ( bandage ? 20 : 0 ) + ( disinfect ? 10 : 0 ) +
           ( 100 - std::clamp( hp, 0, 100 ) ) - std::clamp( distance, 0, 20 );
}
// Only observed barriers count; a damaged lock is not an intact defense.
inline int entrance_defense( bool closed, bool locked, int damage )
{
    if( !closed ) { return 0; }
    return std::max( 0, ( locked ? 5 : 2 ) - std::clamp( damage, 0, 5 ) );
}
inline bool security_lock_allowed( bool threatened_evacuation, bool compatible, bool occupied,
                                   bool damaged, bool complete_roster, bool everyone_inside )
{
    return !threatened_evacuation && compatible && !occupied && !damaged &&
           complete_roster && everyone_inside;
}
// Favor real shelters over an open rally location, and never deliberately
// direct survivors closer to the observed threat than their current shelter.
inline int evacuation_score( int home_distance, int threat_distance, int initial_threat_distance,
                             bool shelter )
{
    if( home_distance < 2 || home_distance > 6 || threat_distance <= initial_threat_distance ) {
        return -1;
    }
    const int travel_penalty = home_distance >= 4 ? home_distance - 4 : 4 - home_distance;
    return ( shelter ? 1000 : 0 ) + 10 * std::clamp( threat_distance, 0, 100 ) -
           5 * travel_penalty;
}
// These identifiers only describe observed furnishings. They do not grant
// heat, fuel, ingredients, recipes, tools or permission to take items.
enum class facility { none, kitchen, workshop, library, rest, water, medical, sleeping, storage, count };
inline facility classify( const std::string &id, bool workbench, bool seat )
{
    if( id == "f_stove" || id == "f_woodstove" || id == "f_oven" ) {
        return facility::kitchen;
    }
    if( id == "f_sink" || id == "f_water_source" ) { return facility::water; }
    if( id == "f_bookcase" || id == "f_bookshelf" ) { return facility::library; }
    if( id == "f_medical_cabinet" || id == "f_exam_table" ) { return facility::medical; }
    if( id == "f_bed" || id == "f_makeshift_bed" || id == "f_bunkbed" ) { return facility::sleeping; }
    if( workbench ) { return facility::workshop; }
    if( seat ) { return facility::rest; }
    return facility::none;
}
// Rebuild only simple, previously observed freestanding furnishings.
inline bool rebuildable_furniture( const std::string &id )
{
    return id == "f_chair" || id == "f_table" || id == "f_bench" ||
           id == "f_bookcase" || id == "f_bookshelf" || id == "f_bed" ||
           id == "f_makeshift_bed" || id == "f_counter" || id == "f_workbench";
}
// Persistent location identity is independent of observation freshness.
// Lifetime successful-use counter of a remembered physical identity.
inline constexpr int facility_completion_cap = 1000000;
inline int completed_facility_use( int previous )
{
    return std::min( std::clamp( previous, 0, facility_completion_cap ) + 1,
                     facility_completion_cap );
}
inline constexpr std::size_t facility_memory_cap = 96;
inline constexpr int facility_memory_seconds = 6 * 60 * 60;
enum class facility_state { unknown, observed, missing, stale };
inline bool valid_facility( int value )
{
    return value > static_cast<int>( facility::none ) && value < static_cast<int>( facility::count );
}
inline facility_state memory_state( int now, int observed, bool missing )
{
    if( observed < 0 || observed > now ) { return facility_state::unknown; }
    if( static_cast<long long>( now ) - observed > facility_memory_seconds ) {
        return facility_state::stale;
    }
    return missing ? facility_state::missing : facility_state::observed;
}
// Only a directly observed unchanged floor with an empty furniture slot
// preserves the old identity as missing. Replacement never authorizes demolition.
enum class fixture_change { remember, missing, forget };
inline fixture_change observe_fixture( bool recognized, bool empty, bool same_floor,
                                       bool previously_known )
{
    if( recognized ) { return fixture_change::remember; }
    if( previously_known && empty && same_floor ) { return fixture_change::missing; }
    return fixture_change::forget;
}
inline bool rebuildable_floor( bool same_floor, bool empty_furniture, bool safe, bool occupied )
{
    return same_floor && empty_furniture && safe && !occupied;
}
inline constexpr std::size_t facility_count = static_cast<std::size_t>( facility::count );
// Appended categories are save-compatible; legacy registered tiles are general.
enum class storage_kind : int { general, food, water, medicine, tools, materials, books };
// A physical container can suggest a default category when first used.
inline storage_kind fixture_storage( facility kind, bool container )
{
    if( !container ) { return storage_kind::general; }
    switch( kind ) {
        case facility::library: return storage_kind::books;
        case facility::medical: return storage_kind::medicine;
        case facility::workshop: return storage_kind::tools;
        default: return storage_kind::general;
    }
}
inline bool valid_storage_kind( int value )
{
    return value >= 0 && value <= static_cast<int>( storage_kind::books );
}
inline int storage_preference( storage_kind kind, bool compatible )
{
    return kind == storage_kind::general ? 1 : compatible ? 2 : 0;
}

inline int observed_stock( const reserves &r, need value )
{
    switch( value ) {
        case need::food: return r.food;
        case need::water: return r.water;
        case need::medicine: return r.medicine;
        case need::tools: return r.tools;
        case need::materials: return r.materials;
        default: return 0;
    }
}
// Trend is an observed net inventory change, not a physiological consumption
// estimate. Only comparable samples 30 minutes to 6 hours apart are projected.
// Positive net changes are not assumed to repeat.
struct reserve_forecast {
    bool known = false;
    int net_change = 0;
    int projected_six_hours = 0;
};
inline reserve_forecast forecast( int current, int previous, int elapsed_minutes )
{
    current = std::clamp( current, 0, 1000000 );
    previous = std::clamp( previous, 0, 1000000 );
    if( elapsed_minutes < 30 || elapsed_minutes > 360 ) {
        return {};
    }
    const int change = current - previous;
    const long long projected = current + std::min( 0LL,
        static_cast<long long>( change ) * 360 / elapsed_minutes );
    return { true, change, static_cast<int>( std::max( 0LL, projected ) ) };
}
// A project may reserve only its missing quantity. Adjacent claims expire
// unless physical work or collection renews them.
inline int project_shortfall( int required, int carried )
{
    return std::max( 0, std::clamp( required, 0, 1000 ) -
                     std::clamp( carried, 0, 1000 ) );
}
inline int project_pickup( int required, int carried, int available, int cap )
{
    return std::max( 0, std::min( { project_shortfall( required, carried ), available, cap } ) );
}
// Route a real deliverable before unrelated cargo; finished loans and sorting
// retain precedence so a facility is not deprived of its borrowed property.
inline int delivery_rank( need assigned, bool matches_assignment, bool returning_loan )
{
    return returning_loan ? 3 : assigned != need::none && matches_assignment ? 2 : 1;
}
inline int delivery_destination_rank( int cargo_rank, int storage_rank )
{
    return storage_rank == 0 ? 0 : 3 * std::clamp( cargo_rank, 1, 3 ) +
           std::clamp( storage_rank, 1, 2 );
}
// Limit a partial transfer to real surplus and keep a personal reserve.
inline int transfer_quantity( int stack, int reserve, int keep, int cap )
{
    return std::max( 0, std::min( { stack, std::max( 0, reserve - keep ), cap } ) );
}
inline bool lease_live( int now, int until, bool valid_owner )
{
    return valid_owner && until > now && static_cast<long long>( until ) - now <= 600;
}
}
#endif

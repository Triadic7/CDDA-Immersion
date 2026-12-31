#pragma once
#ifndef CATA_SRC_IMMERSION_LIFE_POLICY_H
#define CATA_SRC_IMMERSION_LIFE_POLICY_H

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>
#include "immersion_autonomy_policy.h"

namespace immersion_life
{
enum class event_kind : int { visited, scavenged, danger, returned, shared, community, arrived, stored, supplies_shared, vehicle_seen,
                              request_food, request_medicine, request_tools, request_materials, request_water, siege_near, settlement_shortage, evacuated, resettled, read_book, repaired, prepared_food, secured, water_source, settlement_water, artifact_seen, treated_survivor, left_shortage, rebuilt, expedition_departed, expedition_surveyed, community_delivery, fabricated_supplies };
struct event {
    event_kind kind;
    int when;
    int x;
    int y;
    int z;
    bool reported = false;
};
inline constexpr int capacity = 12;
inline constexpr int lifetime = 24 * 60 * 60;
inline constexpr int repeat_delay = 60 * 60;
inline bool fresh( const event &e, int now )
{
    return e.when >= 0 && e.when <= now && now - e.when < lifetime;
}
inline bool same( const event &a, const event &b )
{
    return a.kind == b.kind && a.x == b.x && a.y == b.y && a.z == b.z;
}
inline std::vector<event> decode( const std::string &s )
{
    std::vector<event> out;
    if( s.size() > 2048 ) {
        return out;
    }
    std::istringstream in( s );
    int kind, sent;
    event e{};
    while( out.size() < capacity && in >> kind >> e.when >> e.x >> e.y >> e.z >> sent ) {
        if( kind < 0 || kind > static_cast<int>( event_kind::fabricated_supplies ) ||
            e.when < 0 || e.z < -20 || e.z > 20 || ( sent != 0 && sent != 1 ) ) {
            return {};
        }
        e.kind = static_cast<event_kind>( kind );
        e.reported = sent != 0;
        out.push_back( e );
    }
    return out;
}
inline std::string encode( const std::vector<event> &events )
{
    std::ostringstream out;
    for( const event &e : events ) {
        out << static_cast<int>( e.kind ) << ' ' << e.when << ' ' << e.x << ' ' << e.y
            << ' ' << e.z << ' ' << e.reported << '\n';
    }
    return out.str();
}
inline int priority( event_kind kind )
{
    switch( kind ) {
        case event_kind::evacuated: case event_kind::siege_near: return 6;
        case event_kind::danger: case event_kind::artifact_seen: return 5;
        case event_kind::settlement_shortage: case event_kind::resettled: case event_kind::left_shortage: return 4;
        case event_kind::request_water: case event_kind::request_food: case event_kind::settlement_water: return 4;
        case event_kind::scavenged: case event_kind::supplies_shared: case event_kind::community_delivery: return 3;
        case event_kind::community: case event_kind::arrived: return 2;
        default: return 1;
    }
}
// Only genuine critical observations may interrupt the regular schedule.
inline bool urgent_report( event_kind kind )
{
    return priority( kind ) >= 5;
}
inline int report_delay( event_kind kind )
{
    switch( kind ) {
        case event_kind::evacuated: case event_kind::resettled: case event_kind::left_shortage: return 0;
        case event_kind::danger: case event_kind::artifact_seen: case event_kind::siege_near: return repeat_delay;
        case event_kind::settlement_shortage: case event_kind::request_water:
        case event_kind::request_food: case event_kind::settlement_water: return 2 * repeat_delay;
        default: return 4 * repeat_delay;
    }
}
inline bool remember( std::vector<event> &events, const event &e )
{
    events.erase( std::remove_if( events.begin(), events.end(), [&]( const event &old ) {
        return !fresh( old, e.when );
    } ), events.end() );
    if( e.kind == event_kind::evacuated || e.kind == event_kind::left_shortage ) {
        events.erase( std::remove_if( events.begin(), events.end(), [&]( const event &old ) {
            return old.x == e.x && old.y == e.y && old.z == e.z &&
                   ( old.kind == event_kind::siege_near || old.kind == event_kind::settlement_shortage || old.kind == event_kind::settlement_water );
        } ), events.end() );
    }
    if( std::any_of( events.begin(), events.end(), [&]( const event &old ) {
        return same( old, e ) && ( old.when == e.when || e.when - old.when < std::max( repeat_delay, report_delay( e.kind ) ) );
    } ) ) {
        return false;
    }
    if( events.size() >= capacity ) {
        // Prefer evicting already reported or low-priority older observations.
        const auto rank = []( const event &v ) { return v.reported ? 0 : priority( v.kind ); };
        const auto weakest = std::min_element( events.begin(), events.end(),
        [&]( const event &a, const event &b ) { return rank( a ) < rank( b ); } );
        if( rank( *weakest ) > priority( e.kind ) ) {
            return false;
        }
        events.erase( weakest );
    }
    events.push_back( e );
    return true;
}
template<typename Accept>
inline int next_report( const std::vector<event> &events, int now, Accept accept )
{
    int best = -1;
    for( int i = 0; i < static_cast<int>( events.size() ); ++i ) {
        if( !events[i].reported && fresh( events[i], now ) && accept( events[i] ) &&
            ( best < 0 || priority( events[i].kind ) >= priority( events[best].kind ) ) ) {
            best = i;
        }
    }
    return best;
}

inline int next_report( const std::vector<event> &events, int now )
{
    return next_report( events, now, []( const event & ) { return true; } );
}
enum class need : int { none, food, medicine, tools, materials, water };
enum class profession : int { general, medic, mechanic, electrician, carpenter, scout, farmer, cook, tailor };
inline profession profession_for( const std::string &id )
{
    if( id == "NC_EC_SS_MEDIC" ) { return profession::medic; }
    if( id == "NC_EC_SS_MECHANIC" ) { return profession::mechanic; }
    if( id == "NC_EC_SS_ELECTRICIAN" ) { return profession::electrician; }
    if( id == "NC_EC_SS_CARPENTER" ) { return profession::carpenter; }
    if( id == "NC_EC_SS_SCOUT" ) { return profession::scout; }
    if( id == "NC_EC_SS_FARMER" ) { return profession::farmer; }
    if( id == "NC_EC_SS_COOK" ) { return profession::cook; }
    if( id == "NC_EC_SS_TAILOR" ) { return profession::tailor; }
    return profession::general;
}
inline immersion_autonomy::goal professional_task( profession role )
{
    using immersion_autonomy::goal;
    switch( role ) {
        case profession::medic: case profession::scout: case profession::farmer: return goal::explore;
        case profession::mechanic: case profession::electrician:
        case profession::carpenter: case profession::tailor: return goal::repair;
        case profession::cook: return goal::meal;
        default: return goal::none;
    }
}
// Only a tie-break among player-authorized jobs at the same assigned priority.
inline bool preferred_job( profession role, const std::string &id )
{
    switch( role ) {
        case profession::mechanic: return id == "ACT_VEHICLE_REPAIR";
        case profession::electrician: return id == "ACT_MULTIPLE_DIS";
        case profession::carpenter: return id == "ACT_MULTIPLE_CONSTRUCTION" ||
                   id == "ACT_MULTIPLE_CHOP_PLANKS";
        case profession::farmer: return id == "ACT_MULTIPLE_FARM";
        case profession::cook: return id == "ACT_MULTIPLE_BUTCHER" || id == "ACT_MULTIPLE_FISH";
        default: return false;
    }
}
inline bool material( const std::string &id )
{
    return id == "rag" || id == "thread" || id == "scrap" || id == "wire" ||
           id == "duct_tape" || id == "solder" || id == "nail" || id == "splinter" ||
           id == "2x4" || id == "plywood" || id == "board";
}
inline bool prototype( const std::string &id )
{
    return id.compare( 0, 6, "ec_lp_" ) == 0;
}
inline bool custom_visit( const std::string &id )
{
    // Only small ground-level residential/work sites, never authored occupied
    // shelters, large facilities, laboratories or their roof/floor variants.
    return id == "ec_bi_cottage" || id == "ec_scp_abandoned_work_camp";
}
inline bool specialist_home( const std::string &id )
{
    return id == "ec_ss_relief" || id == "ec_ss_repair" ||
           id == "ec_ss_woodland" || id == "ec_ss_garden";
}
enum class site_kind { ordinary, residential, industrial, medical, relief, transport, research, other };
inline site_kind classify_site( const std::string &id )
{
    const auto starts = [&]( const char *p ) { return id.rfind( p, 0 ) == 0; };
    if( starts( "ec_lp_" ) || starts( "ec_aq_platform_" ) ) { return site_kind::research; }
    if( starts( "ec_le_field_hospital_" ) || starts( "ec_vc_medical_" ) ||
        id == "ec_ss_relief" ) { return site_kind::medical; }
    if( starts( "ec_le_" ) ) { return site_kind::relief; }
    if( starts( "ec_aq_shipyard_" ) || starts( "ec_aq_repair_" ) ||
        starts( "ec_ms_auto_" ) || starts( "ec_ms_hydro_" ) ||
        id == "ec_scp_abandoned_work_camp" || id == "ec_ss_repair" ) { return site_kind::industrial; }
    if( starts( "ec_ms_airport_" ) || starts( "ec_aq_terminal_" ) ||
        starts( "ec_aq_ferry_terminal_" ) ) { return site_kind::transport; }
    if( starts( "ec_vc_residential_" ) || starts( "ec_vc_mixed_" ) ||
        id == "ec_bi_cottage" || id == "ec_ss_garden" || id == "ec_ss_woodland" ) { return site_kind::residential; }
    return starts( "ec_" ) ? site_kind::other : site_kind::ordinary;
}
struct reserves {
    int food = 0;
    int medicine = 0;
    int tools = 0;
    int materials = 0;
    int water = 0;
};
inline need resource_need( const reserves &r, profession role, int hunger = 0, int thirst = 0 )
{
    if( thirst >= 80 && r.water == 0 ) { return need::water; }
    if( hunger >= 100 && r.food < 2 ) { return need::food; }
    if( r.water == 0 ) { return need::water; }
    if( r.food < 2 ) { return need::food; }
    if( r.medicine < ( role == profession::medic ? 3 : 1 ) ) { return need::medicine; }
    if( r.tools == 0 ) { return need::tools; }
    if( professional_task( role ) == immersion_autonomy::goal::repair && r.materials < 2 ) {
        return need::materials;
    }
    return need::none;
}
inline event_kind request_event( need wanted )
{
    switch( wanted ) {
        case need::food: return event_kind::request_food;
        case need::medicine: return event_kind::request_medicine;
        case need::tools: return event_kind::request_tools;
        case need::water: return event_kind::request_water;
        default: return event_kind::request_materials;
    }
}
// Charge counts are a bounded portion estimate, not an arbitrary conversion to calories.
inline int portions( bool by_charges, int charges )
{
    return by_charges ? std::clamp( charges, 0, 100 ) : 1;
}
inline need community_shortage( const reserves &r, int residents )
{
    if( residents < 2 ) { return need::none; }
    if( r.water < residents * 2 ) { return need::water; }
    if( r.food < residents * 2 ) { return need::food; }
    if( r.medicine < residents ) { return need::medicine; }
    if( r.tools < ( residents + 1 ) / 2 ) { return need::tools; }
    if( r.materials < residents ) { return need::materials; }
    return need::none;
}
// An assigned collection job can override nonurgent personal discretionary
// shortages, but never the survivor's basic food or water needs.
inline need community_objective( need personal, need communal, const reserves &r, int hunger, int thirst )
{
    if( hunger >= 100 || thirst >= 80 || personal == need::food || personal == need::water ) {
        return personal;
    }
    if( communal == need::water && r.water < 5 ) { return communal; }
    if( communal == need::food && r.food < 5 ) { return communal; }
    if( communal == need::medicine && r.medicine < 4 ) { return communal; }
    if( communal == need::tools && r.tools < 3 ) { return communal; }
    if( communal == need::materials && r.materials < 5 ) { return communal; }
    return personal;
}
// Withdrawal is for personal consumption/equipment; a communal collection
// request must never be satisfied by withdrawing the same community's stock.
// Recipe inputs, care supplies and loans are separate physical adapters.
inline need withdrawal_need( const reserves &r, profession role, int hunger, int thirst )
{
    return resource_need( r, role, hunger, thirst );
}
inline bool surplus( const reserves &r, need wanted )
{
    switch( wanted ) {
        case need::food: return r.food > 2;
        case need::medicine: return r.medicine > 3;
        case need::tools: return r.tools > 2;
        case need::materials: return r.materials > 3;
        case need::water: return r.water > 2;
        default: return false;
    }
}
inline need supply_need( int food, int medicine, int tools )
{
    return food < 2 ? need::food : medicine == 0 ? need::medicine :
           tools == 0 ? need::tools : need::none;
}
inline bool preferred_site( need wanted, const std::string &id )
{
    return ( ( wanted == need::food || wanted == need::water ) &&
               ( id.compare( 0, 9, "s_grocery" ) == 0 || id.compare( 0, 5, "s_gas" ) == 0 ) ) ||
           ( wanted == need::medicine && id.compare( 0, 7, "s_pharm" ) == 0 ) ||
           ( ( wanted == need::tools || wanted == need::materials ) &&
             ( id.compare( 0, 10, "s_hardware" ) == 0 || id == "ec_scp_abandoned_work_camp" ) ) ||
           ( wanted == need::food && id == "ec_bi_cottage" );
}
// Relocate only an unanchored independent actor after a persistent shortage
// and actual arrival at a plausible resource site, with a day-long cooldown.
inline bool relocation_allowed( need wanted, int shortage_age, int since_move,
                                bool has_stockpile, bool preferred, bool safe_site )
{
    return ( wanted == need::food || wanted == need::water ) &&
           shortage_age >= 12 * 60 * 60 && since_move >= 24 * 60 * 60 &&
           (!has_stockpile || shortage_age >= 48 * 60 * 60) && preferred && safe_site;
}
enum class ambition : int { keeper, scholar, maker, explorer, neighbor, provider };
inline ambition choose_ambition( bool organized, bool reader, bool hardworking,
                                 bool wanderer, bool sociable )
{
    return reader ? ambition::scholar : organized ? ambition::keeper :
           hardworking ? ambition::maker : wanderer ? ambition::explorer :
           sociable ? ambition::neighbor : ambition::provider;
}
inline immersion_autonomy::goal ambition_task( ambition a )
{
    using immersion_autonomy::goal;
    switch( a ) {
        case ambition::keeper: return goal::storage;
        case ambition::scholar: return goal::study;
        case ambition::maker: return goal::repair;
        case ambition::explorer: return goal::explore;
        case ambition::neighbor: return goal::leisure;
        default: return goal::meal;
    }
}
} // namespace immersion_life
#endif

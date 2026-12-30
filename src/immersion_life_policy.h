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
enum class event_kind : int { visited, scavenged, danger, returned, shared, community, arrived };
struct event {
    event_kind kind;
    int when;
    int x;
    int y;
    int z;
    bool reported = false;
};
inline constexpr int capacity = 4;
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
    if( s.size() > 512 ) {
        return out;
    }
    std::istringstream in( s );
    int kind, sent;
    event e{};
    while( out.size() < capacity && in >> kind >> e.when >> e.x >> e.y >> e.z >> sent ) {
        if( kind < 0 || kind > static_cast<int>( event_kind::arrived ) ||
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
inline bool remember( std::vector<event> &events, const event &e )
{
    events.erase( std::remove_if( events.begin(), events.end(), [&]( const event &old ) {
        return !fresh( old, e.when );
    } ), events.end() );
    if( std::any_of( events.begin(), events.end(), [&]( const event &old ) {
        return same( old, e ) && e.when - old.when < repeat_delay;
    } ) ) {
        return false;
    }
    if( events.size() >= capacity ) {
        events.erase( events.begin() );
    }
    events.push_back( e );
    return true;
}
inline int priority( event_kind kind )
{
    switch( kind ) {
        case event_kind::danger: return 4;
        case event_kind::scavenged: return 3;
        case event_kind::community: case event_kind::arrived: return 2;
        default: return 1;
    }
}
inline int next_report( const std::vector<event> &events, int now )
{
    int best = -1;
    for( int i = 0; i < static_cast<int>( events.size() ); ++i ) {
        if( !events[i].reported && fresh( events[i], now ) &&
            ( best < 0 || priority( events[i].kind ) >= priority( events[best].kind ) ) ) {
            best = i;
        }
    }
    return best;
}

enum class need : int { none, food, medicine, tools };
inline need supply_need( int food, int medicine, int tools )
{
    return food < 2 ? need::food : medicine == 0 ? need::medicine :
           tools == 0 ? need::tools : need::none;
}
inline bool preferred_site( need wanted, const std::string &id )
{
    return ( wanted == need::food && id.compare( 0, 9, "s_grocery" ) == 0 ) ||
           ( wanted == need::medicine && id.compare( 0, 7, "s_pharm" ) == 0 ) ||
           ( wanted == need::tools && id.compare( 0, 10, "s_hardware" ) == 0 );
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

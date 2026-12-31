#pragma once
#ifndef CATA_SRC_IMMERSION_HUMANITY_POLICY_H
#define CATA_SRC_IMMERSION_HUMANITY_POLICY_H

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <sstream>
#include <vector>

namespace immersion_humanity
{
// Stable NPC identity assigns independent habits without altering mutations or RNG.
enum class habit { homebody, wanderer, sociable, loner, organized, disorganized,
                   hardworking, laid_back, curious };
inline habit habit_for( int id, int slot )
{
    uint32_t seed = static_cast<uint32_t>( id ) ^ ( 0x9e3779b9U * ( slot + 1U ) );
    seed ^= seed >> 16;
    seed *= 0x7feb352dU;
    seed ^= seed >> 15;
    // Distinct axes guarantee no contradictory pair.
    return slot == 0 ? static_cast<habit>( seed % 4U ) :
           static_cast<habit>( 4U + seed % 5U );
}
inline bool has_habit( int id, habit h )
{
    return habit_for( id, 0 ) == h || habit_for( id, 1 ) == h;
}
// Directed, bounded records; IDs are native character IDs, never names.
inline constexpr size_t max_contacts = 24;
enum class event_kind { chat = 1, treatment, attack, death, shared_food, shared_supplies };
struct memory {
    event_kind event;
    int when;
};
inline constexpr size_t max_memories = 4;
struct contact {
    int id = 0;
    int affinity = 0;
    int last = 0;
    std::vector<memory> memories;
};
using ledger = std::vector<contact>;
inline contact *find( ledger &entries, int id )
{
    const auto it = std::find_if( entries.begin(), entries.end(),
    [id]( const contact &c ) { return c.id == id; } );
    return it == entries.end() ? nullptr : &*it;
}
// Read-only relationship queries must not mutate the saved ledger.
inline const contact *find( const ledger &entries, int id )
{
    const auto it = std::find_if( entries.begin(), entries.end(),
    [id]( const contact &c ) { return c.id == id; } );
    return it == entries.end() ? nullptr : &*it;
}
inline contact &touch( ledger &entries, int id, int now, int delta )
{
    contact *c = find( entries, id );
    if( !c ) {
        if( entries.size() >= max_contacts ) {
            const auto weakest = std::min_element( entries.begin(), entries.end(),
            []( const contact &a, const contact &b ) {
                const int aa = std::abs( a.affinity );
                const int bb = std::abs( b.affinity );
                return aa == bb ? a.last < b.last : aa < bb;
            } );
            entries.erase( weakest );
        }
        entries.push_back( { id, 0, now, {} } );
        c = &entries.back();
    }
    c->affinity = std::clamp( c->affinity + std::clamp( delta, -100, 100 ), -100, 100 );
    c->last = now;
    return *c;
}
// One actual event per call, capped history and per-event cooldown.
inline bool remember( ledger &entries, int id, int now, event_kind kind, int delta,
                      int cooldown )
{
    if( id <= 0 ) {
        return false;
    }
    if( const contact *c = find( entries, id ) ) {
        for( const memory &m : c->memories ) {
            if( m.event == kind && ( static_cast<int64_t>( now ) - m.when < cooldown ) ) {
                return false;
            }
        }
    }
    contact &c = touch( entries, id, now, delta );
    if( c.memories.size() >= max_memories ) {
        c.memories.erase( c.memories.begin() );
    }
    c.memories.push_back( { kind, now } );
    return true;
}
inline std::string encode( const ledger &entries )
{
    std::ostringstream out;
    for( const contact &c : entries ) {
        out << c.id << ' ' << c.affinity << ' ' << c.last;
        for( const memory &m : c.memories ) {
            out << ' ' << static_cast<int>( m.event ) << ' ' << m.when;
        }
        out << '\n';
    }
    return out.str();
}
inline ledger decode( const std::string &saved )
{
    ledger result;
    if( saved.size() > 8192 ) {
        return result;
    }
    std::istringstream in( saved );
    std::string line;
    while( result.size() < max_contacts && std::getline( in, line ) ) {
        std::istringstream row( line );
        contact c;
        if( !( row >> c.id >> c.affinity >> c.last ) ) {
            continue;
        }
        int kind;
        int when;
        while( c.memories.size() < max_memories && row >> kind >> when ) {
            if( kind >= 1 && kind <= static_cast<int>( event_kind::shared_supplies ) ) {
                c.memories.push_back( { static_cast<event_kind>( kind ), when } );
            }
        }
        if( c.id > 0 && !find( result, c.id ) ) {
            c.affinity = std::clamp( c.affinity, -100, 100 );
            result.push_back( c );
        }
    }
    return result;
}
} // namespace immersion_humanity
#endif

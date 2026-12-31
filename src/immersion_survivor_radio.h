#pragma once
#ifndef CATA_SRC_IMMERSION_SURVIVOR_RADIO_H
#define CATA_SRC_IMMERSION_SURVIVOR_RADIO_H

#include <cstdint>
#include <limits>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace immersion_survivor_radio
{
// Native tower frequencies are nonnegative. This sentinel cannot collide with one.
constexpr int frequency = -1;
constexpr int minutes_per_day = 1440;
constexpr int contact_range = 180;
constexpr int retry_window = 20;
constexpr int poll_minutes = 5;
constexpr int urgent_spacing = 15 * 60;
constexpr int landmark_delay = 4 * 60 * 60;
constexpr int danger_delay = 60 * 60;
constexpr int chatter_delay = 30 * 60;
constexpr bool in_contact_range( int distance, int vertical_difference )
{
    return distance >= 0 && distance <= contact_range && vertical_difference >= -2 && vertical_difference <= 2;
}

// Stable daily schedule, independent of reception, region, reload and number of radios.
// One randomized minute in each disjoint daily window; never a catch-up queue.
constexpr uint32_t mix( uint32_t v )
{
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    return v ^ ( v >> 16 );
}

constexpr int daily_count( int day )
{
    return 12 + mix( static_cast<uint32_t>( day ) ^ 0xab2019u ) % 9;
}

constexpr int scheduled_minute( int day, int slot )
{
    const int count = daily_count( day );
    const int start = slot * minutes_per_day / count;
    const int end = ( slot + 1 ) * minutes_per_day / count;
    // Leave a quiet margin on both sides of a window to avoid clustered calls.
    constexpr int margin = 20;
    return start + margin + mix( static_cast<uint32_t>( day ) ^
                                 ( 0x9e3779b9u * ( slot + 1 ) ) ) %
           ( end - start - 2 * margin );
}

constexpr bool is_scheduled( int day, int minute )
{
    if( minute < 0 || minute >= minutes_per_day ) {
        return false;
    }
    for( int slot = 0; slot < daily_count( day ); ++slot ) {
        if( scheduled_minute( day, slot ) == minute ) {
            return true;
        }
    }
    return false;
}

// A retry is a new live attempt, not a queue of missed messages.
constexpr int open_slot( int day, int minute )
{
    if( day < 0 || minute < 0 || minute >= minutes_per_day ) {
        return -1;
    }
    for( int slot = 0; slot < daily_count( day ); ++slot ) {
        const int start = scheduled_minute( day, slot );
        if( minute >= start && minute - start <= retry_window ) {
            return day * minutes_per_day + start;
        }
    }
    return -1;
}
constexpr bool regular_poll( int elapsed, int last_slot )
{
    if( elapsed < 0 ) {
        return false;
    }
    const int slot = open_slot( elapsed / minutes_per_day, elapsed % minutes_per_day );
    return slot >= 0 && slot > last_slot && ( elapsed - slot ) % poll_minutes == 0;
}
constexpr bool urgent_poll( int elapsed )
{
    return elapsed >= 0 && elapsed % poll_minutes == 0;
}
constexpr int roster_limit( int x, int y )
{
    return 6 + mix( static_cast<uint32_t>( x ) ^ mix( static_cast<uint32_t>( y ) ) ) % 5;
}
// Internal semantic cooldowns only: no transcript or player-facing history.
using recent_reports = std::vector<std::pair<std::string, int>>;
constexpr size_t recent_cap = 256;
constexpr int recent_lifetime = 48 * 60 * 60;
inline std::string location_key( const std::string &kind, int x, int y, int z )
{
    return kind + ":" + std::to_string( x ) + ":" + std::to_string( y ) + ":" +
           std::to_string( z );
}
inline bool available( const recent_reports &recent, const std::string &key, int now,
                       int delay = recent_lifetime )
{
    return std::none_of( recent.begin(), recent.end(), [&]( const auto &entry ) {
        return entry.first == key && entry.second <= now &&
               now - entry.second < delay;
    } );
}
inline bool urgent_ready( const recent_reports &recent, int now )
{
    return std::none_of( recent.begin(), recent.end(), [&]( const auto &entry ) {
        return entry.second <= now && now - entry.second < urgent_spacing;
    } );
}
inline bool already_covered( const recent_reports &recent, const std::string &key, int observed,
                             int now = std::numeric_limits<int>::max() )
{
    return std::any_of( recent.begin(), recent.end(), [&]( const auto &entry ) {
        return entry.first == key && entry.second >= observed && entry.second <= now;
    } );
}
inline void record( recent_reports &recent, const std::string &key, int now )
{
    recent.erase( std::remove_if( recent.begin(), recent.end(), [&]( const auto &entry ) {
        return entry.first == key || entry.second > now || now - entry.second >= recent_lifetime;
    } ), recent.end() );
    if( recent.size() >= recent_cap ) {
        recent.erase( recent.begin() );
    }
    recent.emplace_back( key, now );
}
inline std::string personal_key( const std::string &location, int id )
{
    return location + ":npc:" + std::to_string( id );
}
inline size_t dispatchable_population( size_t members, int remaining, bool /*abstract_group*/ )
{
    if( remaining <= 0 || members == 0 ) {
        return 0;
    }
    return std::min( members, static_cast<size_t>( remaining ) );
}
} // namespace immersion_survivor_radio
#endif // CATA_SRC_IMMERSION_SURVIVOR_RADIO_H

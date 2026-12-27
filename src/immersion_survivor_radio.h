#pragma once
#ifndef CATA_SRC_IMMERSION_SURVIVOR_RADIO_H
#define CATA_SRC_IMMERSION_SURVIVOR_RADIO_H

#include <cstdint>

namespace immersion_survivor_radio
{
// Native tower frequencies are nonnegative. This sentinel cannot collide with one.
constexpr int frequency = -1;
constexpr int minutes_per_day = 1440;
constexpr int contact_range = 60;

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
    return 4 + mix( static_cast<uint32_t>( day ) ^ 0xab2019u ) % 5;
}

constexpr int scheduled_minute( int day, int slot )
{
    const int count = daily_count( day );
    const int start = slot * minutes_per_day / count;
    const int end = ( slot + 1 ) * minutes_per_day / count;
    // Leave a quiet margin on both sides of a window to avoid clustered calls.
    constexpr int margin = 15;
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

constexpr int roster_limit( int x, int y )
{
    return 6 + mix( static_cast<uint32_t>( x ) ^ mix( static_cast<uint32_t>( y ) ) ) % 5;
}
} // namespace immersion_survivor_radio
#endif // CATA_SRC_IMMERSION_SURVIVOR_RADIO_H

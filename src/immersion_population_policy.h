#pragma once
#ifndef CATA_SRC_IMMERSION_POPULATION_POLICY_H
#define CATA_SRC_IMMERSION_POPULATION_POLICY_H
#include <algorithm>
#include <cstddef>
#include <string>

namespace immersion_population
{
struct settings {
    int city_density = 2;
    int shelter_group = 2;
    int roaming_limit = 18;
};
// Presets are an explicit override; Custom preserves the three independent
// world options and keeps existing worlds' values unchanged.
inline settings effective_settings( const std::string &preset, settings custom )
{
    if( preset == "barren" ) { return { 0, 1, 0 }; }
    if( preset == "sparse" ) { return { 1, 1, 8 }; }
    if( preset == "normal" ) { return { 2, 2, 18 }; }
    if( preset == "crowded" ) { return { 3, 3, 36 }; }
    if( preset == "dense" ) { return { 4, 4, 64 }; }
    return { std::clamp( custom.city_density, 0, 4 ),
             std::clamp( custom.shelter_group, 1, 4 ),
             std::clamp( custom.roaming_limit, 0, 64 ) };
}
// Initial residents and future arrivals are deliberately independent.
inline int city_target( int city_size, int density )
{
    if( density <= 0 || city_size < 2 ) {
        return 0;
    }
    const int size = std::clamp( city_size, 2, 16 );
    return std::clamp( ( size * std::clamp( density, 1, 4 ) + 1 ) / 2, 1, 32 );
}
// Historical seed credit never falls when people migrate or die. On a retry,
// account for the real current resident count without counting seeded actors
// twice. This is conservative: it is not an identity-level lifetime census.
inline int reconcile_credit( int target, int credited, int observed )
{
    const int limit = std::clamp( target, 0, 32 );
    return std::clamp( std::max( credited, observed ), 0, limit );
}
inline int remaining( int target, int existing, int budget )
{
    return std::clamp( target - std::max( 0, existing ), 0, std::max( 0, budget ) );
}
inline int shelter_count( int residents, int group_size )
{
    const int size = std::clamp( group_size, 1, 4 );
    return ( std::max( 0, residents ) + size - 1 ) / size;
}
inline constexpr int initial_batch = 32;
inline constexpr int city_radius = 90;
inline constexpr int safe_distance = 6;
inline constexpr std::size_t seeded_city_cap = 16384;
// OMT range is two submaps per edge. Use explicit units at native API boundary.
inline constexpr int submap_radius( int omt_radius )
{
    return omt_radius * 2;
}
}
#endif

#pragma once
#ifndef CATA_SRC_IMMERSION_LIVING_WORLD_H
#define CATA_SRC_IMMERSION_LIVING_WORLD_H

#include <algorithm>
#include <string>
#include <vector>

namespace immersion_living_world
{
// The more constrained capacity governs inventory pressure. A zero-capacity
// NPC with no cargo is not overloaded; a nonzero load with no capacity is.
inline double occupancy( double used, double capacity )
{
    return capacity > 0 ? std::max( 0.0, used / capacity ) : used > 0 ? 1.0 : 0.0;
}

inline double pressure( double weight, double weight_capacity, double volume,
                        double volume_capacity )
{
    return std::max( occupancy( weight, weight_capacity ), occupancy( volume, volume_capacity ) );
}

inline bool return_for_storage( double load, bool already_returning )
{
    return load >= ( already_returning ? 0.55 : 0.75 );
}

inline bool prioritize_supplies( double load )
{
    return load >= 0.50;
}

inline bool suspend_scavenging( double load )
{
    return load >= 0.90;
}

inline bool routine_due( int id, int minute )
{
    return minute % 10 == ( id % 10 + 10 ) % 10;
}

// A failed native insertion leaves the original exactly where it was.
template<typename Insert, typename Remove>
bool transfer_after_insert( Insert insert, Remove remove )
{
    if( !insert() ) {
        return false;
    }
    remove();
    return true;
}

inline constexpr const char *stockpile_key = "imm_lw_stockpile";
inline constexpr const char *return_key = "imm_lw_return";
inline constexpr const char *study_key = "imm_lw_study";
// Community tokens are scoped to a validated, actually shared home.
inline std::string community_stockpile( int x, int y, int z )
{
    return "community:" + std::to_string( x ) + ":" + std::to_string( y ) + ":" +
           std::to_string( z );
}
inline bool shared_stock_access( const std::string &tag, const std::string &community )
{
    return !community.empty() && tag == community;
}
inline constexpr const char *stock_retry_key = "imm_lw_stock_retry";
inline constexpr const char *retrieve_key = "imm_lw_retrieve";

inline bool marked_study( const std::vector<std::string> &values )
{
    return values.size() == 1 && values.front() == study_key;
}
} // namespace immersion_living_world

#endif

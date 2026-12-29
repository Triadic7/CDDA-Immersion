#pragma once
#ifndef CATA_SRC_IMMERSION_HUMANITY_POLICY_H
#define CATA_SRC_IMMERSION_HUMANITY_POLICY_H

#include <algorithm>
#include <cstdint>
#include <string>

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
} // namespace immersion_humanity
#endif

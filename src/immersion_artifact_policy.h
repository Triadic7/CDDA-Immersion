#pragma once
#ifndef CATA_SRC_IMMERSION_ARTIFACT_POLICY_H
#define CATA_SRC_IMMERSION_ARTIFACT_POLICY_H

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

namespace immersion_artifact
{
enum class trait : unsigned {
    speed, strength, regeneration, armor, dexterity, perception, vitality,
    radiation, teleport, acceleration, electricity, paralysis, drain, mutation,
    light, darkness, mass, quiet, nether, acid,
    sluggish, weak, decay, fragile, dulled, instability, noise, erratic,
    discharge, burden, count
};
constexpr int trait_count = static_cast<int>( trait::count );
struct profile {
    std::array<int, trait_count> powers{};
    int quality = 0; // poor, average, good, exceptional
    int drop_roll = 100;
    bool female = false;
    int positive_count = 0;
    int negative_count = 0;

    int power( trait id ) const {
        return powers[static_cast<unsigned>( id )];
    }
};
inline int tier( std::string_view id )
{
    if( id == "mon_ec_artifact_zombie" ) { return 1; }
    if( id == "mon_ec_strange_zombie" ) { return 2; }
    if( id == "mon_ec_bizarre_zombie" ) { return 3; }
    return 0;
}
// Persist the seed; use a fixed versioned algorithm independent of global RNG
// state, the order in which monsters load, and the C++ standard library.
inline std::uint32_t next( std::uint32_t &seed )
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
inline int quality_for( int tier, int roll )
{
    constexpr int table[3][3] = {{80,98,100},{45,85,99},{15,55,95}};
    if( tier < 1 || tier > 3 ) { return 0; }
    return ( roll > table[tier-1][0] ) + ( roll > table[tier-1][1] ) +
           ( roll > table[tier-1][2] );
}
inline bool drops( int tier, int roll )
{
    return tier >= 1 && tier <= 3 && roll >= 1 &&
           roll <= ( tier == 1 ? 5 : tier == 2 ? 12 : 25 );
}
template<std::size_t N>
inline void shuffle( std::array<trait, N> &ids, std::uint32_t &bits )
{
    for( std::size_t i = N; i > 1; --i ) {
        std::swap( ids[i - 1], ids[next( bits ) % i] );
    }
}
inline profile generate( std::uint32_t seed, int stage )
{
    profile out;
    if( !seed || stage < 1 || stage > 3 ) { return out; }
    std::uint32_t bits = seed;
    out.female = next( bits ) % 2 != 0;
    const int quality_roll = 1 + next( bits ) % 100;
    out.quality = quality_for( stage, quality_roll );
    out.drop_roll = 1 + next( bits ) % 100;
    const int first = 1 + next( bits ) % 2;
    const int extra = next( bits ) % 2;
    const int neg_first = next( bits ) % 2;
    const int neg_extra = next( bits ) % 2;
    const int neg_last = next( bits ) % 2;
    out.positive_count = first + stage - 1 + ( stage == 3 ? extra : 0 );
    out.negative_count = stage == 1 ? neg_first : 1 + neg_extra + ( stage == 3 ? neg_last : 0 );
    std::array<trait, 20> positives = { trait::speed, trait::strength, trait::regeneration,
        trait::armor, trait::dexterity, trait::perception, trait::vitality, trait::radiation,
        trait::teleport, trait::acceleration, trait::electricity, trait::paralysis,
        trait::drain, trait::mutation, trait::light, trait::darkness, trait::mass,
        trait::quiet, trait::nether, trait::acid };
    std::array<trait, 10> negatives = { trait::sluggish, trait::weak, trait::decay,
        trait::fragile, trait::dulled, trait::instability, trait::noise, trait::erratic,
        trait::discharge, trait::burden };
    shuffle( positives, bits );
    shuffle( negatives, bits );
    // Rare mutation and nether powers stay possible at all stages. Their actual
    // triggers are rare rather than changing their random trait frequency.
    const int magnitude = stage + out.quality;
    for( int i = 0; i < out.positive_count; ++i ) {
        out.powers[static_cast<unsigned>( positives[i] )] = magnitude + static_cast<int>( i == 0 );
    }
    for( int i = 0; i < out.negative_count; ++i ) {
        out.powers[static_cast<unsigned>( negatives[i] )] = stage;
    }
    return out;
}
} // namespace immersion_artifact
#endif

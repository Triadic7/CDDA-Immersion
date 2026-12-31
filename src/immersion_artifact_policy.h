#pragma once
#ifndef CATA_SRC_IMMERSION_ARTIFACT_POLICY_H
#define CATA_SRC_IMMERSION_ARTIFACT_POLICY_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace immersion_artifact
{
// Abilities are named by JSON. These structures describe reusable engine
// operations, not a fixed roster of powers or relic forms.
struct enchantment_value {
    std::string id;
    int add = 0;
    double multiply = 0.0;
};
struct action {
    std::string kind;
    std::string id;
    int interval = 1;
    int one_in = 1;
    int base = 0;
    int per_power = 1;
    int cap = 1000000;
    int radius = 0;
    int radius_threshold = 1000000;
    int duration = 120;
};
struct ability {
    std::string id;
    bool positive = true;
    int introduced = 1;
    std::vector<enchantment_value> enchantments;
    std::map<std::string, int> modifiers;
    std::vector<std::string> native_attacks;
    std::vector<action> on_move;
    std::vector<action> pulse;
    std::vector<action> on_hit;
};
struct stage_rules {
    int stage = 0;
    int positive_base = 0;
    int negative_base = 0;
    std::vector<int> positive_roll_slots;
    std::vector<int> negative_roll_slots;
    std::array<int, 3> quality_thresholds{{100, 100, 100}};
    int drop_chance = 0;
    std::string relic_ruleset;
    int resonance_min = 0;
    int resonance_max = 0;
    int max_attributes = 0;
    int max_negative_power = 0;
};
struct configuration {
    std::vector<ability> abilities;
    int generation = 1;
    stage_rules rules;
};
struct profile {
    std::map<std::string, int> powers;
    int quality = 0;
    int drop_roll = 100;
    bool female = false;
    int positive_count = 0;
    int negative_count = 0;
    int power( const std::string &id ) const {
        const auto it = powers.find( id );
        return it == powers.end() ? 0 : it->second;
    }
};
// Version-one RNG and selection ordering retained for existing seeds.
inline std::uint32_t next( std::uint32_t &seed )
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
inline bool drops( const stage_rules &rules, int roll )
{
    return rules.stage > 0 && roll >= 1 && roll <= rules.drop_chance;
}
template<typename T>
inline void shuffle( std::vector<T> &ids, std::uint32_t &bits )
{
    for( std::size_t i = ids.size(); i > 1; --i ) {
        std::swap( ids[i - 1], ids[next( bits ) % i] );
    }
}
inline profile generate( std::uint32_t seed, const configuration &config, int generation = 0 )
{
    profile out;
    const stage_rules &rules = config.rules;
    if( !seed || rules.stage <= 0 ) {
        return out;
    }
    std::uint32_t bits = seed;
    out.female = next( bits ) % 2 != 0;
    const int quality_roll = 1 + next( bits ) % 100;
    for( int threshold : rules.quality_thresholds ) {
        out.quality += quality_roll > threshold;
    }
    out.drop_roll = 1 + next( bits ) % 100;
    std::array<int, 5> rolls{};
    for( int &roll : rolls ) {
        roll = next( bits ) % 2;
    }
    const auto count = [&]( int base, const std::vector<int> &slots ) {
        for( int slot : slots ) {
            if( slot >= 0 && slot < static_cast<int>( rolls.size() ) ) {
                base += rolls[slot];
            }
        }
        return base;
    };
    std::vector<std::string> positive;
    std::vector<std::string> negative;
    for( const ability &def : config.abilities ) {
        if( def.introduced <= ( generation > 0 ? generation : config.generation ) ) {
            ( def.positive ? positive : negative ).push_back( def.id );
        }
    }
    shuffle( positive, bits );
    shuffle( negative, bits );
    out.positive_count = std::clamp( count( rules.positive_base, rules.positive_roll_slots ),
                                     0, static_cast<int>( positive.size() ) );
    out.negative_count = std::clamp( count( rules.negative_base, rules.negative_roll_slots ),
                                     0, static_cast<int>( negative.size() ) );
    for( int i = 0; i < out.positive_count; ++i ) {
        out.powers[positive[i]] = rules.stage + out.quality + static_cast<int>( i == 0 );
    }
    for( int i = 0; i < out.negative_count; ++i ) {
        out.powers[negative[i]] = rules.stage;
    }
    return out;
}
// Loot rolls are independent of the host's trait rolls.
inline int resonance_target( std::uint32_t seed, const stage_rules &rules )
{
    std::uint32_t bits = seed ^ 0x9e3779b9U;
    return rules.resonance_min + next( bits ) %
           ( 1 + rules.resonance_max - rules.resonance_min );
}
inline int modifier( const configuration &config, const profile &selected, std::string_view id )
{
    int result = 0;
    for( const ability &def : config.abilities ) {
        const auto it = def.modifiers.find( std::string( id ) );
        if( it != def.modifiers.end() ) {
            result += it->second * selected.power( def.id );
        }
    }
    return result;
}
} // namespace immersion_artifact
#endif

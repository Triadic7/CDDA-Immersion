#pragma once
#ifndef CATA_SRC_IMMERSION_EQUIPMENT_COMPARE_H
#define CATA_SRC_IMMERSION_EQUIPMENT_COMPARE_H

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "bodypart.h"
#include "body_part_set.h"
#include "character.h"
#include "item.h"
#include "item_location.h"
#include "string_formatter.h"
#include "translations.h"

namespace immersion_ui
{
// Match actual body parts AND layers, not item names or broad clothing categories.
inline std::vector<bodypart_id> comparison_parts( const item &candidate, const item &worn )
{
    std::vector<bodypart_id> parts;
    if( &candidate == &worn || !candidate.is_armor() || !worn.is_armor() ) {
        return parts;
    }
    for( const bodypart_str_id &bp : candidate.get_covered_body_parts() ) {
        const bodypart_id id = bp.id();
        if( !worn.covers( id, false ) ) {
            continue;
        }
        const auto candidate_layers = candidate.get_layer( id );
        const auto worn_layers = worn.get_layer( id );
        if( std::any_of( candidate_layers.begin(), candidate_layers.end(), [&]( layer_level layer ) {
        return std::find( worn_layers.begin(), worn_layers.end(), layer ) != worn_layers.end();
        } ) ) {
            parts.push_back( id );
        }
    }
    return parts;
}

// A compact item-to-item comparison, never a prediction of total outfit protection.
inline std::string equipment_comparison( const item &candidate, Character &who )
{
    if( !candidate.is_armor() || who.is_worn( candidate ) ) {
        return {};
    }
    const item *best = nullptr;
    std::vector<bodypart_id> parts;
    int matches = 0;
    const auto worn_items = who.top_items_loc();
    for( const item_location &loc : worn_items ) {
        if( !loc || !who.is_worn( *loc ) ) {
            continue;
        }
        auto overlap = comparison_parts( candidate, *loc );
        if( !overlap.empty() ) {
            ++matches;
        }
        if( overlap.size() > parts.size() ) {
            best = &*loc;
            parts = std::move( overlap );
        }
    }
    if( !best ) {
        return _( "No same-layer worn item to compare." );
    }
    std::string result = string_format( _( "Compared with %s (worn → hovered)" ), best->tname() );
    if( matches > 1 ) {
        result += string_format( _( "\nClosest match of %d worn items" ), matches );
    }
    // Combine identical values on symmetric limbs to avoid repeating the same data.
    struct comparison_row {
        std::string names;
        std::string values;
    };
    std::vector<comparison_row> rows;
    for( const bodypart_id &bp : parts ) {
        const std::string values = string_format(
                _( "Coverage %d%% → %d%% | Enc. %d → %d | Warmth %d → %d\n"
                   "Bash %.1f → %.1f | Cut %.1f → %.1f | Bullet %.1f → %.1f" ),
                best->get_coverage( bp ), candidate.get_coverage( bp ),
                best->get_encumber( who, bp ), candidate.get_encumber( who, bp ),
                best->get_warmth( bp ), candidate.get_warmth( bp ),
                best->resist( damage_type_id( "bash" ), false, bp ),
                candidate.resist( damage_type_id( "bash" ), false, bp ),
                best->resist( damage_type_id( "cut" ), false, bp ),
                candidate.resist( damage_type_id( "cut" ), false, bp ),
                best->resist( damage_type_id( "bullet" ), false, bp ),
                candidate.resist( damage_type_id( "bullet" ), false, bp ) );
        auto row = std::find_if( rows.begin(), rows.end(), [&]( const comparison_row &r ) {
            return r.values == values;
        } );
        if( row == rows.end() ) {
            rows.push_back( { body_part_name( bp ), values } );
        } else {
            row->names += ", " + body_part_name( bp );
        }
    }
    for( const comparison_row &row : rows ) {
        result += "\n" + row.names + ":\n" + row.values;
    }
    result += "\n" + std::string( _( "Shared body parts only; not total outfit stats." ) );
    return result;
}
} // namespace immersion_ui
#endif

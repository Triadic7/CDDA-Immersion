#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_PLAN_H
#define CATA_SRC_IMMERSION_CAMP_PLAN_H

#include <algorithm>
#include <vector>
#include <tuple>
#include <utility>
#include "coordinates.h"
#include "line.h"

namespace immersion_camp
{
// One deterministic tile list is used by the preview, commit and regression tests.
enum class brush { single, line, outline, fill };
inline std::vector<tripoint_bub_ms> footprint( const tripoint_bub_ms &first,
        const tripoint_bub_ms &last, brush mode )
{
    if( first.z() != last.z() ) {
        return {};
    }
    if( mode == brush::single ) {
        return { last };
    }
    const int x0 = std::min( first.x(), last.x() );
    const int x1 = std::max( first.x(), last.x() );
    const int y0 = std::min( first.y(), last.y() );
    const int y1 = std::max( first.y(), last.y() );
    const long long width = static_cast<long long>( x1 ) - x0 + 1;
    const long long height = static_cast<long long>( y1 ) - y0 + 1;
    if( width > 576 || height > 576 || width * height > 576 ) {
        return {};
    }
    std::vector<tripoint_bub_ms> result;
    if( mode == brush::line ) {
        result.push_back( first );
        for( const tripoint &p : line_to( first.raw(), last.raw() ) ) {
            if( p != first.raw() ) {
                result.emplace_back( p );
            }
        }
    } else {
        for( int y = y0; y <= y1; ++y ) {
            for( int x = x0; x <= x1; ++x ) {
                if( mode == brush::fill || x == x0 || x == x1 || y == y0 || y == y1 ) {
                    result.emplace_back( x, y, first.z() );
                }
            }
        }
    }
    return result;
}
// Returns one row-major list of exact native zones, compacting horizontal runs.
// No overlapping rectangles are emitted for a line or perimeter.
inline std::vector<std::pair<tripoint_bub_ms, tripoint_bub_ms>> zone_runs(
    std::vector<tripoint_bub_ms> cells )
{
    std::sort( cells.begin(), cells.end(), []( const auto &a, const auto &b ) {
        return std::make_tuple( a.z(), a.y(), a.x() ) < std::make_tuple( b.z(), b.y(), b.x() );
    } );
    cells.erase( std::unique( cells.begin(), cells.end() ), cells.end() );
    std::vector<std::pair<tripoint_bub_ms, tripoint_bub_ms>> runs;
    for( const auto &p : cells ) {
        if( !runs.empty() && runs.back().second.z() == p.z() &&
            runs.back().second.y() == p.y() && runs.back().second.x() + 1 == p.x() ) {
            runs.back().second = p;
        } else {
            runs.emplace_back( p, p );
        }
    }
    return runs;
}

} // namespace immersion_camp
#endif

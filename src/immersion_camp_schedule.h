#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_SCHEDULE_H
#define CATA_SRC_IMMERSION_CAMP_SCHEDULE_H

#include <algorithm>
#include <cmath>

#include "calendar.h"
#include "math_parser_diag_value.h"
#include "npc.h"

namespace immersion_camp
{
// Native saved NPC variables require no new save schema. Missing or invalid settings
// keep existing behavior. A shift gates new autonomous work, never emergency AI.
inline int work_setting( const npc &worker, const char *key, int fallback, int maximum )
{
    const diag_value *value = worker.maybe_get_value( key );
    if( !value || !value->is_dbl() || !std::isfinite( value->dbl() ) ||
        value->dbl() < 0 || value->dbl() > maximum ) {
        return fallback;
    }
    return static_cast<int>( value->dbl() );
}

inline bool within_work_shift( int mode, int start, int end, int hour )
{
    if( mode == 2 ) {
        return false;
    }
    if( mode != 1 || start == end ) {
        return true;
    }
    // Half-open window; support night shifts crossing midnight.
    return start < end ? hour >= start && hour < end : hour >= start || hour < end;
}

inline bool may_start_local_work( const npc &worker, const time_point &now )
{
    return within_work_shift( work_setting( worker, "imm_camp_shift_mode", 0, 2 ),
                              work_setting( worker, "imm_camp_shift_start", 8, 23 ),
                              work_setting( worker, "imm_camp_shift_end", 17, 23 ),
                              hour_of_day<int>( now ) );
}
} // namespace immersion_camp
#endif

#pragma once
#ifndef CATA_SRC_IMMERSION_CAMP_SCHEDULE_H
#define CATA_SRC_IMMERSION_CAMP_SCHEDULE_H

#include <algorithm>
#include <cmath>

#include "calendar.h"
#include "activity_actor_definitions.h"
#include "item_location.h"
#include "itype.h"
#include "skill.h"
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

// 0 free, 1 work, 2 study. Existing shifts are preserved unless hourly mode is enabled.
inline std::string hourly_key( int hour )
{
    return "imm_camp_hour_" + std::to_string( hour );
}

inline int hourly_slot( const npc &worker, int hour )
{
    return work_setting( worker, hourly_key( hour ).c_str(), 1, 2 );
}

inline bool job_search_due( int id, int minute )
{
    return minute % 10 == ( id % 10 + 10 ) % 10;
}

inline bool may_start_local_work( const npc &worker, const time_point &now )
{
    if( work_setting( worker, "imm_camp_hourly", 0, 1 ) ) {
        return hourly_slot( worker, hour_of_day<int>( now ) ) == 1;
    }
    return within_work_shift( work_setting( worker, "imm_camp_shift_mode", 0, 2 ),
                              work_setting( worker, "imm_camp_shift_start", 8, 23 ),
                              work_setting( worker, "imm_camp_shift_end", 17, 23 ),
                              hour_of_day<int>( now ) );
}
// Shared autonomous study uses real books in the resident's inventory, including pockets.
inline bool can_study_book( npc &worker, const item &book )
{
    return book.is_book() && book.type->book && !book.type->book->skill.is_null() &&
           worker.get_knowledge_level( book.type->book->skill ) < book.type->book->level &&
           worker.get_skill_level_object( book.type->book->skill ).can_train() &&
           worker.check_read_condition( book ) == read_condition_result::SUCCESS;
}

inline bool start_owned_book_study( npc &worker, bool personal = false )
{
    if( worker.activity || worker.has_destination() || worker.has_companion_mission() ||
        worker.get_sleepiness() >= static_cast<int>( sleepiness_levels::TIRED ) ||
        worker.get_thirst() >= 80 || worker.get_hunger() >= 100 ) {
        return false;
    }
    for( item_location book : worker.all_items_loc() ) {
        if( !book || ( personal && !book->is_owned_by( worker, true ) ) ||
            !can_study_book( worker, *book ) ) {
            continue;
        }
        item_location ereader;
        worker.assign_activity( read_activity_actor( worker.time_to_read( *book, worker ),
                                book, ereader, false, worker.getID().get_value() ) );
        return true;
    }
    return false;
}
inline bool start_owned_book_leisure( npc &worker )
{
    for( item_location book : worker.all_items_loc() ) {
        if( !book || !book->is_book() || !book->type->book ||
            !book->type->book->martial_art.is_null() ||
            !book->is_owned_by( worker, true ) || book->get_remaining_chapters( worker ) <= 0 ||
            worker.book_fun_for( *book, worker ) <= 0 ||
            worker.check_read_condition( *book ) != read_condition_result::SUCCESS ) {
            continue;
        }
        item_location ereader;
        worker.assign_activity( read_activity_actor( worker.time_to_read( *book, worker ),
                                book, ereader, false, worker.getID().get_value() ) );
        return true;
    }
    return false;
}
inline bool start_idle_study( npc &worker )
{
    const bool hourly = work_setting( worker, "imm_camp_hourly", 0, 1 ) != 0;
    const int slot = hourly_slot( worker, hour_of_day<int>( calendar::turn ) );
    return ( ( hourly && slot == 2 ) || work_setting( worker, "imm_camp_idle_study", 0, 1 ) ) &&
           start_owned_book_study( worker );
}
} // namespace immersion_camp
#endif

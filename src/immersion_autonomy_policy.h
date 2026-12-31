#pragma once
#ifndef CATA_SRC_IMMERSION_AUTONOMY_POLICY_H
#define CATA_SRC_IMMERSION_AUTONOMY_POLICY_H

#include <algorithm>
#include <array>
#include <cstdint>

namespace immersion_autonomy
{
// Persist only bounded intent, not raw pointers or a new simulation scheduler.
enum class goal : int { none, storage, repair, meal, water, security, study, leisure,
                         music, rest, explore, return_home, social, sleep, care, rebuild };
inline constexpr const char *goal_key = "imm_auto_goal";
inline constexpr const char *deadline_key = "imm_auto_deadline";
inline constexpr const char *next_key = "imm_auto_next";
inline constexpr const char *target_key = "imm_auto_target";
inline constexpr const char *anchor_key = "imm_auto_anchor";
inline constexpr const char *last_visit_key = "imm_auto_last_visit";
inline constexpr const char *activity_key = "imm_auto_activity";
inline constexpr const char *home_key = "imm_auto_home";
inline constexpr const char *music_key = "imm_auto_music";
inline constexpr int retry_seconds = 120;
inline constexpr int successful_pause = 180;
inline constexpr int travel_seconds = 90;

inline int task_cooldown( goal task )
{
    switch( task ) {
        case goal::rest: return 5 * 60;
        case goal::explore: return 8 * 60;
        case goal::study:
        case goal::leisure:
        case goal::music: return 20 * 60;
        default: return 30 * 60;
    }
}
inline bool valid_goal( int value )
{
    return value >= static_cast<int>( goal::none ) && value <= static_cast<int>( goal::rebuild );
}
inline bool due( int now, int next )
{
    return now >= next;
}
inline bool expired( int now, int deadline )
{
    return deadline <= now;
}
// Pure policy shared by native AI and regression tests.
inline bool task_safe( bool enabled, bool safe, bool eligible, bool has_order,
                       bool asleep, int hunger, int thirst, bool tired )
{
    return enabled && safe && eligible && !has_order && !asleep &&
           hunger < 100 && thirst < 80 && !tired;
}
// Residents with unmet needs may still look for supplies or return home.
inline bool resident_travel_safe( bool enabled, bool safe, bool eligible, bool has_order,
                                  bool asleep, bool tired )
{
    return enabled && safe && eligible && !has_order && !asleep && !tired;
}
inline bool travel_goal( goal task )
{
    return task == goal::explore || task == goal::return_home;
}
// Native needs, danger and assigned work always precede discretionary objectives.
inline bool survival_task( goal task )
{
    return task == goal::water || task == goal::meal || task == goal::storage ||
           travel_goal( task );
}
inline bool personal_task_allowed( goal task, bool urgent, bool hostile )
{
    // Safe hostile actors may do immediate inventory storage without changing
    // their combat attitude. Native activity missions remain excluded.
    return ( !urgent || survival_task( task ) ) &&
           ( !hostile || travel_goal( task ) || task == goal::storage ||
             task == goal::meal || task == goal::water || task == goal::repair ||
             task == goal::security || task == goal::study || task == goal::leisure ||
             task == goal::rest );
}
inline bool excursion_allowed( bool in_home, bool anchored, int distance, int hour )
{
    return in_home || ( anchored && distance <= 8 && hour >= 6 && hour < 21 );
}
inline bool social_due( int now, int self_last, int other_last, int period )
{
    return now - self_last >= period && now - other_last >= 30 * 60;
}
inline bool independent_attitude( bool enemy, bool attacking )
{
    return !enemy || attacking; // fleeing is never eligible
}
inline constexpr const char *idle_reason_key = "imm_auto_idle_reason";
enum class idle_reason : int { none, disabled, unsafe, ineligible, order, needs, cooldown, no_task };
inline bool local_eligible( bool eligible_identity, bool known, bool local_opt_in,
                           bool enrolled, bool living_world )
{
    return eligible_identity && ( local_opt_in || ( !known && enrolled && living_world ) );
}

// Order varies by durable personality, not a fresh random roll every turn.
inline std::array<goal, 10> priorities( bool organized, bool reader, bool hardworking,
                                      bool laid_back, bool sociable, bool wanderer )
{
    if( organized || hardworking ) {
        return { goal::storage, goal::repair, goal::water, goal::meal, goal::security,
                 goal::study, goal::leisure, goal::music, goal::explore, goal::rest };
    }
    if( reader ) {
        return { goal::study, goal::leisure, goal::water, goal::meal, goal::repair,
                 goal::security, goal::music, goal::explore, goal::rest, goal::storage };
    }
    if( wanderer ) {
        return { goal::water, goal::meal, goal::explore, goal::repair, goal::security,
                 goal::study, goal::leisure, goal::music, goal::rest, goal::storage };
    }
    if( laid_back || sociable ) {
        return { goal::water, goal::meal, goal::leisure, goal::music, goal::rest,
                 goal::study, goal::repair, goal::security, goal::explore, goal::storage };
    }
    return { goal::water, goal::meal, goal::repair, goal::security, goal::study,
             goal::leisure, goal::music, goal::explore, goal::rest, goal::storage };
}
} // namespace immersion_autonomy
#endif

#pragma once
#ifndef CATA_SRC_IMMERSION_NPC_BRAIN_POLICY_H
#define CATA_SRC_IMMERSION_NPC_BRAIN_POLICY_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <tuple>
#include "immersion_autonomy_policy.h"

namespace immersion_npc_brain
{
using immersion_autonomy::goal;

// Native emergency actions and explicit orders are evaluated before this planner.
// A priority tier cannot be overridden by any amount of personality preference.
enum class tier : int { leisure, personal, community, survival };
enum class outcome : int { none, completed, interrupted, blocked, unconfirmed, arrived };
enum class rejection : int { none, disallowed, cooling_down, unavailable };

inline constexpr const char *last_goal_key = "imm_brain_last_goal";
inline constexpr const char *last_outcome_key = "imm_brain_last_outcome";
inline constexpr const char *last_result_time_key = "imm_brain_last_result_at";
inline constexpr const char *selected_key = "imm_brain_selected";
inline constexpr const char *score_key = "imm_brain_score";
inline constexpr const char *tier_key = "imm_brain_tier";
inline constexpr const char *blocked_key = "imm_brain_blocked";
inline constexpr const char *blocked_count_key = "imm_brain_blocked_count";
inline constexpr const char *started_key = "imm_brain_started";
inline constexpr const char *confirmed_key = "imm_brain_confirmed";
inline constexpr const char *resume_key = "imm_brain_resume";
inline constexpr const char *resume_until_key = "imm_brain_resume_until";
inline constexpr const char *resume_origin_key = "imm_brain_resume_origin";
inline constexpr const char *community_job_key = "imm_brain_community_job";
inline constexpr const char *community_dirty_key = "imm_brain_community_dirty";
inline constexpr int resume_seconds = 15 * 60;

// Local voluntary actions share one arbitration sequence. Native emergencies,
// activities, orders and the regional scheduler own their respective turns.
enum class dispatch_stage : int { none, evacuation, continuation, logistics, social, decision };
inline constexpr const char *dispatch_key = "imm_brain_dispatch";
inline constexpr const char *scavenge_next_key = "imm_brain_scavenge_next";
inline constexpr const char *scavenge_need_key = "imm_brain_scavenge_need";
struct dispatch_context {
    bool enabled = false;
    bool legacy = false;
    bool native_blocked = false;
    bool camp = false;
    bool evacuation = false;
    bool committed = false;
    bool stock_due = false;
    bool urgent = false;
    bool alert = false;
};
inline std::array<dispatch_stage, 5> dispatch_order( const dispatch_context &c )
{
    using stage = dispatch_stage;
    std::array<stage, 5> result{};
    if( c.native_blocked ) { return result; }
    if( !c.enabled ) {
        if( c.legacy && !c.camp ) {
            result[0] = stage::social;
            if( c.stock_due ) { result[1] = stage::logistics; }
        }
        return result;
    }
    if( c.camp ) {
        result[0] = stage::decision;
        return result;
    }
    if( c.evacuation ) {
        result[0] = stage::evacuation;
        return result;
    }
    if( c.committed ) {
        result[0] = stage::continuation;
        return result;
    }
    std::size_t n = 0;
    result[n++] = stage::evacuation; // also evaluates bounded shortage relocation
    if( c.alert && !c.urgent ) {
        result[n++] = stage::decision;
        if( c.stock_due ) { result[n++] = stage::logistics; }
        return result;
    }
    if( c.stock_due ) { result[n++] = stage::logistics; }
    if( !c.urgent ) { result[n++] = stage::social; }
    result[n++] = stage::decision;
    return result;
}
// Both the dispatcher and the ranked storage adapter use the same attempt
// budget. A failed or successful attempt cannot be repeated this dispatch.
inline bool claim_attempt( bool &attempted )
{
    if( attempted ) { return false; }
    attempted = true;
    return true;
}
inline int scavenge_retry_seconds( bool urgent_need )
{
    return urgent_need ? 10 : 30;
}
inline int deadline_after( int now, int seconds )
{
    return std::min( now, std::numeric_limits<int>::max() - seconds ) + seconds;
}
// The physical lease covers a stand and optional adjacent fixture. Only a
// real travel target, arrived intent or marked native activity can own it.
enum class facility_stage : int { none, approach, pending, activity, rest };
struct facility_context {
    facility_stage stage = facility_stage::none;
    int now = 0;
    int expires = 0;
    int intent_until = 0;
    bool eligible = false;
    bool coordinates_valid = false;
    bool at_stand = false;
    bool target_matches = false;
    bool activity_matches = false;
};
inline constexpr int facility_lease_seconds = 600;
inline bool facility_live( const facility_context &c )
{
    if( !c.eligible || !c.coordinates_valid || c.expires <= c.now ||
        static_cast<long long>( c.expires ) - c.now > facility_lease_seconds ||
        c.intent_until <= c.now ) { return false; }
    switch( c.stage ) {
        case facility_stage::approach: case facility_stage::rest: return c.target_matches;
        case facility_stage::pending: return c.at_stand;
        case facility_stage::activity: return c.at_stand && c.activity_matches;
        default: return false;
    }
}
inline int retry_at( int now, goal task, outcome result )
{
    return deadline_after( now, result == outcome::completed ?
                           immersion_autonomy::task_cooldown( task ) :
                           result == outcome::arrived ? 0 : immersion_autonomy::retry_seconds );
}
// A change in the availability of a supply worker merits a new observation,
// but routine recreation and arrival at a facility do not represent work.
inline bool work_outcome_refresh( goal task, outcome result )
{
    return result != outcome::none && result != outcome::arrived &&
           ( task == goal::meal || task == goal::water || task == goal::storage ||
             task == goal::repair || task == goal::explore || task == goal::care ||
             task == goal::rebuild || task == goal::fabricate );
}
inline bool resumable( goal task, outcome result )
{
    return ( result == outcome::interrupted || result == outcome::unconfirmed ) &&
           task != goal::none &&
           task != goal::return_home && task != goal::sleep && task != goal::social &&
           task != goal::music && task != goal::care;
}

// A native activity disappearing is not proof of work. A real adapter's
// confirmation wins even when cancellation and completion occur in one turn.
inline outcome resolve_outcome( outcome reported, bool confirmed )
{
    return confirmed && ( reported == outcome::interrupted || reported == outcome::unconfirmed ) ?
           outcome::completed : reported;
}

inline bool resume_live( int now, int until, bool same_site )
{
    return same_site && now < until &&
           static_cast<long long>( until ) - now <= resume_seconds;
}

constexpr std::array<goal, 12> task_ids = {
    goal::storage, goal::repair, goal::meal, goal::water, goal::security,
    goal::study, goal::leisure, goal::music, goal::explore, goal::rest, goal::rebuild, goal::fabricate
};

struct context {
    int hunger = 0;
    int thirst = 0;
    int now = 0;
    bool independent = false;
    bool rebuild_available = false;
    bool workshop_available = false;
    bool shelter_alert = false;
    bool hostile = false;
    bool organized = false;
    bool reader = false;
    bool hardworking = false;
    bool laid_back = false;
    bool sociable = false;
    bool wanderer = false;
    bool homebody = false;
    int altruism = 0;
    int bravery = 0;
    goal profession = goal::none;
    goal ambition = goal::none;
    goal personal_need = goal::none;
    goal community_need = goal::none;
    // Native task adapters are authoritative for physical feasibility.
    std::array<int, task_ids.size()> next_allowed{};
    std::array<int, task_ids.size()> preference{}; // signed voluntary score adjustment
    goal resume = goal::none;
};
struct candidate {
    goal task = goal::none;
    tier priority = tier::leisure;
    int score = 0;
    rejection reason = rejection::none;
};

// Only a threshold transition wakes a cooled planner. Persistent hunger is
// not a reason to rescan every turn, and ordinary retries remain bounded.
inline int need_mask( int hunger, int thirst )
{
    return ( hunger >= 100 ? 1 : 0 ) | ( thirst >= 80 ? 2 : 0 );
}
inline bool newly_urgent( int previous, int current )
{
    return ( current & ~previous ) != 0;
}
inline bool urgent( const context &ctx )
{
    return ctx.hunger >= 100 || ctx.thirst >= 80;
}

// Deterministic scores: no random reroll each time the NPC checks its options.
inline candidate evaluate( const context &ctx, std::size_t index )
{
    const goal task = task_ids[index];
    candidate result;
    result.task = task;
    if( !immersion_autonomy::personal_task_allowed( task, urgent( ctx ), ctx.hostile ) ||
        ( task == goal::explore && !ctx.independent ) ||
        ( task == goal::storage && !ctx.independent ) ) {
        result.reason = rejection::disallowed;
        return result;
    }
    if( ctx.now < ctx.next_allowed[index] ) {
        result.reason = rejection::cooling_down;
        return result;
    }
    switch( task ) {
        case goal::water:
            result.priority = tier::personal;
            result.score = 32 + std::clamp( ctx.thirst, 0, 160 ) / 3;
            break;
        case goal::meal:
            result.priority = tier::personal;
            result.score = 32 + std::clamp( ctx.hunger, 0, 200 ) / 4;
            break;
        case goal::storage:
            result.priority = tier::personal;
            result.score = 27 + ( ctx.organized ? 30 : 0 ) + ( ctx.hardworking ? 10 : 0 );
            break;
        case goal::repair:
            result.priority = tier::personal;
            result.score = 27 + ( ctx.hardworking ? 30 : 0 ) + ( ctx.organized ? 10 : 0 );
            break;
        case goal::fabricate:
            if( !ctx.independent || !ctx.workshop_available || ctx.community_need != goal::fabricate ) {
                result.reason = rejection::unavailable;
                return result;
            }
            result.priority = tier::community;
            result.score = 32 + ( ctx.hardworking ? 15 : 0 );
            break;
        case goal::rebuild:
            if( !ctx.independent || !ctx.rebuild_available ) {
                result.reason = rejection::unavailable;
                return result;
            }
            result.priority = tier::community;
            result.score = 30 + ( ctx.hardworking ? 20 : 0 );
            break;
        case goal::security:
            result.priority = ctx.shelter_alert ? tier::community : tier::personal;
            result.score = ( ctx.shelter_alert ? 100 : 25 ) + ( ctx.organized ? 15 : 0 );
            break;
        case goal::study:
            result.priority = tier::personal;
            result.score = 23 + ( ctx.reader ? 40 : 0 );
            break;
        case goal::explore:
            result.priority = tier::personal;
            result.score = 32 + ( ctx.wanderer ? 35 : 0 ) - ( ctx.homebody ? 15 : 0 ) + std::clamp( ctx.bravery, -10, 10 );
            break;
        case goal::leisure:
            result.score = 35 + ( ctx.reader ? 20 : 0 ) + ( ctx.laid_back ? 25 : 0 ) +
                           ( ctx.sociable ? 10 : 0 );
            break;
        case goal::music:
            result.score = 28 + ( ctx.laid_back ? 25 : 0 );
            break;
        case goal::rest:
            result.score = 20 + ( ctx.laid_back ? 25 : 0 ) + ( ctx.homebody ? 10 : 0 );
            break;
        default:
            result.reason = rejection::unavailable;
            return result;
    }
    if( task == ctx.profession ) {
        result.score += 20;
    }
    if( task == ctx.ambition ) {
        result.score += 15;
    }
    if( ctx.independent && task == ctx.community_need ) {
        result.priority = tier::community;
        result.score += 30 + std::clamp( ctx.altruism, -10, 10 );
    }
    if( ctx.independent && task == ctx.personal_need ) {
        if( task == goal::meal || task == goal::water ) {
            result.priority = tier::survival;
        }
        result.score += 40;
    }
    if( task == goal::explore && ctx.independent ) {
        // A missing ingredient or unavailable drink must produce a search
        // fallback, not demote the unmet need below recreation.
        if( ctx.personal_need == goal::water || ctx.personal_need == goal::meal ) {
            result.priority = tier::survival;
            result.score += 15;
        } else if( ctx.community_need == goal::water || ctx.community_need == goal::meal ) {
            result.priority = tier::community;
            result.score += 15;
        }
    }
    // When an immediate need is unmet, direct water/food actions come first,
    // then searching. Native safety and feasibility still decide if they can run.
    if( urgent( ctx ) && ctx.independent ) {
        if( task == goal::water && ctx.thirst >= 80 ) {
            result.priority = tier::survival;
            result.score += 120;
        } else if( task == goal::meal && ctx.hunger >= 100 ) {
            result.priority = tier::survival;
            result.score += 80;
        } else if( task == goal::explore ) {
            result.priority = tier::survival;
            result.score += 10;
        }
    }
    // A social/relaxed survivor may pursue leisure before ordinary optional
    // chores, but not before a shortage, obligation or emergency.
    if( result.priority == tier::leisure && ( ctx.laid_back || ctx.reader ) &&
        task == goal::leisure ) {
        result.priority = tier::personal;
    }
    // Preferences and interrupted-task bias never change priority tiers.
    if( result.priority != tier::survival ) {
        result.score += std::clamp( ctx.preference[index], -32, 32 );
        if( task == ctx.resume ) { result.score += 20; }
    }
    return result;
}

inline std::array<candidate, task_ids.size()> rank( const context &ctx )
{
    std::array<candidate, task_ids.size()> ranked{};
    for( std::size_t i = 0; i < task_ids.size(); ++i ) {
        ranked[i] = evaluate( ctx, i );
    }
    std::stable_sort( ranked.begin(), ranked.end(), []( const candidate &a, const candidate &b ) {
        if( ( a.reason == rejection::none ) != ( b.reason == rejection::none ) ) {
            return a.reason == rejection::none;
        }
        return std::tie( a.priority, a.score ) > std::tie( b.priority, b.score );
    } );
    return ranked;
}

// Failed attempts receive a short deadline; successful task cooldowns are
// still defined by the native autonomy policy and never shortened by ranking.
inline int blocked_until( int now )
{
    return std::min( now, std::numeric_limits<int>::max() -
                     immersion_autonomy::retry_seconds ) + immersion_autonomy::retry_seconds;
}

// No score can interrupt native activity ownership or a committed peer-tier task.
// Emergency events are handled by native AI, not by the score planner.
inline bool should_preempt( const candidate &active, const candidate &incoming,
                           bool emergency, bool committed )
{
    if( emergency ) {
        return true;
    }
    if( incoming.reason != rejection::none ) {
        return false;
    }
    if( incoming.priority > active.priority ) {
        return true;
    }
    return !committed && incoming.priority == active.priority &&
           incoming.score >= active.score + 25;
}
} // namespace immersion_npc_brain

#endif

// Standalone policy regression, intentionally not a native world simulation.
// Build: g++ -std=c++17 -O2 -Wall -Wextra -pedantic tools/npc_brain_replay.cpp -o brain_replay
#include "../src/immersion_npc_brain_policy.h"
#include <cassert>
#include <chrono>
#include <iostream>
#include <random>
#include <set>

namespace brain = immersion_npc_brain;
using brain::goal;

static void test_priority()
{
    assert( brain::newly_urgent( brain::need_mask( 0, 0 ), brain::need_mask( 0, 120 ) ) );
    assert( !brain::newly_urgent( brain::need_mask( 0, 120 ), brain::need_mask( 0, 125 ) ) );
    assert( brain::newly_urgent( brain::need_mask( 0, 120 ), brain::need_mask( 110, 125 ) ) );
    brain::context c;
    c.independent = true;
    c.reader = true;
    c.laid_back = true;
    c.profession = goal::repair;
    c.ambition = goal::study;
    c.thirst = 120;
    c.personal_need = goal::water;
    c.community_need = goal::meal;
    assert( brain::rank( c ).front().task == goal::water );
    for( std::size_t i = 0; i < brain::task_ids.size(); ++i ) {
        if( brain::task_ids[i] == goal::water ) {
            c.next_allowed[i] = brain::blocked_until( 0 );
        }
    }
    assert( brain::rank( c ).front().task == goal::explore );
    c.now = 120;
    assert( brain::rank( c ).front().task == goal::water );
    c.thirst = 0;
    c.personal_need = goal::none;
    assert( brain::rank( c ).front().task == goal::meal );
    c.shelter_alert = true;
    assert( brain::rank( c ).front().task == goal::security );
    c.thirst = 120;
    c.personal_need = goal::water;
    assert( brain::rank( c ).front().task == goal::water );
    brain::candidate a{ goal::study, brain::tier::personal, 30 };
    brain::candidate b{ goal::repair, brain::tier::personal, 80 };
    assert( !brain::should_preempt( a, b, false, true ) );
    assert( brain::should_preempt( a, b, false, false ) );
    assert( brain::should_preempt( a, b, true, true ) );
    b.priority = brain::tier::survival;
    assert( brain::should_preempt( a, b, false, true ) );
}

static void test_dispatch()
{
    using stage = brain::dispatch_stage;
    // Every combination of the nine independent scheduling inputs.
    for( unsigned flags = 0; flags < 512; ++flags ) {
        brain::dispatch_context c;
        c.enabled = flags & 1;
        c.legacy = flags & 2;
        c.native_blocked = flags & 4;
        c.camp = flags & 8;
        c.evacuation = flags & 16;
        c.committed = flags & 32;
        c.stock_due = flags & 64;
        c.urgent = flags & 128;
        c.alert = flags & 256;
        const auto order = brain::dispatch_order( c );
        std::set<stage> distinct;
        bool terminated = false;
        bool checked = false;
        for( const auto step : order ) {
            if( step == stage::none ) { terminated = true; continue; }
            assert( !terminated );
            assert( distinct.insert( step ).second );
            if( step == stage::logistics ) {
                assert( brain::claim_attempt( checked ) );
                assert( !brain::claim_attempt( checked ) );
            }
        }
        if( c.native_blocked ) { assert( distinct.empty() ); }
        else if( !c.enabled ) {
            assert( !distinct.count( stage::decision ) && !distinct.count( stage::evacuation ) );
            if( !c.legacy || c.camp ) { assert( distinct.empty() ); }
        } else if( c.camp ) {
            assert( distinct.size() == 1 && order[0] == stage::decision );
        } else if( c.evacuation || c.committed ) {
            assert( distinct.size() == 1 );
            assert( order[0] == ( c.evacuation ? stage::evacuation : stage::continuation ) );
        } else {
            assert( order[0] == stage::evacuation );
            assert( distinct.count( stage::decision ) == 1 );
            if( c.urgent || c.alert ) { assert( !distinct.count( stage::social ) ); }
        }
    }
    bool checked = false;
    assert( brain::claim_attempt( checked ) );
    assert( !brain::claim_attempt( checked ) );
    assert( brain::scavenge_retry_seconds( true ) < brain::scavenge_retry_seconds( false ) );
    std::cout << "Unified dispatch: 512 flag combinations; no duplicate adapters.\n";
}

static void test_lifecycle()
{
    using brain::outcome;
    unsigned checked = 0;
    for( int r = 0; r <= static_cast<int>( outcome::arrived ); ++r ) {
        for( int evidence = 0; evidence < 2; ++evidence ) {
            const auto reported = static_cast<outcome>( r );
            const auto resolved = brain::resolve_outcome( reported, evidence );
            if( reported == outcome::unconfirmed || reported == outcome::interrupted ) {
                assert( resolved == ( evidence ? outcome::completed : reported ) );
            } else {
                assert( resolved == reported );
            }
            for( int g = 0; g <= static_cast<int>( goal::fabricate ); ++g ) {
                const auto task = static_cast<goal>( g );
                if( resolved == outcome::completed ) {
                    assert( !brain::resumable( task, resolved ) );
                }
                ++checked;
            }
        }
    }
    for( int n = -1000; n < 1000; ++n ) {
        for( int dt = -3; dt <= brain::resume_seconds + 3; ++dt ) {
            assert( !brain::resume_live( n, n + dt, false ) );
            assert( brain::resume_live( n, n + dt, true ) ==
                    ( dt > 0 && dt <= brain::resume_seconds ) );
            checked += 2;
        }
    }
    assert( !brain::resume_live( std::numeric_limits<int>::min(),
                                 std::numeric_limits<int>::max(), true ) );
    std::cout << "Lifecycle evidence and bounded same-site resume: " << checked
              << " checks.\n";
}

int main()
{
    test_lifecycle();
    test_priority();
    test_dispatch();
    std::mt19937 rng( 12345 );
    constexpr int residents = 100;
    constexpr int days = 30;
    constexpr int tick = 180;
    std::array<brain::context, residents> actors{};
    for( int i = 0; i < residents; ++i ) {
        auto &c = actors[i];
        c.independent = true;
        c.organized = rng() % 2;
        c.reader = rng() % 2;
        c.hardworking = rng() % 2;
        c.laid_back = rng() % 2;
        c.sociable = rng() % 2;
        c.wanderer = rng() % 2;
        c.hostile = i % 5 == 0;
        c.profession = brain::task_ids[rng() % brain::task_ids.size()];
        c.ambition = brain::task_ids[rng() % brain::task_ids.size()];
    }
    long long evaluations = 0, successes = 0, blocked = 0, exhausted = 0, urgent = 0;
    const auto start = std::chrono::steady_clock::now();
    for( int t = 0; t < 86400 * days; t += tick ) {
        for( auto &c : actors ) {
            c.now = t;
            // Synthetic inputs exercise policy and failure fallback, not physical NPCs.
            c.thirst = std::min( 160, c.thirst + static_cast<int>( rng() % 5 ) );
            c.hunger = std::min( 200, c.hunger + static_cast<int>( rng() % 4 ) );
            // Force a regional shortage once per day to exercise real urgent
            // decision branches even if the ordinary synthetic supply is abundant.
            if( t % 86400 == 0 ) {
                c.thirst = 110;
                c.hunger = 130;
            }
            c.personal_need = c.thirst >= 50 ? goal::water :
                              c.hunger >= 70 ? goal::meal : goal::none;
            c.community_need = t % 3600 < 1800 ? goal::water : goal::meal;
            const auto rank = brain::rank( c );
            const auto repeat = brain::rank( c );
            std::set<goal> distinct;
            bool found = false;
            for( std::size_t j = 0; j < rank.size(); ++j ) {
                assert( rank[j].task == repeat[j].task && rank[j].score == repeat[j].score );
                assert( distinct.insert( rank[j].task ).second );
            }
            if( brain::urgent( c ) ) {
                ++urgent;
            }
            for( const auto &v : rank ) {
                if( v.reason != brain::rejection::none ) {
                    continue;
                }
                assert( immersion_autonomy::personal_task_allowed( v.task, brain::urgent( c ), c.hostile ) );
                auto pos = std::find( brain::task_ids.begin(), brain::task_ids.end(), v.task );
                auto index = static_cast<std::size_t>( pos - brain::task_ids.begin() );
                assert( c.next_allowed[index] <= t );
                if( rng() % 5 == 0 ) {
                    c.next_allowed[index] = brain::blocked_until( t );
                    ++blocked;
                    continue;
                }
                c.next_allowed[index] = t + immersion_autonomy::task_cooldown( v.task );
                if( v.task == goal::water ) {
                    c.thirst = std::max( 0, c.thirst - 65 );
                }
                if( v.task == goal::meal ) {
                    c.hunger = std::max( 0, c.hunger - 80 );
                }
                ++successes;
                found = true;
                break;
            }
            if( !found ) {
                ++exhausted;
            }
            ++evaluations;
        }
    }
    // An interrupted voluntary goal and high work preference cannot outrank
    // emergency physiology or bypass retry cooldown.
    brain::context recovery;
    recovery.independent = true;
    recovery.thirst = 120;
    recovery.resume = goal::repair;
    recovery.preference.fill( 32 );
    assert( brain::rank( recovery ).front().task == goal::water );
    recovery.thirst = 0;
    recovery.now = 100;
    for( std::size_t j = 0; j < brain::task_ids.size(); ++j ) {
        if( brain::task_ids[j] == goal::repair ) { recovery.next_allowed[j] = 200; }
    }
    for( const auto &entry : brain::rank( recovery ) ) {
        if( entry.task == goal::repair ) {
            assert( entry.reason == brain::rejection::cooling_down );
        }
    }
    // A real completed task and a failed approach have different deadlines.
    for( const auto task : brain::task_ids ) {
        assert( brain::retry_at( 1000, task, brain::outcome::completed ) ==
                1000 + immersion_autonomy::task_cooldown( task ) );
        assert( brain::retry_at( 1000, task, brain::outcome::interrupted ) ==
                1000 + immersion_autonomy::retry_seconds );
        assert( brain::retry_at( 1000, task, brain::outcome::arrived ) == 1000 );
    }
    assert( brain::resumable( goal::repair, brain::outcome::interrupted ) );
    assert( !brain::resumable( goal::repair, brain::outcome::completed ) );
    assert( !brain::resumable( goal::return_home, brain::outcome::interrupted ) );
    assert( brain::deadline_after( std::numeric_limits<int>::max() - 1, 120 ) ==
            std::numeric_limits<int>::max() );
    // Exhaustive lease transitions across 30 synthetic days, including clock
    // rollback/oversized expiry, a lost target and a vanished native activity.
    int lease_cases = 0;
    for( int day = 0; day < 30; ++day ) {
        for( int stage = 0; stage <= 4; ++stage ) {
            for( int flags = 0; flags < 32; ++flags ) {
                for( int duration : { 0, 1, 60, 600, 601 } ) {
                    for( int intent : { 0, 1, 60 } ) {
                        brain::facility_context c;
                        c.stage = static_cast<brain::facility_stage>( stage );
                        c.now = day * 86400;
                        c.expires = c.now + duration;
                        c.intent_until = c.now + intent;
                        c.eligible = flags & 1;
                        c.coordinates_valid = flags & 2;
                        c.at_stand = flags & 4;
                        c.target_matches = flags & 8;
                        c.activity_matches = flags & 16;
                        const bool stage_valid = stage == 1 || stage == 4 ? ( flags & 8 ) != 0 :
                                                 stage == 2 ? ( flags & 4 ) != 0 :
                                                 stage == 3 && ( flags & 20 ) == 20;
                        const bool expected = ( flags & 3 ) == 3 && duration >= 1 &&
                                              duration <= 600 && intent > 0 && stage_valid;
                        assert( brain::facility_live( c ) == expected );
                        ++lease_cases;
                    }
                }
            }
        }
    }
    assert( lease_cases == 72000 );
    std::cout << "Facility lease policy: " << lease_cases << " lifecycle cases passed.\n";
    assert( evaluations == 1440000 );
    assert( successes > 0 && blocked > 0 && urgent > 0 );
    const auto elapsed = std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count();
    std::cout << "Synthetic policy replay: " << residents << " residents, " << days
              << " days, " << evaluations << " decisions, " << successes << " selections, "
              << blocked << " blocked attempts, " << exhausted << " no available task, "
              << urgent << " urgent contexts, " << elapsed << " seconds.\n";
}

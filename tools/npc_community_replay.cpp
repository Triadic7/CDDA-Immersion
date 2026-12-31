#include <cassert>
#include <iostream>
#include <random>
#include <set>
#include <chrono>
#include "../src/immersion_population_policy.h"
#include "../src/immersion_community_policy.h"
#include "../src/immersion_npc_brain_policy.h"

int main()
{
    namespace p = immersion_population;
    namespace c = immersion_community;
    using immersion_life::need;
    using immersion_life::profession;
    std::mt19937 rng( 12345 );
    const auto start = std::chrono::steady_clock::now();
    int cities = 0, population = 0, evaluations = 0, assigned = 0;
    assert( p::effective_settings( "barren", {} ).roaming_limit == 0 );
    assert( p::effective_settings( "dense", {} ).shelter_group == 4 );
    assert( p::effective_settings( "custom", { 1, 3, 5 } ).roaming_limit == 5 );
    assert( p::effective_settings( "custom", { -1, 9, 500 } ).city_density == 0 );
    for( int density = 0; density <= 4; ++density ) {
        for( int city = 0; city < 1000; ++city ) {
            const int size = 2 + rng() % 15;
            const int target = p::city_target( size, density );
            const int existing = rng() % 10;
            const int count = p::remaining( target, existing, p::initial_batch );
            assert( count >= 0 && count <= 32 );
            if( density == 0 ) { assert( count == 0 ); }
            assert( p::shelter_count( count, 2 ) * 2 >= count );
            population += count;
            ++cities;
        }
    }
    // Reconcile existing-world migrants with persistent credits across
    // repeated allocation attempts, including departures and deaths.
    for( int trial = 0; trial < 100000; ++trial ) {
        const int target = 1 + rng() % 32;
        int credited = 0;
        for( int step = 0; step < 10; ++step ) {
            const int observed = rng() % 48;
            const int previous = credited;
            credited = p::reconcile_credit( target, credited, observed );
            assert( credited >= previous && credited <= target );
            assert( credited >= std::min( observed, target ) );
            const int allocated = p::remaining( target, credited, 4 );
            assert( allocated >= 0 && credited + allocated <= target );
            credited += allocated;
        }
    }
    std::cout << "Population migration replay: 100000 repeated-allocation cases.\n";
    // Recompute community jobs from changing observed supplies and ensure a
    // deterministic order, finite demand coverage and one job per survivor.
    for( int day = 0; day < 30; ++day ) {
        for( int group = 0; group < 500; ++group ) {
            const int n = 2 + rng() % 30;
            std::vector<c::member> members;
            for( int i = 0; i < n; ++i ) {
                c::member m{ i+1, static_cast<profession>( rng() % 9 ), need::none,
                             rng() % 5 != 0, static_cast<int>( rng() % 3 ), {} };
                for( int &skill : m.skill ) { skill = static_cast<int>( rng() % 11 ); }
                members.push_back( m );
            }
            immersion_life::reserves r;
            r.water = rng() % ( n*3 );
            r.food = rng() % ( n*3 );
            r.medicine = rng() % ( n*2 );
            r.tools = rng() % ( n+1 );
            r.materials = rng() % ( n*2 );
            const auto jobs = c::assign( r, members );
            std::shuffle( members.begin(), members.end(), rng );
            const auto again = c::assign( r, members );
            assert( jobs.size() == static_cast<size_t>( n ) );
            std::set<int> ids;
            for( int i = 0; i < n; ++i ) {
                assert( ids.insert( jobs[i].id ).second );
                assert( jobs[i].id == again[i].id && jobs[i].job == again[i].job );
                assert( jobs[i].available || jobs[i].job == need::none );
                assigned += jobs[i].job != need::none;
                ++evaluations;
            }
            for( const auto &d : c::demands( r, n ) ) {
                const int workers = std::count_if( jobs.begin(), jobs.end(), [&]( const c::member &m ) {
                    return m.job == d.resource;
                } );
                assert( workers <= ( d.deficit() + 3 ) / 4 );
                if( !d.deficit() ) { assert( workers == 0 ); }
            }
        }
    }
    immersion_life::reserves shortage;
    shortage.food = 10;
    shortage.medicine = 1;
    shortage.tools = 3;
    shortage.materials = 5;
    const auto jobs = c::assign( shortage, {
        { 1, profession::cook }, { 2, profession::medic }, { 3, profession::scout },
        { 4, profession::mechanic }, { 5, profession::general }
    } );
    assert( jobs[0].job == need::water && jobs[1].job == need::medicine );
    // Equal severe shortages must distribute workers instead of monopolizing
    // all of them on the first resource.
    std::vector<c::member> competing = {
        { 1, profession::general }, { 2, profession::general },
        { 3, profession::cook }, { 4, profession::medic }
    };
    competing[1].skill[static_cast<std::size_t>( need::water )] = 9;
    const auto joint = c::assign( immersion_life::reserves{}, competing );
    assert( joint[1].job == need::water );
    assert( std::any_of( joint.begin(), joint.end(), []( const c::member &m ) {
        return m.job == need::food;
    } ) );
    // Extreme census workloads: use the maximum supported community count,
    // verify unique assignments, disabled category handling, finite demand
    // and stable replay. Profiling here measures policy only, not game turns.
    const auto dense_start = std::chrono::steady_clock::now();
    int dense_assignments = 0;
    for( int trial = 0; trial < 100; ++trial ) {
        std::vector<c::member> dense;
        for( int i = 1; i <= 512; ++i ) {
            c::member m{ i, static_cast<profession>( rng() % 9 ) };
            m.available = rng() % 4 != 0;
            for( std::size_t k = 1; k < m.priority.size(); ++k ) {
                m.priority[k] = rng() % 4;
                m.skill[k] = rng() % 11;
            }
            dense.push_back( m );
        }
        const immersion_life::reserves low{};
        const auto jobs = c::assign( low, dense );
        std::set<int> unique;
        std::array<int, 6> totals{};
        for( const auto &job : jobs ) {
            assert( unique.insert( job.id ).second );
            if( job.job != need::none ) {
                assert( job.available );
                assert( c::work_priority( job, job.job ) > 0 );
                ++totals[static_cast<std::size_t>( job.job )];
                ++dense_assignments;
            }
        }
        for( const auto &demand : c::demands( low, 512 ) ) {
            assert( totals[static_cast<std::size_t>( demand.resource )] <= demand.slots() );
        }
    }
    const double dense_elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - dense_start ).count();
    std::cout << "Dense census policy stress: 100 groups of 512, "
              << dense_assignments << " assignments, " << dense_elapsed << " seconds.\n";
    // Stress transfer conservation and personal reserves, including failed inserts.
    int transfers = 0;
    for( int trial = 0; trial < 100000; ++trial ) {
        int carried = rng() % 101;
        int shared = rng() % 101;
        const int total = carried + shared;
        const int keep = rng() % 10;
        const int quantity = c::transfer_quantity( carried, carried, keep, 4 );
        assert( quantity >= 0 && quantity <= 4 && quantity <= carried );
        if( rng() % 5 != 0 ) {
            carried -= quantity;
            shared += quantity;
            ++transfers;
        }
        assert( carried + shared == total );
        assert( carried >= keep || quantity == 0 );
    }
    competing[1].priority[static_cast<std::size_t>( need::water )] = 0;
    competing[0].priority[static_cast<std::size_t>( need::water )] = 3;
    const auto priorities = c::assign( {}, competing );
    assert( priorities[0].job == need::water );
    assert( priorities[1].job != need::water );
    std::cout << "Bounded quantity transfer replay: " << transfers << " successful simulated inserts of 100000.\n";
    assert( c::forecast( 16, 20, 60 ).projected_six_hours == 0 );
    assert( c::forecast( 20, 16, 60 ).projected_six_hours == 20 );
    assert( !c::forecast( 16, 20, 0 ).known );
    assert( !c::forecast( 16, 20, 361 ).known );
    assert( c::classify( "f_stove", false, false ) == c::facility::kitchen );
    assert( c::classify( "f_unrelated", true, false ) == c::facility::workshop );
    assert( c::classify( "f_unrelated", false, true ) == c::facility::rest );
    assert( c::classify( "f_unrelated", false, false ) == c::facility::none );
    assert( c::lease_live( 50, 100, true ) );
    assert( !c::lease_live( 100, 100, true ) );
    assert( !c::lease_live( 50, 100, false ) );
    // New shortage-departure event stays compatible with older saved events.
    using immersion_life::event;
    using immersion_life::event_kind;
    std::vector<event> observed = { { event_kind::settlement_water, 100, 1, 2, 0 },
                                    { event_kind::danger, 101, 2, 2, 0 } };
    assert( immersion_life::remember( observed, { event_kind::left_shortage, 102, 1, 2, 0 } ) );
    assert( observed.size() == 2 );
    assert( !immersion_life::remember( observed, { event_kind::left_shortage, 103, 1, 2, 0 } ) );
    const auto restored = immersion_life::decode( immersion_life::encode( observed ) );
    assert( restored.size() == 2 && restored.back().kind == event_kind::left_shortage );
    assert( immersion_life::relocation_allowed( need::water, 12*3600, 24*3600, false, true, true ) );
    assert( !immersion_life::relocation_allowed( need::water, 12*3600-1, 24*3600, false, true, true ) );
    assert( !immersion_life::relocation_allowed( need::water, 12*3600, 24*3600, true, true, true ) );
    assert( !immersion_life::relocation_allowed( need::water, 48*3600, 24*3600, false, true, false ) );
    // Keep a capable worker on their previous resource when scores are otherwise
    // similar; an explicit priority or disabled work still overrides continuity.
    std::vector<c::member> stable = { { 1, profession::general }, { 2, profession::general } };
    stable[1].previous_job = need::water;
    immersion_life::reserves only_water;
    only_water.food = 4;
    only_water.medicine = 2;
    only_water.tools = 1;
    only_water.materials = 2;
    assert( c::assign( only_water, stable )[1].job == need::water );
    stable[1].priority[static_cast<std::size_t>( need::water )] = 0;
    assert( c::assign( only_water, stable )[0].job == need::water );
    // Repeat census while a worker is busy, then interrupt/disable the work.
    stable[1].priority[static_cast<std::size_t>( need::water )] = 1;
    stable[1].available = false;
    stable[1].committed_job = need::water;
    for( int census = 0; census < 10000; ++census ) {
        const auto board = c::assign( only_water, stable );
        assert( board[1].job == need::water && board[0].job == need::none );
        std::reverse( stable.begin(), stable.end() );
    }
    stable[1].committed_job = need::none;
    assert( c::assign( only_water, stable )[0].job == need::water );
    stable[1].committed_job = need::water;
    stable[1].priority[static_cast<std::size_t>( need::water )] = 0;
    assert( c::assign( only_water, stable )[0].job == need::water );
    assert( c::matches_commitment( need::water, immersion_autonomy::goal::water, need::none ) );
    assert( !c::matches_commitment( need::water, immersion_autonomy::goal::explore, need::food ) );
    assert( !c::matches_commitment( need::water, immersion_autonomy::goal::study, need::water ) );
    immersion_life::reserves private_hoard{ 1000, 1000, 1000, 1000, 1000 };
    auto credits = c::private_credit( private_hoard );
    assert( credits.food == 2 && credits.water == 2 && credits.tools == 1 );
    assert( c::demands( credits, 5 )[0].deficit() == 8 );
    c::add_reserves( credits, immersion_life::reserves{ 6, 0, 0, 0, 8 } );
    assert( c::demands( credits, 5 )[0].deficit() == 0 && credits.food == 8 );
    c::add_reserves( credits, private_hoard );
    assert( credits.food == 1008 );
    std::cout << "Work continuity replay: 10000 repeated census cycles; private reserve credits checked.\n";
    // Independently exercise eligibility, home identity and time boundaries
    // for persisted work requests, including a clock rollback and old saves.
    int ticket_checks = 0;
    for( int day = 0; day < 30; ++day ) {
        const int issued = 100 + day * 86400;
        const int until = issued + c::work_ticket_seconds;
        for( int offset = -60; offset <= c::work_ticket_seconds + 60; offset += 60 ) {
            for( int resource = -1; resource <= 6; ++resource ) {
                for( int flags = 0; flags < 8; ++flags ) {
                    const bool same = ( flags & 1 ) != 0;
                    const bool eligible = ( flags & 2 ) != 0;
                    const int priority = ( flags & 4 ) != 0 ? 1 : 0;
                    assert( c::work_ticket_live( resource, issued + offset, until, same, eligible, priority ) ==
                            ( resource >= 1 && resource <= 5 && offset >= 0 &&
                              offset < c::work_ticket_seconds && same && eligible && priority > 0 ) );
                    ++ticket_checks;
                }
            }
        }
    }
    assert( !c::work_ticket_live( 5, 10, 0, true, true, 3 ) );
    using immersion_npc_brain::outcome;
    using immersion_autonomy::goal;
    assert( immersion_npc_brain::work_outcome_refresh( goal::meal, outcome::completed ) );
    assert( immersion_npc_brain::work_outcome_refresh( goal::explore, outcome::interrupted ) );
    assert( !immersion_npc_brain::work_outcome_refresh( goal::explore, outcome::arrived ) );
    assert( !immersion_npc_brain::work_outcome_refresh( goal::study, outcome::completed ) );
    std::cout << "Persistent work ticket replay: " << ticket_checks << " authority and expiration cases.\n";
    // A collection request must not pull stock from its own destination.
    // Exercise separate personal withdrawal and actual delivery quantities.
    int delivery_checks = 0;
    for( int run = 0; run < 100000; ++run ) {
        const immersion_life::reserves r{ 2, 0, 1, 0, 2 };
        const need job = static_cast<need>( 1 + rng() % 5 );
        assert( immersion_life::withdrawal_need( r, profession::general, 0, 0 ) == need::medicine );
        assert( immersion_life::community_objective( need::medicine, job, r, 0, 0 ) == job );
        assert( immersion_life::community_objective( need::food, job, r, 120, 0 ) == need::food );
        const int carried = 2 + rng() % 20;
        const int stack = 1 + rng() % carried;
        const int stored = rng() % 40;
        const int delivery = c::transfer_quantity( stack, carried, 2, 4 );
        assert( delivery <= stack && delivery <= 4 && carried - delivery >= 2 );
        assert( carried + stored == carried - delivery + stored + delivery );
        assert( c::delivery_destination_rank( c::delivery_rank( job, true, false ), 1 ) >
                c::delivery_destination_rank( c::delivery_rank( job, false, false ), 2 ) );
        ++delivery_checks;
    }
    std::cout << "Procurement and delivery replay: " << delivery_checks << " quantity and routing cases.\n";
    assert( !c::assignment_changed( need::water, need::water ) );
    assert( c::assignment_changed( need::water, need::none ) );
    assert( c::valid_storage_kind( static_cast<int>( c::storage_kind::books ) ) );
    assert( !c::valid_storage_kind( -1 ) && !c::valid_storage_kind( 7 ) );
    assert( c::storage_preference( c::storage_kind::food, true ) >
            c::storage_preference( c::storage_kind::general, true ) );
    assert( c::storage_preference( c::storage_kind::food, false ) == 0 );

    assert( c::triage_score( true, false, false, false, false, 90, 4 ) >
            c::triage_score( false, false, false, true, true, 50, 1 ) );
    assert( c::triage_score( false, true, false, false, false, 50, 2 ) >
            c::triage_score( false, true, false, false, false, 75, 2 ) );
    assert( c::rebuildable_furniture( "f_chair" ) );
    assert( !c::rebuildable_furniture( "f_autodoc" ) );
    assert( c::rebuildable_floor( true, true, true, false ) );
    assert( !c::rebuildable_floor( true, true, true, true ) );
    assert( immersion_life::material( "2x4" ) );
    // Two builders can request different amounts; physical transfers never
    // exceed the stock or either builder's exact deficit.
    for( int trial = 0; trial < 100000; ++trial ) {
        int stock = rng() % 40;
        const int original = stock;
        std::array<int, 2> required{ static_cast<int>( rng() % 20 ), static_cast<int>( rng() % 20 ) };
        std::array<int, 2> carried{};
        for( int round = 0; round < 20; ++round ) {
            for( int actor = 0; actor < 2; ++actor ) {
                const int moved = c::project_pickup( required[actor], carried[actor], stock, 4 );
                stock -= moved;
                carried[actor] += moved;
                assert( stock >= 0 && carried[actor] <= required[actor] );
                assert( original == stock + carried[0] + carried[1] );
            }
        }
        assert( stock == 0 || ( carried[0] == required[0] && carried[1] == required[1] ) );
    }
    // Exhaust every lock predicate combination; also probe bounded destination
    // scores against extreme randomized distance and damage observations.
    for( unsigned flags = 0; flags < 64; ++flags ) {
        assert( c::security_lock_allowed( flags & 1, flags & 2, flags & 4,
                    flags & 8, flags & 16, flags & 32 ) == ( flags == 50 ) );
    }
    for( int trial = 0; trial < 100000; ++trial ) {
        const int distance = rng() % 12;
        const int threat = rng() % 20;
        const int initial = rng() % 20;
        const int damage = rng() % 20;
        const bool safe = distance >= 2 && distance <= 6 && threat > initial;
        assert( ( c::evacuation_score( distance, threat, initial, false ) >= 0 ) == safe );
        if( safe ) {
            assert( c::evacuation_score( distance, threat, initial, true ) >
                    c::evacuation_score( distance, threat, initial, false ) );
        }
        assert( c::entrance_defense( false, false, damage ) == 0 );
        assert( c::entrance_defense( true, false, damage ) <=
                c::entrance_defense( true, true, damage ) );
        assert( c::entrance_defense( true, true, damage ) >= 0 );
    }
    std::cout << "Security replay: 64 lock states, 100000 evacuation/defense cases.\n";
    std::cout << "Construction demand replay: 100000 competing-builder cases.\n";
    // Integrated synthetic 30-day ledger replay: actual scheduling policies,
    // simulated finite physical stock, explicit trips, sleep and interruptions.
    // No native map, inventory or body AI is present in this executable.
    for( int n = 0; n <= static_cast<int>( need::water ); ++n ) {
        for( bool repair : { false, true } ) {
            const auto resource = static_cast<need>( n );
            assert( c::prefer_local_production( resource, repair ) ==
                    ( resource == need::food || resource == need::water ||
                      ( resource == need::materials && repair ) ) );
        }
    }
    int authority_cases = 0;
    for( int flags = 0; flags < 32; ++flags ) {
        const bool valid = flags & 1, active = flags & 2, regional = flags & 4;
        const bool board = flags & 8, pending = flags & 16;
        const auto actual = c::authority( valid, active, regional, board, pending );
        assert( ( actual == c::work_authority::local ) == ( valid && active && board && !pending ) );
        assert( ( actual == c::work_authority::regional ) == ( valid && !active && regional ) );
        ++authority_cases;
    }
    for( int flags = 0; flags < 16; ++flags ) {
        const bool recognized = flags & 1, empty = flags & 2, same = flags & 4, known = flags & 8;
        const auto state = c::observe_fixture( recognized, empty, same, known );
        assert( ( state == c::fixture_change::remember ) == recognized );
        assert( ( state == c::fixture_change::missing ) == ( !recognized && empty && same && known ) );
    }
    int cycles = 0, moves = 0, suspended = 0, regional_routes = 0, repaired = 0;
    int shortage_ticks = 0;
    for( int size : { 5, 20, 64 } ) {
        for( int run = 0; run < 20; ++run ) {
            struct worker {
                c::member member;
                int food = 0, water = 0;
                need ticket = need::none;
                int expires = 0;
            };
            std::vector<worker> workers( size );
            int food_world = size * 36, water_world = size * 36;
            int food_stock = size * 2, water_stock = size * 2;
            const int initial_food = food_world + food_stock, initial_water = water_world + water_stock;
            int eaten = 0, drank = 0, materials = 8, repairs_paid = 0;
            bool fixture_missing = false;
            int last_seen = 0;
            for( int n = 0; n < size; ++n ) {
                workers[n].member.id = n + 1;
                workers[n].member.role = n % 3 == 0 ? profession::cook :
                                        n % 3 == 1 ? profession::scout : profession::mechanic;
            }
            for( int tick = 0; tick < 30 * 8; ++tick ) {
                const int now = tick * ( c::work_ticket_seconds / 2 );
                const bool siege = tick >= 64 && tick < 76;
                const bool complete = !siege && tick % 9 != 4;
                if( tick == 64 ) {
                    fixture_missing = c::observe_fixture( false, true, true, true ) == c::fixture_change::missing;
                    last_seen = now;
                }
                if( fixture_missing && complete && materials >= 2 ) {
                    last_seen = now; // direct simulated observation
                    assert( c::memory_state( now, last_seen, true ) == c::facility_state::missing );
                    materials -= 2;
                    repairs_paid += 2;
                    fixture_missing = false;
                    ++repaired;
                }
                c::reserves reserves;
                reserves.food = food_stock;
                reserves.water = water_stock;
                reserves.materials = materials;
                std::vector<c::member> members;
                for( auto &w : workers ) {
                    c::reserves held;
                    held.food = w.food;
                    held.water = w.water;
                    c::add_reserves( reserves, c::private_credit( held ) );
                    w.member.available = ( rng() % 5 != 0 ) && !siege;
                    w.member.previous_job = w.ticket;
                    w.member.committed_job = need::none;
                    members.push_back( w.member );
                }
                if( complete ) {
                    const auto board = c::assign( reserves, members );
                    assert( board.size() == workers.size() );
                    for( const auto &job : board ) {
                        auto &w = workers[job.id - 1];
                        w.ticket = job.job;
                        w.expires = now + c::work_ticket_seconds;
                    }
                }
                for( auto &w : workers ) {
                    const bool active = rng() % 4 != 0;
                    const bool live = !siege && c::work_ticket_live( static_cast<int>( w.ticket ),
                        now, w.expires, true, w.member.available, c::work_priority( w.member, w.ticket ) );
                    const auto authority = c::authority( live, active, !active, complete, !complete );
                    if( authority == c::work_authority::regional ) { ++regional_routes; }
                    if( authority == c::work_authority::awaiting_observation ) { ++suspended; }
                    // A regional route may not remove or add physical goods.
                    if( authority == c::work_authority::local ) {
                        if( w.ticket == need::food ) {
                            const int take = std::min( food_world, 4 );
                            food_world -= take;
                            w.food += take;
                        } else if( w.ticket == need::water ) {
                            const int take = std::min( water_world, 4 );
                            water_world -= take;
                            w.water += take;
                        }
                    }
                    if( active && !siege ) {
                        const int food = c::transfer_quantity( w.food, w.food, 2, 4 );
                        const int water = c::transfer_quantity( w.water, w.water, 2, 4 );
                        w.food -= food;
                        w.water -= water;
                        food_stock += food;
                        water_stock += water;
                        moves += food + water;
                        if( w.food == 0 && food_stock > 0 ) { --food_stock; ++w.food; }
                        if( w.water == 0 && water_stock > 0 ) { --water_stock; ++w.water; }
                    }
                    if( w.food > 0 ) { --w.food; ++eaten; }
                    if( w.water > 0 ) { --w.water; ++drank; }
                }
                int carried_food = 0, carried_water = 0;
                for( const auto &w : workers ) {
                    carried_food += w.food;
                    carried_water += w.water;
                }
                assert( initial_food == food_world + food_stock + carried_food + eaten );
                assert( initial_water == water_world + water_stock + carried_water + drank );
                assert( food_stock >= 0 && water_stock >= 0 && food_world >= 0 && water_world >= 0 );
                assert( materials + repairs_paid == 8 );
                if( food_stock == 0 || water_stock == 0 ) { ++shortage_ticks; }
                ++cycles;
            }
            assert( !fixture_missing && repairs_paid == 2 );
        }
    }
    assert( cycles == 14400 && repaired == 60 && moves > 0 && shortage_ticks > 0 &&
            regional_routes > 0 && suspended > 0 );
    std::cout << "Integrated facility/logistics policy replay: " << authority_cases
              << " authority states, " << cycles << " three-hour community cycles, "
              << moves << " transferred portions, " << regional_routes << " regional route requests, "
              << suspended << " suspended work contexts, " << repaired << " simulated paid repairs, "
              << shortage_ticks << " shortage cycles; conservation passed.\n";
    // Work orders: physical delivery alone credits outstanding quotas;
    // regional observations and personal production cannot create communal stock.
    int order_checks = 0;
    for( int trial = 0; trial < 100000; ++trial ) {
        c::work_progress order;
        order.requested = 1 + rng() % 4;
        const int quota = order.requested;
        int physically_delivered = 0;
        for( int step = 0; step < 12; ++step ) {
            const auto evidence = static_cast<c::work_evidence>( rng() % 3 );
            const bool local = rng() % 2;
            const int amount = 1 + rng() % 12;
            if( local && evidence == c::work_evidence::delivered ) {
                physically_delivered += amount;
            }
            order = c::progress( order, evidence, amount, local );
            assert( order.delivered == std::min( quota, physically_delivered ) );
            assert( order.complete() == ( physically_delivered >= quota ) );
            assert( order.collected <= 100 );
            ++order_checks;
        }
    }
    for( int trial = 0; trial < 10000; ++trial ) {
        immersion_life::reserves reserves{ static_cast<int>( rng() % 25 ),
            static_cast<int>( rng() % 25 ), static_cast<int>( rng() % 25 ),
            static_cast<int>( rng() % 25 ), static_cast<int>( rng() % 25 ) };
        std::vector<c::member> people;
        const int n = 2 + rng() % 30;
        for( int i = 0; i < n; ++i ) { people.push_back( { i + 1 } ); }
        const auto jobs = c::assign( reserves, people );
        for( const auto &d : c::demands( reserves, n ) ) {
            int total = 0;
            for( const auto &m : jobs ) {
                if( m.job == d.resource ) {
                    assert( m.requested > 0 && m.requested <= 4 );
                    total += m.requested;
                }
            }
            assert( total <= d.deficit() );
        }
    }
    assert( !c::community_conflict( false, -15, 10 ) );
    assert( c::community_conflict( false, -15, -15 ) );
    assert( c::community_conflict( true, 100, 100 ) );
    std::cout << "Unified work order: " << order_checks <<
        " evidence transitions and 10000 quota-conservation scenarios passed.\n";
    for( int trial = 0; trial < 100000; ++trial ) {
        const auto resource = static_cast<need>( rng() % 6 );
        const bool known = rng() % 2;
        const bool urgent = rng() % 2;
        const bool available = known && c::workshop_resource( resource );
        immersion_npc_brain::context ctx;
        ctx.independent = true;
        ctx.workshop_available = available;
        ctx.community_need = available ? immersion_autonomy::goal::fabricate : immersion_autonomy::goal::none;
        ctx.hunger = urgent ? 100 : 0;
        const auto ranked = immersion_npc_brain::rank( ctx );
        const auto entry = std::find_if( ranked.begin(), ranked.end(), []( const auto &candidate ) {
            return candidate.task == immersion_autonomy::goal::fabricate;
        } );
        assert( entry != ranked.end() );
        assert( ( entry->reason == immersion_npc_brain::rejection::none ) == ( available && !urgent ) );
        if( available && !urgent ) { assert( entry->priority == immersion_npc_brain::tier::community ); }
        assert( c::completed_facility_use( c::facility_completion_cap ) == c::facility_completion_cap );
        assert( c::completed_facility_use( trial ) == trial + 1 );
    }
    std::cout << "Workshop eligibility and bounded facility statistics: 100000 cases passed.\n";
    const auto rebuilt = immersion_life::decode( immersion_life::encode(
        { { event_kind::rebuilt, 123, 1, 2, 0 } } ) );
    assert( rebuilt.size() == 1 && rebuilt.front().kind == event_kind::rebuilt );
    std::cout << "Policy replay: " << cities << " cities, " << population
              << " initial resident allocations; " << evaluations
              << " resident decisions, " << assigned << " assigned jobs, "
              << std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count()
              << " seconds.\n";
}

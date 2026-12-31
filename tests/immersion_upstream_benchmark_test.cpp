// Common test-only scenario; also copied unchanged into the pinned upstream
// checkout. No fork-only API, mods, or gameplay modifications in baseline.
#include <array>
#include <chrono>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "avatar.h"
#include "calendar.h"
#include "cata_catch.h"
#include "coordinates.h"
#include "faction.h"
#include "game.h"
#include "map.h"
#include "map_helpers.h"
#include "memory_fast.h"
#include "npc.h"
#include "overmapbuffer.h"
#include "player_helpers.h"
#include "rng.h"
#include "type_id.h"

TEST_CASE( "native_npc_dispatch_benchmark", "[.][native_npc_benchmark]" )
{
    const time_point original_time = calendar::turn;
    const auto original_seed = rng_get_first_seed();
    for( const int population : { 1, 5 } ) {
        clear_map();
        clear_avatar();
        set_time_to_day();
        map &here = get_map();
        avatar &u = get_avatar();
        const tripoint_bub_ms original_player = u.pos_bub();
        const tripoint_bub_ms origin{ 60, 60, 0 };
        for( int x = -5; x <= 8; ++x ) {
            for( int y = -5; y <= 8; ++y ) {
                here.ter_set( origin + point( x, y ), ter_str_id( "t_floor" ) );
            }
        }
        here.furn_set( origin + point( 2, 2 ), furn_str_id( "f_chair" ) );
        here.furn_set( origin + point( 4, 2 ), furn_str_id( "f_oven" ) );
        here.build_map_cache( 0, true );
        u.setpos( here, origin + point( 8, 8 ) );
        std::vector<shared_ptr_fast<npc>> actors;
        std::vector<faction_id> factions;
        rng_set_engine_seed( 12345 );
        for( int i = 0; i < population; ++i ) {
            const auto pos = origin + point( i, 0 );
            auto actor = make_shared_fast<npc>();
            actor->normalize();
            actor->randomize( npc_class_id::NULL_ID() );
            actor->spawn_at_precise( here.get_abs( pos ) );
            overmap_buffer.insert_npc( actor );
            g->load_npcs();
            clear_character( *actor );
            actor->setpos( here, pos );
            const faction_id id( "solo_native_benchmark_" + std::to_string( actor->getID().get_value() ) );
            if( g->faction_manager_ptr->add_new_faction( actor->get_name(), id,
                    faction_id( "no_faction" ) ) ) {
                actor->set_fac( id );
                factions.push_back( id );
            }
            actor->mission = NPC_MISSION_SHELTER;
            actor->set_attitude( NPCATT_NULL );
            if( trait_id( "NPC_STARTING_NPC" ).is_valid() ) {
                actor->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
            }
            actor->set_hunger( 0 );
            actor->set_thirst( 0 );
            actor->set_sleepiness( 0 );
            actors.push_back( actor );
        }
        rng_set_engine_seed( 12345 );
        std::vector<std::set<tripoint_abs_ms>> visited( actors.size() );
        int move_calls = 0, live_turns = 0, collisions = 0;
        const int seconds = 6 * 60 * 60;
        const auto start = std::chrono::steady_clock::now();
        for( int second = 0; second < seconds; ++second ) {
            std::set<tripoint_abs_ms> occupied;
            for( std::size_t i = 0; i < actors.size(); ++i ) {
                auto &actor = actors[i];
                if( actor->is_dead_state() || !actor->is_active() ) { continue; }
                ++live_turns;
                actor->npc_update_body();
                actor->process_turn();
                for( int action = 0; action < 10 && actor->get_moves() > 0; ++action ) {
                    const int before = actor->get_moves();
                    actor->move();
                    ++move_calls;
                    if( actor->get_moves() >= before ) { break; }
                }
                if( !actor->is_dead_state() ) {
                    visited[i].insert( actor->pos_abs() );
                    if( !occupied.insert( actor->pos_abs() ).second ) { ++collisions; }
                }
            }
            calendar::turn += 1_seconds;
        }
        const double elapsed = std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count();
        int alive = 0, moved = 0, mission_preserved = 0;
        std::size_t tiles = 0;
        for( std::size_t i = 0; i < actors.size(); ++i ) {
            alive += !actors[i]->is_dead_state();
            moved += visited[i].size() > 1;
            tiles += visited[i].size();
            mission_preserved += actors[i]->mission == NPC_MISSION_SHELTER;
        }
        std::cout << "NPC_BENCHMARK {\"residents\":" << population << ",\"seconds\":" << seconds
                  << ",\"wall_seconds\":" << elapsed << ",\"live_turns\":" << live_turns
                  << ",\"move_calls\":" << move_calls << ",\"tiles\":" << tiles
                  << ",\"movers\":" << moved << ",\"alive\":" << alive
                  << ",\"collisions\":" << collisions << ",\"mission_preserved\":" << mission_preserved << "}\n";
        CHECK( live_turns > 0 );
        clear_npcs();
        for( const faction_id &id : factions ) {
            g->faction_manager_ptr->remove_faction( id );
        }
        u.setpos( here, original_player );
    }
    calendar::turn = original_time;
    rng_set_engine_seed( original_seed );
}

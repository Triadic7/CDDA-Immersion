#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <sstream>
#include <set>
#include <map>
#include <optional>
#include <chrono>

#include "avatar.h"
#include "activity_actor_definitions.h"
#include "calendar.h"
#include "cata_variant.h"
#include "craft_command.h"
#include "recipe.h"
#include "cata_catch.h"
#include "coordinates.h"
#include "map.h"
#include "line.h"
#include "memory_fast.h"
#include "game_inventory.h"
#include "game.h"
#include "faction.h"
#include "immersion_life.h"
#include "immersion_artifact_policy.h"
#include "monster.h"
#include "item.h"
#include "immersion_ui.h"
#include "immersion_controls.h"
#include "immersion_living_world.h"
#include "immersion_humanity_policy.h"
#include "immersion_autonomy.h"
#include "immersion_autonomy_policy.h"
#include "immersion_npc_brain_policy.h"
#include "immersion_population_policy.h"
#include "immersion_community_policy.h"
#include "immersion_life_policy.h"
#include "immersion_survivor_radio.h"
#include "json.h"
#include "json_loader.h"
#include "messages.h"
#include "options_helpers.h"
#include "immersion_door_security.h"
#include "immersion_equipment_compare.h"
#include "immersion_inventory_utils.h"
#include "immersion_inventory_tree.h"
#include "immersion_camp_schedule.h"
#include "immersion_camp_plan.h"
#include "immersion_camp_orders.h"
#include "item_pocket.h"
#include "map_selector.h"
#include "pocket_type.h"
#include "map_helpers.h"
#include "player_helpers.h"
#include "player_activity.h"
#include "rng.h"
#include "mapgen_functions.h"
#include "mapgendata.h"
#include "mongroup.h"
#include "options.h"
#include "overmapbuffer.h"
#include "type_id.h"

TEST_CASE( "immersion_population_seed_and_save", "[immersion][npc][population]" )
{
    using namespace immersion_population;
    CHECK( city_target( 16, 0 ) == 0 );
    CHECK( city_target( 16, 1 ) < city_target( 16, 4 ) );
    CHECK( city_target( 1000, 4 ) == initial_batch );
    CHECK( remaining( 16, 10, 4 ) == 4 );
    CHECK( remaining( 16, 20, 4 ) == 0 );
    CHECK( reconcile_credit( 16, 8, 4 ) == 8 );
    CHECK( reconcile_credit( 16, 8, 12 ) == 12 );
    CHECK( reconcile_credit( 16, 8, 20 ) == 16 );
    CHECK( remaining( 16, reconcile_credit( 16, 8, 20 ), 32 ) == 0 );
    CHECK( shelter_count( 7, 2 ) == 4 );
    CHECK( submap_radius( 90 ) == 180 );
    overmapbuffer state;
    CHECK( state.immersion_initial_population( tripoint_abs_omt( 0, 0, 0 ) ).empty() );
    CHECK( state.immersion_roaming_count( tripoint_abs_omt( 0, 0, 0 ), 90 ) == 0 );
    state.deserialize_immersion_world( json_loader::from_string(
        R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[],"seeded_cities":[{"position":[1,2,0]},{"position":[1,2,0]}]})" ) );
    std::ostringstream out;
    JsonOut json( out );
    state.serialize_immersion_world( json );
    const JsonObject restored = json_loader::from_string( out.str() );
    CHECK( restored.get_array( "seeded_cities" ).size() == 1 );
    restored.allow_omitted_members();
}

TEST_CASE( "immersion_partial_population_save", "[immersion][npc][population]" )
{
    overmapbuffer state;
    state.deserialize_immersion_world( json_loader::from_string(
        R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[],"seeded_cities":[],"city_population_progress":[{"position":[1,2,0],"target":12,"credited":5,"shelters":[[2,2,0],[2,2,0],[99,99,0]]}]})" ) );
    std::ostringstream out;
    JsonOut json( out );
    state.serialize_immersion_world( json );
    const JsonObject restored = json_loader::from_string( out.str() );
    restored.allow_omitted_members();
    const auto rows = restored.get_array( "city_population_progress" );
    REQUIRE( rows.size() == 1 );
    for( JsonObject row : rows ) {
        row.allow_omitted_members();
        CHECK( row.get_int( "target" ) == 12 );
        CHECK( row.get_int( "credited" ) == 5 );
        CHECK( row.get_array( "shelters" ).size() == 1 );
    }
}

TEST_CASE( "immersion_community_jobs_and_reservations", "[immersion][npc][community]" )
{
    namespace c = immersion_community;
    using immersion_life::need;
    using immersion_life::profession;
    immersion_life::reserves r;
    r.food = 10;
    r.water = 0;
    r.medicine = 1;
    r.tools = 3;
    r.materials = 5;
    const std::vector<c::member> members = {
        { 1, profession::cook }, { 2, profession::medic }, { 3, profession::scout },
        { 4, profession::mechanic }, { 5, profession::general }
    };
    const auto jobs = c::assign( r, members );
    REQUIRE( jobs.size() == 5 );
    CHECK( jobs[0].job == need::water );
    CHECK( jobs[1].job == need::medicine );
    CHECK( std::count_if( jobs.begin(), jobs.end(), []( const c::member &m ) {
        return m.job == need::water;
    } ) == 3 );
    CHECK( c::lease_live( 120, 180, true ) );
    CHECK_FALSE( c::lease_live( 180, 180, true ) );
    CHECK_FALSE( c::lease_live( 120, 180, false ) );
    CHECK_FALSE( c::lease_live( 0, 100000, true ) );
    auto unavailable = members;
    unavailable[0].available = false;
    CHECK( c::assign( r, unavailable )[0].job == need::none );
    using namespace immersion_npc_brain;
    CHECK( newly_urgent( need_mask( 0, 0 ), need_mask( 0, 120 ) ) );
    CHECK_FALSE( newly_urgent( need_mask( 0, 120 ), need_mask( 0, 125 ) ) );
}

TEST_CASE( "immersion_competing_shortages_and_forecast", "[immersion][npc][community]" )
{
    namespace c = immersion_community;
    using immersion_life::need;
    using immersion_life::profession;
    immersion_life::reserves empty;
    std::vector<c::member> residents = {
        { 1, profession::general }, { 2, profession::general },
        { 3, profession::cook }, { 4, profession::medic }
    };
    residents[1].skill[static_cast<std::size_t>( need::water )] = 9;
    const auto jobs = c::assign( empty, residents );
    REQUIRE( jobs.size() == 4 );
    CHECK( jobs[1].job == need::water );
    CHECK( std::any_of( jobs.begin(), jobs.end(), []( const c::member &m ) {
        return m.job == need::food;
    } ) );
    const auto forecast = c::forecast( 16, 20, 60 );
    CHECK( forecast.known );
    CHECK( forecast.net_change == -4 );
    CHECK( forecast.projected_six_hours == 0 );
    CHECK( c::forecast( 20, 16, 60 ).projected_six_hours == 20 );
    CHECK_FALSE( c::forecast( 16, 20, 0 ).known );
    CHECK_FALSE( c::forecast( 16, 20, 361 ).known );
}

TEST_CASE( "immersion_community_live_work_and_private_reserves", "[immersion][npc][community]" )
{
    namespace c = immersion_community;
    using immersion_life::need;
    using immersion_life::profession;
    using immersion_autonomy::goal;
    std::vector<c::member> people = {{ 1, profession::general }, { 2, profession::general }};
    immersion_life::reserves shortage{ 4, 2, 1, 2, 0 };
    people[1].available = false;
    people[1].previous_job = need::water;
    people[1].committed_job = need::water;
    auto board = c::assign( shortage, people );
    CHECK( board[0].job == need::none );
    CHECK( board[1].job == need::water );
    people[1].committed_job = need::none;
    CHECK( c::assign( shortage, people )[0].job == need::water );
    people[1].committed_job = need::water;
    people[1].priority[static_cast<std::size_t>( need::water )] = 0;
    CHECK( c::assign( shortage, people )[0].job == need::water );
    shortage.water = 4;
    CHECK( c::assign( shortage, people )[1].job == need::none );
    CHECK( c::matches_commitment( need::water, goal::water, need::none ) );
    CHECK_FALSE( c::matches_commitment( need::water, goal::study, need::water ) );
    CHECK_FALSE( c::matches_commitment( need::water, goal::explore, need::food ) );
    auto credit = c::private_credit( { 100, 100, 100, 100, 100 } );
    CHECK( credit.water == 2 );
    CHECK( credit.food == 2 );
    CHECK( c::demands( credit, 5 )[0].deficit() == 8 );
    c::add_reserves( credit, { 0, 0, 0, 0, 8 } );
    CHECK( c::demands( credit, 5 )[0].deficit() == 0 );
    CHECK( c::demands( credit, 5 )[1].deficit() == 8 );
}

TEST_CASE( "immersion_community_work_ticket_lifecycle", "[immersion][npc][community]" )
{
    namespace life = immersion_life;
    namespace aut = immersion_autonomy;
    namespace brain = immersion_npc_brain;
    npc actor;
    const tripoint_abs_omt home( 2, 3, 0 );
    actor.spawn_at_precise( project_to<coords::ms>( home ) );
    actor.set_value( life::community_key, actor.pos_abs() );
    const int now = aut::now();
    actor.set_value( brain::community_job_key, static_cast<int>( life::need::water ) );
    CHECK( life::work_ticket( actor, now, true ) == life::need::none ); // legacy save
    // A saved local revalidation marker is cleared only by a fresh publish
    // (or full revocation), not by reading the ticket.
    actor.set_value( life::work_local_pending_key, 1 );
    life::publish_work_ticket( actor, life::need::water, home, now );
    CHECK_FALSE( actor.maybe_get_value( life::work_local_pending_key ) );
    CHECK( life::work_ticket( actor, now, true ) == life::need::water );
    CHECK( life::work_ticket( actor, now, false ) == life::need::none );
    CHECK( life::work_ticket( actor, now + immersion_community::work_ticket_seconds, true ) ==
           life::need::none );
    CHECK( life::work_ticket( actor, now - 1, true ) == life::need::none );
    actor.set_value( life::priority_key( life::need::water ), 0 );
    CHECK( life::work_ticket( actor, now, true ) == life::need::none );
    actor.set_value( life::priority_key( life::need::water ), 1 );
    actor.set_value( life::community_key, project_to<coords::ms>( tripoint_abs_omt( 3, 3, 0 ) ) );
    CHECK( life::work_ticket( actor, now, true ) == life::need::none );
    actor.set_value( life::community_key, project_to<coords::ms>( home ) );
    aut::begin( actor, aut::goal::water, 60 );
    aut::finish( actor, brain::outcome::interrupted );
    CHECK( actor.maybe_get_value( brain::community_dirty_key ) );
    actor.remove_value( brain::community_dirty_key );
    aut::begin( actor, aut::goal::study, 60 );
    aut::finish( actor, brain::outcome::completed );
    CHECK_FALSE( actor.maybe_get_value( brain::community_dirty_key ) );
    life::clear_work_ticket( actor );
    CHECK_FALSE( actor.maybe_get_value( life::work_home_key ) );
    CHECK_FALSE( actor.maybe_get_value( life::work_until_key ) );
    CHECK( life::work_ticket( actor, now, true ) == life::need::none );
}

TEST_CASE( "immersion_work_order_evidence_and_renewal", "[immersion][npc][community]" )
{
    namespace life = immersion_life;
    namespace c = immersion_community;
    npc actor;
    const tripoint_abs_omt home( 2, 3, 0 );
    actor.spawn_at_precise( project_to<coords::ms>( home ) );
    actor.set_value( life::community_key, actor.pos_abs() );
    const int now = immersion_autonomy::now();
    life::publish_work_ticket( actor, life::need::water, home, now, 3 );
    auto progress = life::work_progress( actor );
    CHECK( progress.requested == 3 );
    progress = c::progress( progress, c::work_evidence::collected, 8, true );
    CHECK( progress.delivered == 0 );
    progress = c::progress( progress, c::work_evidence::produced, 1, true );
    CHECK( progress.delivered == 0 );
    progress = c::progress( progress, c::work_evidence::delivered, 3, false );
    CHECK( progress.delivered == 0 );
    progress = c::progress( progress, c::work_evidence::delivered, 1, true );
    life::save_work_progress( actor, progress );
    life::publish_work_ticket( actor, life::need::water, home, now + 1, 2 );
    CHECK( life::work_progress( actor ).delivered == 1 );
    CHECK( life::work_progress( actor ).collected == 8 );
    progress = c::progress( life::work_progress( actor ), c::work_evidence::delivered, 20, true );
    life::save_work_progress( actor, progress );
    CHECK( life::work_ticket( actor, now + 1, true ) == life::need::none );
    CHECK( progress.delivered == progress.requested );
    life::publish_work_ticket( actor, life::need::food, home, now + 2, 1 );
    CHECK( life::work_progress( actor ).delivered == 0 );
    CHECK( life::work_progress( actor ).requested == 1 );
    CHECK( c::community_conflict( true, 100, 100 ) );
    CHECK_FALSE( c::community_conflict( false, -15, 10 ) );
    CHECK( c::community_conflict( false, -15, -15 ) );
    CHECK( c::community_conflict( false, -35, 10 ) );
    const auto events = life::decode( life::encode( {
        { life::event_kind::expedition_departed, 123, 1, 2, 0 },
        { life::event_kind::expedition_surveyed, 124, 2, 2, 0 },
        { life::event_kind::community_delivery, 125, 1, 2, 0 } } ) );
    REQUIRE( events.size() == 3 );
    CHECK( events.back().kind == life::event_kind::community_delivery );
    immersion_humanity::ledger contacts;
    CHECK( immersion_humanity::remember( contacts, 2, 123,
            immersion_humanity::event_kind::shared_supplies, 4, 0 ) );
    const auto restored = immersion_humanity::decode( immersion_humanity::encode( contacts ) );
    REQUIRE( restored.size() == 1 );
    REQUIRE( restored.front().memories.size() == 1 );
    CHECK( restored.front().memories.front().event == immersion_humanity::event_kind::shared_supplies );
}

TEST_CASE( "immersion_community_procurement_and_delivery_policy", "[immersion][npc][community]" )
{
    namespace life = immersion_life;
    namespace c = immersion_community;
    using life::need;
    using life::profession;
    const life::reserves r{ 2, 0, 1, 0, 2 };
    CHECK( life::withdrawal_need( r, profession::general, 0, 0 ) == need::medicine );
    CHECK( life::community_objective( need::medicine, need::water, r, 0, 0 ) == need::water );
    CHECK( life::community_objective( need::medicine, need::materials, r, 0, 0 ) == need::materials );
    CHECK( life::community_objective( need::food, need::materials, r, 120, 0 ) == need::food );
    CHECK( c::delivery_rank( need::materials, true, false ) >
           c::delivery_rank( need::materials, false, false ) );
    CHECK( c::delivery_rank( need::materials, false, true ) >
           c::delivery_rank( need::materials, true, false ) );
    CHECK( c::delivery_destination_rank( 2, 1 ) > c::delivery_destination_rank( 1, 2 ) );
    CHECK( c::delivery_destination_rank( 2, 2 ) > c::delivery_destination_rank( 2, 1 ) );
    CHECK( c::delivery_destination_rank( 3, 0 ) == 0 );
}

TEST_CASE( "immersion_shared_storage_save_and_priority", "[immersion][npc][community]" )
{
    namespace c = immersion_community;
    using immersion_life::need;
    using immersion_life::profession;
    std::vector<c::member> people = {{ 1, profession::cook }, { 2, profession::general }};
    people[0].priority[static_cast<std::size_t>( need::water )] = 0;
    people[1].priority[static_cast<std::size_t>( need::water )] = 3;
    const auto assigned = c::assign( {}, people );
    CHECK( assigned[0].job == need::food );
    CHECK( assigned[1].job == need::water );
    CHECK( c::transfer_quantity( 20, 20, 2, 4 ) == 4 );
    CHECK( c::transfer_quantity( 20, 3, 2, 4 ) == 1 );
    CHECK( c::transfer_quantity( 1, 2, 2, 4 ) == 0 );
    const item ration( itype_id( "crackers" ) );
    CHECK( immersion_life::storage_accepts( c::storage_kind::food, ration ) );
    CHECK_FALSE( immersion_life::storage_accepts( c::storage_kind::books, ration ) );
    CHECK( immersion_life::storage_accepts( c::storage_kind::general, ration ) );
    CHECK( c::storage_preference( c::storage_kind::food, true ) >
           c::storage_preference( c::storage_kind::general, true ) );

    overmapbuffer state;
    const tripoint_abs_omt home( 1, 2, 0 );
    const tripoint_abs_ms zone = project_to<coords::ms>( home );
    std::ostringstream fixture;
    JsonOut input( fixture );
    input.start_object();
    input.member( "version", 2 );
    for( const char *key : { "actors", "sites", "regions" } ) {
        input.member( key );
        input.start_array();
        input.end_array();
    }
    input.member( "settlements" );
    input.start_array();
    input.start_object();
    input.member( "position", home );
    input.member( "kind", 1 );
    input.member( "evacuate_until", calendar::turn + 1_hours );
    input.member( "evacuation_target", home + point_rel_omt( 4, 0 ) );
    input.member( "storage_sites", std::vector<tripoint_abs_ms>{ zone, zone,
                 project_to<coords::ms>( tripoint_abs_omt( 5, 6, 0 ) ) } );
    const auto removed = zone + point_rel_ms( 1, 0 );
    input.member( "storage_avoid", std::vector<tripoint_abs_ms>{ removed, removed,
                 project_to<coords::ms>( tripoint_abs_omt( 5, 6, 0 ) ) } );
    input.member( "fixtures" );
    input.start_array();
    for( const auto &tile : { zone, project_to<coords::ms>( tripoint_abs_omt( 5, 6, 0 ) ) } ) {
        input.start_object();
        input.member( "tile", tile );
        input.member( "furniture", "f_chair" );
        input.member( "floor", "t_floor" );
        input.member( "missing", true );
        input.member( "project", "" );
        input.end_object();
    }
    input.end_array();
    input.member( "storage_kinds" );
    input.start_array();
    for( const auto &tile : { zone, removed } ) {
        input.start_object();
        input.member( "tile", tile );
        input.member( "kind", static_cast<int>( c::storage_kind::books ) );
        input.end_object();
    }
    input.end_array();
    input.end_object();
    input.end_array();
    input.end_object();
    state.deserialize_immersion_world( json_loader::from_string( fixture.str() ) );
    {
        override_option evacuations( "IMM_DYNAMIC_SETTLEMENTS", "true" );
        npc resident;
        resident.set_value( immersion_autonomy::home_key, zone );
        CHECK( state.immersion_evacuation_pending( resident ) );
        resident.set_value( immersion_autonomy::home_key, zone + point_rel_ms( 240, 0 ) );
        CHECK_FALSE( state.immersion_evacuation_pending( resident ) );
        resident.set_value( "imm_evac_destination", zone );
        CHECK( state.immersion_evacuation_pending( resident ) );
    }
    std::ostringstream output;
    JsonOut json( output );
    state.serialize_immersion_world( json );
    const JsonObject restored = json_loader::from_string( output.str() );
    restored.allow_omitted_members();
    const auto settlements = restored.get_array( "settlements" );
    REQUIRE( settlements.size() == 1 );
    for( JsonObject row : settlements ) {
        row.allow_omitted_members();
        CHECK( row.get_array( "storage_sites" ).size() == 1 );
        CHECK( row.get_array( "storage_avoid" ).size() == 1 );
        CHECK( row.get_array( "fixtures" ).size() == 1 );
        CHECK( c::triage_score( true, false, false, false, false, 90, 4 ) >
               c::triage_score( false, false, false, true, true, 50, 1 ) );
        CHECK_FALSE( c::rebuildable_floor( true, true, true, true ) );
        CHECK( c::project_shortfall( 5, 3 ) == 2 );
        CHECK( c::project_pickup( 5, 3, 10, 4 ) == 2 );
        CHECK( c::project_pickup( 5, 5, 10, 4 ) == 0 );
        const JsonArray kinds = row.get_array( "storage_kinds" );
        REQUIRE( kinds.size() == 1 );
        for( JsonObject entry : kinds ) {
            entry.allow_omitted_members();
            CHECK( entry.get_int( "kind" ) == static_cast<int>( c::storage_kind::books ) );
        }
    }
}

TEST_CASE( "immersion_persistent_facility_authority", "[immersion][npc][community]" )
{
    namespace c = immersion_community;
    override_option settlements( "IMM_DYNAMIC_SETTLEMENTS", "true" );
    CHECK( c::authority( true, true, false, true, false ) == c::work_authority::local );
    CHECK( c::authority( true, true, true, true, true ) == c::work_authority::awaiting_observation );
    CHECK( c::authority( true, false, true, false, true ) == c::work_authority::regional );
    CHECK( c::authority( false, false, true, true, false ) == c::work_authority::none );
    CHECK( c::prefer_local_production( immersion_life::need::food, false ) );
    CHECK( c::prefer_local_production( immersion_life::need::materials, true ) );
    CHECK_FALSE( c::prefer_local_production( immersion_life::need::materials, false ) );
    CHECK_FALSE( c::prefer_local_production( immersion_life::need::medicine, true ) );
    CHECK( c::prefer_local_production( immersion_life::need::medicine, false, true ) );
    CHECK( c::prefer_local_production( immersion_life::need::tools, false, true ) );
    CHECK( c::completed_facility_use( -1 ) == 1 );
    CHECK( c::completed_facility_use( c::facility_completion_cap ) == c::facility_completion_cap );
    CHECK( c::matches_commitment( immersion_life::need::medicine,
        immersion_autonomy::goal::fabricate, immersion_life::need::medicine ) );
    CHECK_FALSE( c::matches_commitment( immersion_life::need::medicine,
        immersion_autonomy::goal::fabricate, immersion_life::need::tools ) );
    CHECK( c::fixture_storage( c::facility::library, true ) == c::storage_kind::books );
    CHECK( c::fixture_storage( c::facility::medical, false ) == c::storage_kind::general );
    CHECK( c::observe_fixture( false, true, true, true ) == c::fixture_change::missing );
    CHECK( c::observe_fixture( false, true, false, true ) == c::fixture_change::forget );
    CHECK( c::memory_state( 100, 101, false ) == c::facility_state::unknown );
    CHECK( c::memory_state( 100, 100, true ) == c::facility_state::missing );
    CHECK( c::memory_state( 100 + c::facility_memory_seconds + 1, 100, true ) ==
           c::facility_state::stale );

    overmapbuffer state;
    const tripoint_abs_omt home( 1, 2, 0 );
    const auto tile = project_to<coords::ms>( home );
    const auto second = tile + point_rel_ms( 1, 0 );
    std::ostringstream fixture;
    JsonOut out( fixture );
    out.start_object();
    out.member( "version", 2 );
    for( const char *key : { "actors", "sites", "regions" } ) {
        out.member( key );
        out.start_array();
        out.end_array();
    }
    out.member( "settlements" );
    out.start_array();
    out.start_object();
    out.member( "position", home );
    out.member( "kind", 1 );
    out.member( "fixtures" );
    out.start_array();
    out.start_object();
    out.member( "tile", tile );
    out.member( "furniture", "f_oven" );
    out.member( "floor", "t_floor" );
    out.member( "kind", static_cast<int>( c::facility::kitchen ) );
    out.member( "observed", calendar::turn );
    out.member( "completed_uses", 17 );
    out.member( "last_used", calendar::turn );
    out.end_object();
    out.start_object();
    out.member( "tile", second );
    out.member( "furniture", "f_chair" );
    out.member( "floor", "t_floor" );
    out.member( "missing", true ); // legacy record: no category or observation
    out.end_object();
    out.end_array();
    out.end_object();
    out.end_array();
    out.end_object();
    state.deserialize_immersion_world( json_loader::from_string( fixture.str() ) );
    npc resident;
    resident.set_value( immersion_life::community_key, tile );
    const auto memory = state.immersion_facility_memory( resident );
    REQUIRE( memory.size() == 2 );
    CHECK( memory.front().first == tile );
    CHECK( memory.front().second.kind == c::facility::kitchen );
    CHECK( memory.front().second.observed == calendar::turn );
    CHECK( memory.back().second.missing );
    CHECK( memory.back().second.kind == c::facility::none );
    std::ostringstream saved;
    JsonOut saved_out( saved );
    state.serialize_immersion_world( saved_out );
    state.deserialize_immersion_world( json_loader::from_string( saved.str() ) );
    const auto restored = state.immersion_facility_memory( resident );
    REQUIRE( restored.size() == memory.size() );
    CHECK( restored.front().second.kind == c::facility::kitchen );
    CHECK( restored.front().second.observed == calendar::turn );
    CHECK( restored.front().second.completed_uses == 17 );
    CHECK( restored.front().second.last_used == calendar::turn );
    CHECK( restored.back().second.completed_uses == 0 );
    resident.set_value( immersion_life::community_key,
                        project_to<coords::ms>( tripoint_abs_omt( 9, 9, 0 ) ) );
    CHECK( state.immersion_facility_memory( resident ).empty() );
}

TEST_CASE( "immersion_expedition_save_exclusive_claims", "[immersion][npc][community]" )
{
    overmapbuffer state;
    std::ostringstream fixture;
    JsonOut input( fixture );
    input.start_object();
    input.member( "version", 2 );
    input.member( "actors" );
    input.start_array();
    for( const int id : { 101, 102 } ) {
        input.start_object();
        input.member( "id", id );
        input.member( "position", tripoint_abs_omt( 1, 2, 0 ) );
        input.member( "home", tripoint_abs_omt( 1, 2, 0 ) );
        input.member( "route", std::vector<tripoint_abs_omt>() );
        input.member( "due", calendar::turn + 30_minutes );
        input.member( "phase", 1 );
        input.end_object();
    }
    input.end_array();
    for( const char *key : { "sites", "regions", "settlements" } ) {
        input.member( key );
        input.start_array();
        input.end_array();
    }
    input.member( "expedition_claims" );
    input.start_array();
    const std::pair<int, int> claims[] = {
        { 4, 101 }, { 5, 101 }, { 4, 102 }, { 6, 999 }, { 7, 102 }
    };
    for( const auto &claim : claims ) {
        input.start_object();
        input.member( "position", tripoint_abs_omt( 3, claim.first, 0 ) );
        input.member( "id", claim.second );
        input.member( "until", calendar::turn + 1_hours );
        input.end_object();
    }
    input.end_array();
    input.end_object();
    state.deserialize_immersion_world( json_loader::from_string( fixture.str() ) );
    std::ostringstream out;
    JsonOut json( out );
    state.serialize_immersion_world( json );
    const JsonObject restored = json_loader::from_string( out.str() );
    CHECK( restored.get_array( "expedition_claims" ).size() == 2 );
    restored.allow_omitted_members();
    npc actor;
    actor.setID( character_id( 101 ), true );
    actor.spawn_at_precise( project_to<coords::ms>( tripoint_abs_omt( 1, 2, 0 ) ) );
    state.immersion_npc_handoff( actor, true );
    std::ostringstream after;
    JsonOut after_json( after );
    state.serialize_immersion_world( after_json );
    const JsonObject handed = json_loader::from_string( after.str() );
    handed.allow_omitted_members();
    CHECK( handed.get_array( "expedition_claims" ).size() == 1 );
    for( JsonObject row : handed.get_array( "actors" ) ) {
        row.allow_omitted_members();
        if( row.get_int( "id" ) == 101 ) {
            CHECK( row.get_int( "phase" ) == 0 );
            CHECK( row.get_array( "route" ).size() == 0 );
        }
    }
}

TEST_CASE( "immersion_feature_gates_and_empty_scheduler", "[immersion][smoke]" )
{
    const bool living = get_option<bool>( "IMM_LIVING_WORLD" );
    const bool migration = living && get_option<bool>( "IMM_HORDE_MIGRATION" ) &&
                           get_option<bool>( "WANDER_SPAWNS" );
    mongroup group( mongroup_id( "GROUP_ZOMBIE" ), tripoint_abs_sm( 12, 15, 0 ), 12 );
    group.horde = true;
    CHECK( group.immersion_migrates() == migration );
    CHECK( group.immersion_member_count() == 12 );
    group.behaviour = mongroup::horde_behaviour::nemesis;
    CHECK_FALSE( group.immersion_migrates() );
    group.behaviour = mongroup::horde_behaviour::none;
    overmapbuffer empty;
    CHECK( empty.immersion_siege_enabled() ==
           ( migration && get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) &&
             get_option<bool>( "IMM_LONG_SIEGE" ) ) );
    CHECK_NOTHROW( empty.advance_immersion_world( calendar::turn, get_avatar().pos_abs_omt() ) );
}

TEST_CASE( "immersion_enabled_world_boot_and_scheduler", "[.][immersion_enabled]" )
{
    // Only selected by the enabled-world CI run, never required by vanilla tests.
    REQUIRE( get_option<bool>( "IMM_LIVING_WORLD" ) );
    REQUIRE( get_option<bool>( "WANDER_SPAWNS" ) );
    REQUIRE( get_option<bool>( "IMM_HORDE_MIGRATION" ) );
    REQUIRE( get_option<bool>( "IMM_DYNAMIC_SETTLEMENTS" ) );
    REQUIRE( get_option<bool>( "IMM_LONG_SIEGE" ) );
    REQUIRE( overmap_buffer.immersion_siege_enabled() );
    mongroup group( mongroup_id( "GROUP_ZOMBIE" ), tripoint_abs_sm( 12, 15, 0 ), 12 );
    group.horde = true;
    group.immersion_siege_until = to_turn<int>( calendar::turn + 1_hours );
    CHECK( group.immersion_migrates() );
    CHECK( group.immersion_siege_active( calendar::turn ) );
    CHECK_FALSE( group.immersion_siege_active( calendar::turn + 2_hours ) );
    CHECK_NOTHROW( overmap_buffer.advance_immersion_world( calendar::turn,
                   get_avatar().pos_abs_omt() ) );
}

// This exercises generated native overmap cities, not the synthetic quota policy.
// Preserve the scheduler state so the scenario cannot seed the playtest world.
TEST_CASE( "immersion_generated_city_population_candidates", "[.][immersion_enabled][population]" )
{
    override_option density( "IMM_POPULATION_PRESET", "dense" );
    const auto player = get_avatar().pos_abs_omt();
    overmap_buffer.get( project_to<coords::om>( player.xy() ) );
    const auto cities = overmap_buffer.get_cities_near(
        project_to<coords::sm>( player ), 2 * OMAPX );
    std::ostringstream old;
    JsonOut previous( old );
    overmap_buffer.serialize_immersion_world( previous );
    overmap_buffer.deserialize_immersion_world( json_loader::from_string(
        R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[]})" ) );
    int generated = 0;
    std::set<tripoint_abs_omt> used;
    const auto start = std::chrono::steady_clock::now();
    const std::size_t limit = std::min<std::size_t>( cities.size(), 8 );
    for( std::size_t i = 0; i < limit; ++i ) {
        const auto center = project_to<coords::omt>( cities[i].abs_sm_pos );
        const auto allocation = overmap_buffer.immersion_initial_population( center );
        CHECK( allocation.size() <= static_cast<std::size_t>( immersion_population::initial_batch ) );
        std::map<tripoint_abs_omt, int> households;
        for( const auto &home : allocation ) {
            CHECK( overmap_buffer.immersion_loaded_terrain( home ) );
            CHECK( square_dist( center.xy(), home.xy() ) >= immersion_population::safe_distance );
            ++households[home];
        }
        for( const auto &entry : households ) {
            CHECK( used.insert( entry.first ).second );
            CHECK( entry.second <= 4 );
        }
        generated += static_cast<int>( allocation.size() );
    }
    std::ostringstream newer;
    JsonOut saved( newer );
    overmap_buffer.serialize_immersion_world( saved );
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( newer.str() ) );
    if( !cities.empty() ) {
        const auto center = project_to<coords::omt>( cities.front().abs_sm_pos );
        for( const auto &home : overmap_buffer.immersion_initial_population( center ) ) {
            CHECK( used.count( home ) == 0 );
        }
    }
    // Repeat with a separate scheduler snapshot to exercise the crowded
    // preset without borrowing the dense preset's seed credits or households.
    overmap_buffer.deserialize_immersion_world( json_loader::from_string(
        R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[]})" ) );
    int crowded_total = 0;
    {
        override_option crowded( "IMM_POPULATION_PRESET", "crowded" );
        for( std::size_t i = 0; i < limit; ++i ) {
            const auto center = project_to<coords::omt>( cities[i].abs_sm_pos );
            const auto allocation = overmap_buffer.immersion_initial_population( center );
            std::map<tripoint_abs_omt, int> households;
            for( const auto &home : allocation ) {
                CHECK( overmap_buffer.immersion_loaded_terrain( home ) );
                ++households[home];
            }
            for( const auto &entry : households ) { CHECK( entry.second <= 3 ); }
            CHECK( allocation.size() <= static_cast<std::size_t>( immersion_population::initial_batch ) );
            crowded_total += static_cast<int>( allocation.size() );
        }
    }
    INFO( "Generated-city candidate benchmark (seconds): " <<
        std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count() );
    INFO( "Dense allocation: " << generated << ", crowded allocation: " << crowded_total );
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( old.str() ) );
    CHECK( generated > 0 );
    CHECK( crowded_total <= static_cast<int>( limit ) * immersion_population::initial_batch );
}

// Generate two adjacent slices with the exact same special-scoped argument.
// Includes a retired variant and a missing argument, both of which must
// resolve to the complete default layout without mixing chunks.
TEST_CASE( "immersion_blacksite_architecture_switch", "[.][immersion_enabled][architecture]" )
{
    struct expected_slice {
        const char *variant;
        int up_x;
        int down_x;
    };
    const std::array<expected_slice, 6> choices = {{
            { "annex", 19, 29 },
            { "offset", 22, 32 },
            { "containment", 17, 27 },
            { "service", 23, 33 },
            { "retired_variant", 19, 29 },
            { "", 19, 29 }
        }};
    int serial = 0;
    for( const expected_slice &choice : choices ) {
        CAPTURE( choice.variant );
        mapgen_arguments params;
        if( choice.variant[0] != '\0' ) {
            params.add( "imm_blacksite_architecture",
                        cata_variant::make<cata_variant_type::string>( std::string( choice.variant ) ) );
        }
        for( int x = 0; x < 2; ++x ) {
            const std::string id = "ec_lp_blacksite_" + std::to_string( x ) + "_0_g";
            const oter_id terrain( id );
            REQUIRE( terrain.is_valid() );
            const tripoint_abs_omt pos( 90 + serial++, 90, 0 );
            overmap_buffer.ter_set( pos, oter_id( "field" ) );
            tinymap tm;
            tm.load( pos, true );
            mapgendata base( pos, *tm.cast_to_map(), 0.0f, calendar::turn, nullptr );
            mapgendata typed( base, terrain );
            mapgendata selected( typed, params );
            REQUIRE( run_mapgen_func( id, selected ) );
            const int stair_x = ( x == 0 ? choice.up_x : choice.down_x ) - x * 24;
            CHECK( tm.ter( tripoint_omt_ms( stair_x, 10, 0 ) ) ==
                   ter_str_id( x == 0 ? "t_stairs_up" : "t_stairs_down" ).id() );
        }
    }
}


// Planning recursive looting must not modify source contents or target a sealed pocket.
TEST_CASE( "immersion_recursive_loot_preserves_source_and_pocket_restrictions",
           "[immersion][inventory]" )
{
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    map &here = get_map();
    const tripoint_bub_ms pos = u.pos_bub();
    item bag( itype_id( "test_backpack" ) );
    item inner( itype_id( "test_jug_large_open" ) );
    item sealed( itype_id( "test_watertight_open_sealed_container_1L" ) );
    const item rock( itype_id( "test_rock" ) );
    const item rag( itype_id( "test_rag" ) );
    REQUIRE( inner.put_in( rock, pocket_type::CONTAINER ).success() );
    REQUIRE( sealed.put_in( rag, pocket_type::CONTAINER ).success() );
    REQUIRE( sealed.seal() );
    REQUIRE( bag.put_in( inner, pocket_type::CONTAINER ).success() );
    REQUIRE( bag.put_in( sealed, pocket_type::CONTAINER ).success() );
    item_location root( map_cursor( pos ), &here.add_item( pos, bag ) );
    const units::mass before = root->weight();
    const drop_locations planned = game_menus::inv::immersion_loot_contents( root, false );
    REQUIRE( planned.size() == 1 );
    CHECK( planned.front().first->typeId() == rock.typeId() );
    CHECK( planned.front().first.has_parent() );
    CHECK( planned.front().second == 0 );
    CHECK( root->weight() == before );
    CHECK( game_menus::inv::immersion_loot_contents( root, true ).empty() );
    CHECK( root->weight() == before );
    // Native pickup activity must actually transfer the selected leaf, not duplicate it.
    REQUIRE( u.wear_item( item( itype_id( "test_backpack" ) ), false ) );
    u.pick_up( planned );
    for( int turns = 0; turns < 100 && !u.activity.is_null(); ++turns ) {
        u.set_moves( 100 );
        u.activity.do_turn( u );
    }
    REQUIRE( u.activity.is_null() );
    REQUIRE( root );
    CHECK( root->weight() == before - rock.weight() );
    REQUIRE( u.top_items_loc().size() == 1 );
    const auto carried = u.top_items_loc().front()->all_items_top();
    REQUIRE( carried.size() == 1 );
    CHECK( carried.front()->typeId() == rock.typeId() );
    // The sealed rag remains in the original container after the activity.
    CHECK( game_menus::inv::immersion_loot_contents( root, false ).empty() );
    clear_character( u, true );
}

namespace
{
void finish_immersion_activity( avatar &u )
{
    for( int turns = 0; turns < 1000 && !u.activity.is_null(); ++turns ) {
        u.set_moves( 100 );
        u.activity.do_turn( u );
    }
    REQUIRE( u.activity.is_null() );
}
} // namespace

// Both presentation modes use the same corpse locations. Normal death drops in a
// forbidden container pocket are lootable, but that pocket must stay forbidden for insertion.
TEST_CASE( "immersion_loots_real_corpse_storage_without_exposing_dissectables",
           "[immersion][inventory]" )
{
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    map &here = get_map();
    const tripoint_bub_ms pos = u.pos_bub();
    item corpse = item::make_corpse( mtype_id( "mon_zombie" ) );
    const item rock( itype_id( "test_rock" ) );
    const item rag( itype_id( "test_rag" ) );
    corpse.force_insert_item( rock, pocket_type::CONTAINER );
    corpse.force_insert_item( rag, pocket_type::CONTAINER );
    corpse.force_insert_item( rock, pocket_type::CORPSE );
    item_location root( map_cursor( pos ), &here.add_item( pos, corpse ) );
    REQUIRE( root );
    const auto pockets = root->get_all_standard_pockets();
    REQUIRE_FALSE( pockets.empty() );
    REQUIRE( pockets.front()->is_forbidden() );
    CHECK( immersion_inventory::can_loot_pocket( *root, *pockets.front() ) );
    REQUIRE( u.wear_item( item( itype_id( "test_backpack" ) ), false ) );
    const auto planned = game_menus::inv::immersion_loot_contents( root, false );
    REQUIRE( planned.size() == 2 );
    // Pick one from the expanded body by its actual nested location, not its row.
    item_location first = planned.front().first;
    u.pick_up( { { first, 0 } } );
    finish_immersion_activity( u );
    CHECK_FALSE( first );
    REQUIRE( root->all_items_top().size() == 1 );
    // Direct drag from the same corpse into a worn container uses the same
    // extraction exception, without making corpse pockets valid destinations.
    item_location dest = u.top_items_loc().front();
    item_location second( root, root->all_items_top().front() );
    u.assign_activity( insert_item_activity_actor( dest, { { second, second->count() } },
                       false, false, immersion_inventory::automatic_pocket ) );
    finish_immersion_activity( u );
    CHECK_FALSE( second );
    CHECK( root->all_items_top().empty() );
    CHECK( dest->all_items_top().size() == 2 );
    CHECK( root->get_all_standard_pockets().front()->is_forbidden() );
    REQUIRE( root->all_items_top( pocket_type::CORPSE ).size() == 1 );
    CHECK( root->all_items_top( pocket_type::CORPSE ).front()->typeId() == rock.typeId() );
    clear_character( u, true );
}

TEST_CASE( "immersion_smart_storage_with_multiple_eligible_pockets", "[immersion][inventory]" )
{
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    map &here = get_map();
    const tripoint_bub_ms pos = u.pos_bub();
    u.set_wielded_item( item( itype_id( "test_watertight_open_sealed_multipocket_container_2x250ml" ) ) );
    item_location dest = u.get_wielded_item();
    REQUIRE( dest );
    const item rock( itype_id( "test_rock" ) );
    const auto pockets = dest->get_all_standard_pockets();
    REQUIRE( pockets.size() == 2 );
    REQUIRE( pockets[0]->can_contain( rock ).success() );
    REQUIRE( pockets[1]->can_contain( rock ).success() );
    item_location first( map_cursor( pos ), &here.add_item( pos, rock ) );
    u.assign_activity( insert_item_activity_actor( dest, { { first, first->count() } }, false, false,
                       immersion_inventory::automatic_pocket ) );
    finish_immersion_activity( u );
    CHECK_FALSE( first );
    CHECK( dest->all_items_top().size() == 1 );
    // The only remaining candidate can be disabled; no item is removed.
    for( item_pocket *pocket : dest->get_all_standard_pockets() ) {
        pocket->settings.set_disabled( true );
    }
    item_location second( map_cursor( pos ), &here.add_item( pos, rock ) );
    u.assign_activity( insert_item_activity_actor( dest, { { second, second->count() } }, false, false,
                       immersion_inventory::automatic_pocket ) );
    finish_immersion_activity( u );
    CHECK( second );
    CHECK( dest->all_items_top().size() == 1 );
    clear_character( u, true );
}

TEST_CASE( "immersion_container_projection_hides_internal_pockets", "[immersion][inventory][ui]" )
{
    struct row {
        int parent;
        int depth;
        int pocket_index;
        bool open;
    };
    // Gear -> pocket -> physical box -> pocket -> item; empty sibling pocket.
    using namespace immersion_inventory;
    std::vector<row> rows = { { -1, 0, -2, true }, { 0, 1, 0, false },
        { 1, 2, -1, true }, { 2, 3, 0, false }, { 3, 4, -1, false },
        { 0, 1, 1, false }
    };
    CHECK( hidden_pocket( rows, 1, containers_view ) );
    CHECK_FALSE( hidden_pocket( rows, 1, pockets_view ) );
    CHECK( shown_parent( rows, 2, containers_view ) == 0 );
    CHECK( shown_depth( rows, 4, containers_view ) == 2 );
    CHECK( shown_depth( rows, 4, pockets_view ) == 4 );
    CHECK( ancestors_open( rows, 4, containers_view ) );
    CHECK_FALSE( ancestors_open( rows, 4, pockets_view ) );
    CHECK( has_shown_children( rows, 0, containers_view ) );
    rows[0].open = false;
    CHECK_FALSE( ancestors_open( rows, 2, containers_view ) );
    CHECK_FALSE( ancestors_open( rows, 1, pockets_view ) );
    CHECK_FALSE( ancestors_open( rows, 5, pockets_view ) );
    rows[0].open = true;
    rows[2].open = false;
    CHECK_FALSE( ancestors_open( rows, 4, containers_view ) );
    CHECK( ancestors_open( rows, 2, containers_view ) );
}

TEST_CASE( "immersion_rgb_palette_has_light_readable_defaults", "[immersion][inventory][ui]" )
{
    for( const auto &style : immersion_ui::category_styles ) {
        const auto color = immersion_ui::parse_rgb( style.rgb );
        REQUIRE( color.has_value() );
        CHECK( immersion_ui::luminance( *color ) >= .30f );
    }
    CHECK_FALSE( immersion_ui::parse_rgb( "NOPE12" ) );
    const ImVec4 dark = immersion_ui::readable_color( ImVec4( 0.f, 0.f, 0.f, 1.f ) );
    CHECK( immersion_ui::luminance( dark ) >= .30f );
    const float rgb[] = { 1.f, 0.f, 1.f };
    CHECK( immersion_ui::rgb_string( rgb ) == "FF00FF" );
}

TEST_CASE( "immersion_exact_pocket_transfer_is_conservative", "[immersion][inventory]" )
{
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    map &here = get_map();
    const tripoint_bub_ms pos = u.pos_bub();
    // This existing test item has two separate 250 ml storage pockets.
    u.set_wielded_item( item( itype_id( "test_watertight_open_sealed_multipocket_container_2x250ml" ) ) );
    item_location dest = u.get_wielded_item();
    REQUIRE( dest );
    REQUIRE( dest->get_all_standard_pockets().size() == 2 );
    const item rock( itype_id( "test_rock" ) );
    const item rag( itype_id( "test_rag" ) );
    item_location first( map_cursor( pos ), &here.add_item( pos, rock ) );
    item_location second( map_cursor( pos ), &here.add_item( pos, rag ) );
    REQUIRE( dest->get_all_standard_pockets()[1]->can_contain( rock ).success() );
    // Both items are selected but only the rock can fit. The rag must remain on the ground.
    u.assign_activity( insert_item_activity_actor( dest, { { first, first->count() }, { second, second->count() } },
                       false, false, 1 ) );
    finish_immersion_activity( u );
    REQUIRE( dest );
    CHECK( dest->get_all_standard_pockets()[0]->all_items_top().empty() );
    REQUIRE( dest->get_all_standard_pockets()[1]->all_items_top().size() == 1 );
    CHECK( dest->get_all_standard_pockets()[1]->all_items_top().front()->typeId() == rock.typeId() );
    REQUIRE( second );
    CHECK( second->typeId() == rag.typeId() );
    CHECK_FALSE( first );
    // Move the rock from the second pocket into the first, using the actual nested item location.
    item_location nested( dest, dest->get_all_standard_pockets()[1]->all_items_top().front() );
    u.assign_activity( insert_item_activity_actor( dest, { { nested, nested->count() } }, false, false, 0 ) );
    finish_immersion_activity( u );
    REQUIRE( dest );
    CHECK( dest->get_all_standard_pockets()[1]->all_items_top().empty() );
    REQUIRE( dest->get_all_standard_pockets()[0]->all_items_top().size() == 1 );
    CHECK( dest->get_all_standard_pockets()[0]->all_items_top().front()->typeId() == rock.typeId() );
    // Disabled pocket, cancellation, and same-pocket drops must leave contents untouched.
    dest->get_all_standard_pockets()[1]->settings.set_disabled( true );
    u.assign_activity( insert_item_activity_actor( dest, { { second, second->count() } }, false, false, 1 ) );
    finish_immersion_activity( u );
    CHECK( second );
    CHECK( dest->get_all_standard_pockets()[1]->all_items_top().empty() );
    dest->get_all_standard_pockets()[1]->settings.set_disabled( false );
    u.assign_activity( insert_item_activity_actor( dest, { { second, second->count() } }, false, false, 1 ) );
    u.cancel_activity();
    CHECK( second );
    CHECK( dest->get_all_standard_pockets()[1]->all_items_top().empty() );
    clear_character( u, true );
}

TEST_CASE( "immersion_equipped_items_can_move_into_exact_pockets", "[immersion][inventory]" )
{
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    REQUIRE( u.wear_item( item( itype_id( "test_backpack" ) ), false ) );
    item_location dest = u.top_items_loc().front();
    REQUIRE( dest );
    const item rock( itype_id( "test_rock" ) );
    u.set_wielded_item( rock );
    item_location source = u.get_wielded_item();
    REQUIRE( source );
    dest->get_all_standard_pockets()[0]->settings.set_disabled( true );
    u.assign_activity( insert_item_activity_actor( dest, { { source, 1 } }, false, false, 0 ) );
    finish_immersion_activity( u );
    CHECK( u.get_wielded_item() == source );
    CHECK( dest->all_items_top().empty() );

    dest->get_all_standard_pockets()[0]->settings.set_disabled( false );
    u.assign_activity( insert_item_activity_actor( dest, { { source, 1 } }, false, false, 0 ) );
    finish_immersion_activity( u );
    CHECK_FALSE( u.get_wielded_item() );
    REQUIRE( dest->all_items_top().size() == 1 );
    CHECK( dest->all_items_top().front()->typeId() == rock.typeId() );

    const itype_id socks( "socks" );
    REQUIRE( u.wear_item( item( socks ), false ) );
    item_location clothing;
    for( const item_location &loc : u.top_items_loc() ) {
        if( loc->typeId() == socks ) {
            clothing = loc;
        }
    }
    REQUIRE( clothing );
    REQUIRE( dest->get_all_standard_pockets()[0]->can_contain( *clothing ).success() );
    u.assign_activity( insert_item_activity_actor( dest, { { clothing, 1 } }, false, false, 0 ) );
    finish_immersion_activity( u );
    CHECK_FALSE( clothing );
    REQUIRE( dest->all_items_top().size() == 2 );
    const auto contents = dest->all_items_top();
    CHECK( std::any_of( contents.begin(), contents.end(),
    [&]( const item *it ) { return it->typeId() == socks; } ) );
    clear_character( u, true );
}

TEST_CASE( "immersion_bulk_magazines_conserve_ammunition", "[immersion][inventory]" )
{
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    item pack( itype_id( "test_backpack" ) );
    const itype_id ammo( "test_9mm_ammo" );
    item short_mag( itype_id( "test_glockmag" ) );
    item long_mag( itype_id( "test_glockbigmag" ) );
    short_mag.ammo_set( ammo, 8 );
    long_mag.ammo_set( ammo, 16 );
    REQUIRE( pack.put_in( short_mag, pocket_type::CONTAINER ).success() );
    REQUIRE( pack.put_in( long_mag, pocket_type::CONTAINER ).success() );
    REQUIRE( u.wear_item( pack, false ) );
    item_location worn = u.top_items_loc().front();
    std::vector<item_location> magazines;
    for( item *child : worn->all_items_top() ) {
        magazines.emplace_back( worn, child );
    }
    REQUIRE( magazines.size() == 2 );
    unload_activity_actor::start_magazine_batch( u, magazines );
    finish_immersion_activity( u );
    int rounds = 0;
    for( const item_location &mag : magazines ) {
        REQUIRE( mag );
        CHECK( mag->ammo_remaining() == 0 );
    }
    for( item_location loc : u.all_items_loc() ) {
        if( loc && loc->typeId() == ammo ) {
            rounds += loc->charges;
        }
    }
    for( const item &ground : get_map().i_at( u.pos_bub() ) ) {
        if( ground.typeId() == ammo ) {
            rounds += ground.charges;
        }
    }
    CHECK( rounds == 24 );
    clear_character( u, true );
}

// Coverage symbols are based on real armor coverage rather than the item name.
TEST_CASE( "immersion_ui_coverage_uses_bodyparts", "[immersion][inventory][ui]" )
{
    const item pants( itype_id( "test_pants_fur" ) );
    const item gloves( itype_id( "test_boxing_gloves" ) );
    const item rock( itype_id( "test_rock" ) );
    CHECK( immersion_ui::coverage_codes( pants ) == "L" );
    CHECK( immersion_ui::coverage_codes( gloves ) == "G" );
    CHECK( immersion_ui::coverage_codes( rock ).empty() );
}


TEST_CASE( "immersion_camp_daily_work_shift", "[immersion][camp]" )
{
    using immersion_camp::within_work_shift;
    CHECK( within_work_shift( 0, 8, 17, 23 ) );
    CHECK_FALSE( within_work_shift( 2, 8, 17, 12 ) );
    CHECK_FALSE( within_work_shift( 1, 8, 17, 7 ) );
    CHECK( within_work_shift( 1, 8, 17, 8 ) );
    CHECK( within_work_shift( 1, 8, 17, 16 ) );
    CHECK_FALSE( within_work_shift( 1, 8, 17, 17 ) );
    CHECK( within_work_shift( 1, 22, 6, 23 ) );
    CHECK( within_work_shift( 1, 22, 6, 0 ) );
    CHECK_FALSE( within_work_shift( 1, 22, 6, 6 ) );
    CHECK( within_work_shift( 1, 8, 8, 14 ) );
}

TEST_CASE( "immersion_camp_order_completion_requires_matching_generation", "[immersion][camp]" )
{
    npc worker;
    worker.set_value( "imm_camp_order_generation", 5 );
    worker.set_value( "imm_camp_order_mode", 1 );
    worker.set_value( "imm_camp_order_count", 2 );
    worker.set_value( "imm_camp_order_pending", 1 );
    const item unused( itype_id( "test_rock" ) );
    // A stale craft generation cannot alter the current production order.
    immersion_camp::record_order_completion( worker, unused );
    CHECK( immersion_camp::work_setting( worker, "imm_camp_order_count", 0, 1000000 ) == 2 );
    CHECK( immersion_camp::work_setting( worker, "imm_camp_order_pending", 0, 1 ) == 1 );
    worker.set_value( "imm_camp_order_count", -1 );
    CHECK( immersion_camp::work_setting( worker, "imm_camp_order_count", 0, 1000000 ) == 0 );
}

TEST_CASE( "immersion_camp_blueprint_brush_footprints", "[immersion][camp]" )
{
    using namespace immersion_camp;
    const tripoint_bub_ms a( 4, 5, 0 );
    const tripoint_bub_ms b( 8, 8, 0 );
    const auto filled = footprint( a, b, brush::fill );
    CHECK( filled.size() == 20 );
    CHECK( filled == footprint( b, a, brush::fill ) );
    CHECK( footprint( a, b, brush::outline ).size() == 14 );
    CHECK( footprint( a, a, brush::outline ) == std::vector<tripoint_bub_ms>{ a } );
    CHECK( footprint( a, b, brush::single ) == std::vector<tripoint_bub_ms>{ b } );
    const auto line = footprint( a, b, brush::line );
    REQUIRE( line.size() == 5 );
    CHECK( line.front() == a );
    CHECK( line.back() == b );
    CHECK( footprint( a, tripoint_bub_ms( 8, 8, 1 ), brush::line ).empty() );
    CHECK( footprint( a, tripoint_bub_ms( 100, 100, 0 ), brush::fill ).empty() );
    const auto runs = zone_runs( footprint( a, b, brush::outline ) );
    int total = 0;
    for( const auto &run : runs ) {
        CHECK( run.first.y() == run.second.y() );
        total += run.second.x() - run.first.x() + 1;
    }
    CHECK( total == 14 );
    CHECK( zone_runs( { a, a, tripoint_bub_ms( 5, 5, 0 ) } ).size() == 1 );
}

TEST_CASE( "immersion_camp_hourly_schedule_and_queue", "[immersion][camp]" )
{
    using namespace immersion_camp;
    npc worker;
    CHECK( hourly_slot( worker, 8 ) == 1 );
    worker.set_value( "imm_camp_hour_8", 2 );
    CHECK( hourly_slot( worker, 8 ) == 2 );
    worker.set_value( "imm_camp_hour_8", 9 );
    CHECK( hourly_slot( worker, 8 ) == 1 );
    for( int id = 1; id < 32; ++id ) {
        int due = 0;
        for( int minute = 0; minute < 60; ++minute ) {
            due += job_search_due( id, minute );
        }
        CHECK( due == 6 );
    }
    const std::vector<queued_order> queue = {
        { recipe_id( "test_first" ), 1, 3 }, { recipe_id( "test_second" ), 2, 8 }
    };
    save_local_queue( worker, queue );
    const auto loaded = local_queue( worker );
    REQUIRE( loaded.size() == 2 );
    CHECK( loaded[0].recipe == queue[0].recipe );
    CHECK( loaded[1].count == 8 );
    CHECK( loaded[1].mode == 2 );
    CHECK_FALSE( promote_local_order( worker ) ); // invalid recipe must remain queued
    CHECK( local_queue( worker ).size() == 2 );
    save_local_queue( worker, {} );
    CHECK( local_queue( worker ).empty() );
}

TEST_CASE( "immersion_hover_comparison_matches_body_parts_and_layer", "[immersion][inventory]" )
{
    avatar &u = get_avatar();
    clear_character( u, true );
    const item pack( itype_id( "test_backpack" ) );
    const item mini( itype_id( "test_mini_backpack" ) );
    const item shirt( itype_id( "test_longshirt" ) );
    const item rock( itype_id( "test_rock" ) );
    REQUIRE( immersion_ui::comparison_parts( pack, mini ).size() == 1 );
    CHECK( immersion_ui::comparison_parts( pack, shirt ).empty() );
    CHECK( immersion_ui::comparison_parts( pack, rock ).empty() );
    CHECK( immersion_ui::comparison_parts( pack, pack ).empty() );
    CHECK_FALSE( immersion_ui::equipment_comparison( mini, u ).empty() );
    REQUIRE( u.wear_item( pack, false ) );
    REQUIRE( u.wear_item( shirt, false ) );
    const std::string tooltip = immersion_ui::equipment_comparison( mini, u );
    CHECK( tooltip.find( "Coverage" ) != std::string::npos );
    CHECK( tooltip.find( "Enc." ) != std::string::npos );
    CHECK( tooltip.find( "Bullet" ) != std::string::npos );
    CHECK( immersion_ui::equipment_comparison( rock, u ).empty() );
    for( const item_location &loc : u.top_items_loc() ) {
        REQUIRE( loc );
        if( u.is_worn( *loc ) ) {
            CHECK( immersion_ui::equipment_comparison( *loc, u ).empty() );
        }
    }
    clear_character( u, true );
}

TEST_CASE( "immersion_door_security_native_lock_cycle", "[immersion][doors]" )
{
    clear_map();
    map &here = get_map();
    avatar &u = get_avatar();
    const tripoint_bub_ms door{ 60, 60, 0 };
    const tripoint_bub_ms inside{ 60, 59, 0 };
    const tripoint_bub_ms outside{ 60, 61, 0 };
    const tripoint_bub_ms old_position = u.pos_bub();
    u.setpos( here, inside );
    here.ter_set( inside, ter_str_id( "t_floor" ) );
    here.ter_set( outside, ter_str_id( "t_grass" ) );
    here.ter_set( tripoint_bub_ms{ 59, 60, 0 }, ter_str_id( "t_wall" ) );
    here.ter_set( tripoint_bub_ms{ 61, 60, 0 }, ter_str_id( "t_wall" ) );
    const std::pair<const char *, const char *> pairs[] = {
        { "t_door_c", "t_door_locked" },
        { "t_door_c_peep", "t_door_locked_peep" },
        { "t_door_metal_c", "t_door_metal_pickable" }
    };
    for( const auto &pair : pairs ) {
        CAPTURE( pair.first );
        here.ter_set( door, ter_str_id( pair.first ) );
        here.build_map_cache( 0, true );
        REQUIRE( immersion_doors::correct_side( here, inside, door ) );
        // Closed compatible entrances are physically impassable, not occupied.
        CHECK_FALSE( g->is_empty( door ) );
        CHECK( immersion_community::security_lock_allowed( false, true, false, false, true, true ) );
        CHECK_FALSE( immersion_community::security_lock_allowed( false, true, false, false, false, true ) );
        CHECK_FALSE( immersion_community::security_lock_allowed( false, true, false, false, true, false ) );
        CHECK( immersion_community::entrance_defense( true, false, 0 ) == 2 );
        CHECK( immersion_community::entrance_defense( true, true, 0 ) == 5 );
        CHECK( immersion_community::entrance_defense( true, true, 5 ) == 0 );
        CHECK_FALSE( immersion_doors::toggle( here, outside, door ) );
        CHECK_FALSE( immersion_doors::toggle( here, { 59, 59, 0 }, door ) );
        CHECK_FALSE( immersion_doors::toggle( here, { 60, 59, 1 }, door ) );
        here.set_map_damage( door, 5 );
        REQUIRE( immersion_doors::toggle( here, inside, door ) );
        CHECK( here.ter( door ) == ter_str_id( pair.second ) );
        CHECK( here.get_map_damage( door ) == 5 );
        CHECK( here.ter( door )->lockpick_result == ter_str_id( pair.first ) );
        CHECK_FALSE( here.open_door( u, door, false, true ) );
        CHECK_FALSE( immersion_doors::toggle( here, outside, door ) );
        REQUIRE( immersion_doors::toggle( here, inside, door ) );
        CHECK( here.ter( door ) == ter_str_id( pair.first ) );
        CHECK( here.get_map_damage( door ) == 5 );
        CHECK( here.open_door( u, door, false, true ) );
    }
    for( const char *excluded : { "t_door_o", "t_door_b", "t_door_locked_alarm",
                                  "t_door_makeshift_c", "t_door_glass_c", "t_door_metal_elocked",
                                  "t_door_metal_locked", "t_door_metal_interior_locked",
                                  "t_door_metal_c_peep", "t_door_bar_locked" } ) {
        CAPTURE( excluded );
        here.ter_set( door, ter_str_id( excluded ) );
        CHECK_FALSE( immersion_doors::toggle( here, inside, door ) );
        CHECK( here.ter( door ) == ter_str_id( excluded ) );
    }
    here.ter_set( door, ter_str_id( "t_door_c" ) );
    here.ter_set( outside, ter_str_id( "t_floor" ) );
    here.build_map_cache( 0, true );
    CHECK_FALSE( immersion_doors::toggle( here, inside, door ) );
    CHECK_FALSE( immersion_doors::toggle( here, outside, door ) );
    here.ter_set( inside, ter_str_id( "t_grass" ) );
    here.ter_set( outside, ter_str_id( "t_grass" ) );
    here.build_map_cache( 0, true );
    CHECK_FALSE( immersion_doors::toggle( here, inside, door ) );
    u.setpos( here, old_position );
    clear_map();
}

TEST_CASE( "immersion_survivor_radio_daily_schedule", "[immersion][radio]" )
{
    using namespace immersion_survivor_radio;
    CHECK( frequency < 0 );
    for( int day = 0; day < 366; ++day ) {
        int count = 0;
        int previous = -30;
        for( int minute = 0; minute < minutes_per_day; ++minute ) {
            if( is_scheduled( day, minute ) ) {
                CHECK( minute - previous >= 30 );
                previous = minute;
                ++count;
            }
        }
        for( int slot = 0; slot < daily_count( day ); ++slot ) {
            const int minute = scheduled_minute( day, slot );
            const int absolute = day * minutes_per_day + minute;
            CHECK( open_slot( day, minute ) == absolute );
            CHECK( regular_poll( absolute, -1 ) );
            CHECK( regular_poll( absolute + poll_minutes, -1 ) );
            CHECK_FALSE( regular_poll( absolute + poll_minutes, absolute ) );
            CHECK_FALSE( regular_poll( absolute + retry_window + 1, -1 ) );
        }
        CHECK( count == daily_count( day ) );
        CHECK( count >= 12 );
        CHECK( count <= 20 );
        CHECK_FALSE( is_scheduled( day, -1 ) );
        CHECK_FALSE( is_scheduled( day, minutes_per_day ) );
        CHECK( roster_limit( -day, day ) >= 6 );
        CHECK( roster_limit( -day, day ) <= 10 );
    }
}

TEST_CASE( "immersion_survivor_radio_save_and_no_catchup", "[immersion][radio]" )
{
    using namespace immersion_survivor_radio;
    override_option enabled( "IMM_SURVIVOR_NETWORK", "true" );
    overmapbuffer empty;
    const time_point scheduled = calendar::turn_zero + scheduled_minute( 3, 0 ) * 1_minutes +
                                 3_days;
    const tripoint_abs_omt pos( 20, 20, 0 );
    const auto snapshot = []( const overmapbuffer &state ) {
        std::ostringstream out;
        JsonOut json( out );
        state.serialize_immersion_world( json );
        return out.str();
    };
    const std::string initial = snapshot( empty );
    const size_t messages = Messages::size();
    empty.receive_survivor_radio( scheduled + 1_turns, pos );
    CHECK( snapshot( empty ) == initial );
    empty.receive_survivor_radio( scheduled, pos );
    CHECK( Messages::size() == messages ); // no NPCs, no invented report
    const std::string consumed = snapshot( empty );
    CHECK( consumed != initial );
    empty.receive_survivor_radio( scheduled, pos + point::east );
    CHECK( snapshot( empty ) == consumed ); // same instant, new region/receiver
    overmapbuffer restored;
    restored.deserialize_immersion_world( json_loader::from_string( consumed ) );
    CHECK( snapshot( restored ) == consumed );
    restored.receive_survivor_radio( scheduled, pos );
    CHECK( snapshot( restored ) == consumed );
    // Old saves have no radio fields; loading one initializes an empty network.
    restored.deserialize_immersion_world( json_loader::from_string(
            R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[]})" ) );
    CHECK( snapshot( restored ) == initial );
    restored.receive_survivor_radio( scheduled, tripoint_abs_omt( 20, 20, -3 ) );
    CHECK( Messages::size() == messages );
    CHECK( snapshot( restored ) == consumed );
}

TEST_CASE( "immersion_npc_brain_priority_and_fallback", "[immersion][npc][brain]" )
{
    namespace brain = immersion_npc_brain;
    using brain::goal;
    brain::context c;
    c.independent = true;
    c.reader = true;
    c.laid_back = true;
    c.profession = goal::repair;
    c.ambition = goal::study;
    c.rebuild_available = true;
    c.thirst = 120;
    c.personal_need = goal::water;
    c.community_need = goal::meal;
    auto ranked = brain::rank( c );
    CHECK( ranked.front().task == goal::water );
    CHECK( ranked.front().priority == brain::tier::survival );
    for( std::size_t i = 0; i < brain::task_ids.size(); ++i ) {
        if( brain::task_ids[i] == goal::water ) {
            c.next_allowed[i] = brain::blocked_until( c.now );
        }
    }
    ranked = brain::rank( c );
    CHECK( ranked.front().task == goal::explore );
    CHECK( ranked.front().priority == brain::tier::survival );
    c.now = immersion_autonomy::retry_seconds;
    CHECK( brain::rank( c ).front().task == goal::water );
    c.thirst = 0;
    c.personal_need = goal::none;
    c.community_need = goal::meal;
    CHECK( brain::rank( c ).front().task == goal::meal );
    brain::candidate active{ goal::study, brain::tier::personal, 30 };
    brain::candidate incoming{ goal::repair, brain::tier::personal, 80 };
    CHECK_FALSE( brain::should_preempt( active, incoming, false, true ) );
    CHECK( brain::should_preempt( active, incoming, false, false ) );
    CHECK( brain::should_preempt( active, incoming, true, true ) );
    incoming.priority = brain::tier::survival;
    CHECK( brain::should_preempt( active, incoming, false, true ) );
}

TEST_CASE( "immersion_unified_dispatch_priority", "[immersion][npc][brain]" )
{
    namespace brain = immersion_npc_brain;
    using stage = brain::dispatch_stage;
    brain::dispatch_context c;
    c.enabled = true;
    c.stock_due = true;
    CHECK( brain::dispatch_order( c )[1] == stage::logistics );
    c.committed = true;
    CHECK( brain::dispatch_order( c )[0] == stage::continuation );
    CHECK( brain::dispatch_order( c )[1] == stage::none );
    c.evacuation = true;
    CHECK( brain::dispatch_order( c )[0] == stage::evacuation );
    CHECK( brain::dispatch_order( c )[1] == stage::none );
    c.native_blocked = true;
    CHECK( brain::dispatch_order( c )[0] == stage::none );
    c.native_blocked = c.evacuation = c.committed = false;
    c.alert = true;
    CHECK( brain::dispatch_order( c )[1] == stage::decision );
    c.urgent = true;
    CHECK( brain::dispatch_order( c )[1] == stage::logistics );
    bool checked = false;
    CHECK( brain::claim_attempt( checked ) );
    CHECK_FALSE( brain::claim_attempt( checked ) );
    npc actor;
    immersion_autonomy::begin( actor, immersion_autonomy::goal::study, 60 );
    actor.set_value( "imm_stock_urgent", 1 );
    immersion_autonomy::finish( actor, brain::outcome::interrupted );
    CHECK( immersion_autonomy::number( actor, immersion_autonomy::next_key ) ==
           immersion_autonomy::now() );
    immersion_autonomy::record_immediate( actor, immersion_autonomy::goal::storage );
    CHECK( immersion_autonomy::number( actor, brain::last_goal_key ) ==
           static_cast<int>( immersion_autonomy::goal::storage ) );
    CHECK( immersion_autonomy::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::completed ) );
}

// Native saved NPC variables preserve the lifecycle outcome; loss of an activity
// marker alone is not evidence that a task completed.
TEST_CASE( "immersion_npc_brain_native_completion_evidence", "[immersion][npc][brain]" )
{
    namespace brain = immersion_npc_brain;
    namespace aut = immersion_autonomy;
    npc actor;
    aut::begin( actor, aut::goal::study, 600 );
    aut::finish( actor, brain::outcome::unconfirmed );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::unconfirmed ) );
    aut::begin( actor, aut::goal::study, 600 );
    aut::confirm( actor, aut::goal::repair );
    aut::finish( actor, brain::outcome::unconfirmed );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::unconfirmed ) );
    aut::begin( actor, aut::goal::study, 600 );
    aut::confirm( actor, aut::goal::study );
    aut::finish( actor, brain::outcome::unconfirmed );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::completed ) );
    aut::begin( actor, aut::goal::repair, 600 );
    aut::finish( actor, false );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::interrupted ) );
    CHECK( aut::current( actor ) == aut::goal::none );
    CHECK( aut::number( actor, brain::resume_key ) == static_cast<int>( aut::goal::repair ) );
    CHECK( aut::number( actor, aut::task_key( aut::goal::repair ).c_str() ) ==
           brain::retry_at( aut::now(), aut::goal::repair, brain::outcome::interrupted ) );
    // Successful unrelated chores must not erase an interrupted long job.
    aut::begin( actor, aut::goal::water, 60 );
    aut::finish( actor, true );
    CHECK( aut::number( actor, brain::resume_key ) == static_cast<int>( aut::goal::repair ) );
    aut::begin( actor, aut::goal::explore, 60 );
    actor.set_value( "imm_auto_facility", static_cast<int>( aut::goal::repair ) );
    aut::finish( actor, brain::outcome::arrived );
    CHECK( aut::number( actor, brain::last_goal_key ) == static_cast<int>( aut::goal::repair ) );
    CHECK( aut::number( actor, brain::last_outcome_key ) == static_cast<int>( brain::outcome::arrived ) );
    CHECK( aut::number( actor, aut::task_key( aut::goal::repair ).c_str() ) == aut::now() );
    aut::begin( actor, aut::goal::repair, 600 );
    aut::confirm( actor, aut::goal::repair );
    aut::finish( actor, brain::outcome::unconfirmed );
    CHECK_FALSE( actor.maybe_get_value( brain::resume_key ) );
    CHECK( aut::number( actor, aut::task_key( aut::goal::repair ).c_str() ) ==
           brain::retry_at( aut::now(), aut::goal::repair, brain::outcome::completed ) );
}

// A route, arrived intent or marked activity must actually own its lease.
TEST_CASE( "immersion_facility_claim_expiry_and_handoff", "[immersion][npc][brain]" )
{
    namespace aut = immersion_autonomy;
    namespace brain = immersion_npc_brain;
    brain::facility_context c;
    c.stage = brain::facility_stage::approach;
    c.now = 100;
    c.expires = 160;
    c.intent_until = 160;
    c.eligible = c.coordinates_valid = c.target_matches = true;
    CHECK( brain::facility_live( c ) );
    c.target_matches = false;
    CHECK_FALSE( brain::facility_live( c ) );
    c.stage = brain::facility_stage::pending;
    CHECK_FALSE( brain::facility_live( c ) );
    c.at_stand = true;
    CHECK( brain::facility_live( c ) );
    c.stage = brain::facility_stage::activity;
    CHECK_FALSE( brain::facility_live( c ) );
    c.activity_matches = true;
    CHECK( brain::facility_live( c ) );
    c.eligible = false;
    CHECK_FALSE( brain::facility_live( c ) );
    c.eligible = true;
    c.expires = c.now + brain::facility_lease_seconds + 1;
    CHECK_FALSE( brain::facility_live( c ) );
    c.expires = 160;
    c.intent_until = c.now;
    CHECK_FALSE( brain::facility_live( c ) );

    npc actor;
    actor.spawn_at_precise( project_to<coords::ms>( tripoint_abs_omt( 2, 3, 0 ) ) );
    aut::set_facility_claim( actor, actor.pos_abs(), 999, actor.pos_abs() );
    CHECK( aut::number( actor, "imm_facility_expiry" ) == aut::now() + 600 );
    REQUIRE( actor.maybe_get_value( "imm_facility_resource" ) );
    aut::set_facility_claim( actor, actor.pos_abs(), 60 );
    CHECK_FALSE( actor.maybe_get_value( "imm_facility_resource" ) );
    CHECK( aut::number( actor, "imm_facility_expiry" ) == aut::now() + 60 );
    actor.set_value( "imm_facility_pending", static_cast<int>( aut::goal::repair ) );
    actor.set_value( "imm_facility_pending_until", aut::now() );
    aut::finish( actor, brain::outcome::interrupted );
    CHECK( aut::number( actor, brain::last_goal_key ) == static_cast<int>( aut::goal::repair ) );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::interrupted ) );
    CHECK_FALSE( actor.maybe_get_value( "imm_facility_claim" ) );
}

// Leave and re-enter authority without a stale physical lease or invented
// activity completion. A same-site ticket is eligible to be ranked again,
// but an expired or displaced ticket cannot resume the old job.
TEST_CASE( "immersion_npc_lifecycle_handoff_and_lease", "[immersion][npc][brain]" )
{
    namespace aut = immersion_autonomy;
    namespace brain = immersion_npc_brain;
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    npc actor;
    actor.spawn_at_precise( project_to<coords::ms>( tripoint_abs_omt( 2, 3, 0 ) ) );
    actor.set_value( "imm_facility_pending", static_cast<int>( aut::goal::repair ) );
    actor.set_value( "imm_facility_pending_until", aut::now() + 60 );
    actor.set_value( "imm_facility_claim", actor.pos_abs() );
    actor.set_value( "imm_facility_resource", actor.pos_abs() );
    actor.set_value( "imm_facility_expiry", aut::now() + 60 );
    actor.immersion_cancel_autonomy();
    CHECK( aut::number( actor, brain::last_goal_key ) == static_cast<int>( aut::goal::repair ) );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::interrupted ) );
    CHECK_FALSE( actor.maybe_get_value( "imm_facility_pending" ) );
    CHECK_FALSE( actor.maybe_get_value( "imm_facility_claim" ) );
    CHECK_FALSE( actor.maybe_get_value( "imm_facility_resource" ) );
    CHECK( aut::resume_intent( actor ) == aut::goal::repair );
    const int deadline = aut::number( actor, brain::resume_until_key );
    actor.immersion_cancel_autonomy();
    CHECK( aut::number( actor, brain::resume_until_key ) == deadline );
    actor.spawn_at_precise( project_to<coords::ms>( tripoint_abs_omt( 3, 3, 0 ) ) );
    CHECK( aut::resume_intent( actor ) == aut::goal::none );
    CHECK_FALSE( actor.maybe_get_value( brain::resume_origin_key ) );

    aut::begin( actor, aut::goal::meal, 600 );
    aut::confirm( actor, aut::goal::meal );
    actor.immersion_cancel_autonomy();
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::completed ) );
    aut::begin( actor, aut::goal::study, 600 );
    aut::finish( actor, brain::outcome::unconfirmed );
    CHECK( aut::resume_intent( actor ) == aut::goal::study );
    actor.set_value( brain::resume_until_key, aut::now() );
    CHECK( aut::resume_intent( actor ) == aut::goal::none );
    CHECK_FALSE( actor.maybe_get_value( brain::resume_key ) );
    aut::begin( actor, aut::goal::storage, 60 );
    aut::finish( actor, false );
    CHECK( aut::resume_intent( actor ) == aut::goal::storage );
    aut::record_immediate( actor, aut::goal::storage );
    CHECK( aut::resume_intent( actor ) == aut::goal::none );
    CHECK( aut::number( actor, brain::last_outcome_key ) ==
           static_cast<int>( brain::outcome::completed ) );
}

// A stationary resident with autonomy disabled can be a real broadcaster.
TEST_CASE( "immersion_radio_powered_receiver_live_day", "[immersion][radio][npc]" )
{
    using namespace immersion_survivor_radio;
    override_option enabled( "IMM_SURVIVOR_NETWORK", "true" );
    override_option no_chores( "IMM_NPC_AUTONOMY", "false" );
    clear_map();
    avatar &u = get_avatar();
    clear_character( u, true );
    map &here = get_map();
    const tripoint_bub_ms origin{ 60, 60, 0 };
    u.setpos( here, origin + point( 0, 3 ) );
    here.build_map_cache( 0, true );
    // Use the receiver's real compatible power supply, as in native tool tests.
    // A raw battery ammo ID is not necessarily accepted by the tool itself.
    item receiver( itype_id( "radio_on" ), calendar::turn );
    if( !receiver.magazine_current() && !receiver.magazine_default().is_null() ) {
        receiver.put_in( item( receiver.magazine_default() ), pocket_type::MAGAZINE_WELL );
        REQUIRE( receiver.magazine_current() != nullptr );
    }
    item *power_source = receiver.magazine_current();
    if( power_source == nullptr ) {
        power_source = &receiver;
    }
    const itype_id power_ammo = power_source->ammo_default();
    REQUIRE_FALSE( power_ammo.is_null() );
    power_source->ammo_set( power_ammo, -1 );
    REQUIRE( receiver.ammo_remaining() > 0 );
    const int full_charge = power_source->ammo_remaining();
    // Preserve native energy use while testing reception over an entire day.
    const int recharge_threshold = std::max( 1, full_charge / 4 );
    shared_ptr_fast<npc> resident = make_shared_fast<npc>();
    resident->normalize();
    resident->randomize( npc_class_id::NULL_ID() );
    resident->spawn_at_precise( here.get_abs( origin ) );
    overmap_buffer.insert_npc( resident );
    g->load_npcs();
    clear_character( *resident );
    resident->set_attitude( NPCATT_NULL );
    resident->mission = NPC_MISSION_SHELTER;
    resident->set_fac( faction_id( "no_faction" ) );
    resident->set_sleepiness( 0 );
    const time_point original_time = calendar::turn;
    std::ostringstream prior;
    JsonOut previous( prior );
    overmap_buffer.serialize_immersion_world( previous );
    overmap_buffer.deserialize_immersion_world( json_loader::from_string(
                R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[]})" ) );
    const time_point start = calendar::turn_zero + 30_days;
    calendar::turn = start;
    receiver.frequency = frequency;
    receiver.active = true;
    CHECK( receiver.ammo_remaining() > 0 );
    CHECK( overmap_buffer.survivor_radio_diagnostics( calendar::turn, u.pos_abs_omt() ).find(
               resident->get_name() ) != std::string::npos );
    immersion_life::record( *resident, immersion_life::event_kind::danger, resident->pos_abs_omt() );
    // Ground radios cannot consume a live slot or pending observation.
    receiver.process( here, nullptr, u.pos_bub() );
    CHECK_FALSE( immersion_life::observations( *resident ).empty() );
    if( !immersion_life::observations( *resident ).empty() ) {
        CHECK_FALSE( immersion_life::observations( *resident ).front().reported );
    }
    // Test the powered tool path, including native tick action, for a full day.
    Messages::clear_messages();
    for( int second = 0; second < 24 * 60 * 60; ++second ) {
        calendar::turn = start + second * 1_seconds;
        if( power_source->ammo_remaining() <= recharge_threshold ) {
            // Model the player replenishing the compatible battery before it dies.
            power_source->ammo_set( power_ammo, -1 );
        }
        receiver.process( here, &u, u.pos_bub() );
        if( !receiver.active ) {
            break;
        }
    }
    CHECK( receiver.active );
    const auto messages = Messages::recent_messages( 100 );
    const int received = std::count_if( messages.begin(), messages.end(), []( const auto &message ) {
        return message.second.find( "Radio | " ) != std::string::npos;
    } );
    CHECK( received >= 4 );
    const auto events = immersion_life::observations( *resident );
    CHECK( std::any_of( events.begin(), events.end(), []( const immersion_life::event &e ) {
        return e.kind == immersion_life::event_kind::danger && e.reported;
    } ) );
    std::ostringstream result;
    JsonOut json( result );
    overmap_buffer.serialize_immersion_world( json );
    // A successful regular slot, beyond the danger observation alone.
    CHECK( ( result.str().find( "landmark:" ) != std::string::npos ||
             result.str().find( "chatter:" ) != std::string::npos ) );
    const JsonObject delivered = json_loader::from_string( result.str() );
    CHECK( delivered.get_int( "radio_last_slot" ) >= 30 * minutes_per_day );
    // This is a targeted inspection; the full snapshot is parsed below.
    delivered.allow_omitted_members();
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( result.str() ) );
    std::ostringstream roundtrip;
    JsonOut roundtrip_json( roundtrip );
    overmap_buffer.serialize_immersion_world( roundtrip_json );
    CHECK( roundtrip.str() == result.str() );
    CHECK( resident->mission == NPC_MISSION_SHELTER );
    clear_npcs();
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( prior.str() ) );
    calendar::turn = original_time;
}

TEST_CASE( "immersion_modern_controls_policy", "[immersion][smoke][controls]" )
{
    namespace controls = immersion_controls;
    CHECK( controls::parse_detail( "classic" ) == controls::menu_detail::classic );
    CHECK( controls::parse_detail( "basic" ) == controls::menu_detail::basic );
    CHECK( controls::parse_detail( "most" ) == controls::menu_detail::most );
    CHECK( controls::parse_detail( "all" ) == controls::menu_detail::all );
    CHECK( controls::parse_detail( "invalid" ) == controls::menu_detail::classic );
    CHECK_FALSE( controls::menu_action( ACTION_NULL ) );
    CHECK_FALSE( controls::menu_action( ACTION_TIMEOUT ) );
    CHECK_FALSE( controls::menu_action( ACTION_SELECT ) );
    CHECK_FALSE( controls::menu_action( ACTION_SEC_SELECT ) );
    CHECK_FALSE( controls::menu_action( ACTION_CLICK_AND_DRAG ) );
    CHECK_FALSE( controls::menu_action( NUM_ACTIONS ) );
    CHECK( controls::menu_action( ACTION_MEND ) );
    CHECK( controls::action_group( ACTION_WEAR ) == controls::group::inventory );
    CHECK( controls::action_group( ACTION_CRAFT ) == controls::group::craft );
    CHECK( controls::action_group( ACTION_DEBUG ) == controls::group::developer );
    CHECK( controls::action_group( ACTION_FIRE ) == controls::group::combat );
    CHECK( controls::targeted_action( ACTION_OPEN ) );
    CHECK( controls::targeted_action( ACTION_GRAB ) );
    CHECK_FALSE( controls::targeted_action( ACTION_CRAFT ) );
    CHECK( controls::modal_context( "VEH_INTERACT" ) );
    CHECK( controls::modal_context( "CRAFTING" ) );
    CHECK_FALSE( controls::modal_context( "DEFAULTMODE" ) );
    CHECK_FALSE( controls::modal_context( "YESNO" ) );
    CHECK_FALSE( controls::modal_context( "STRING_INPUT" ) );
    CHECK_FALSE( controls::modal_right_click( controls::menu_detail::basic, "ERROR" ) );
    CHECK( controls::modal_right_click( controls::menu_detail::most, "ERROR" ) );
    CHECK_FALSE( controls::modal_right_click( controls::menu_detail::most, "QUIT" ) );
    CHECK( controls::modal_right_click( controls::menu_detail::all, "QUIT" ) );
    CHECK_FALSE( controls::modal_right_click( controls::menu_detail::all, "SEC_SELECT" ) );
    CHECK_FALSE( controls::modal_command( "SEC_SELECT" ) );
    CHECK( controls::modal_command( "REPAIR" ) );
}

TEST_CASE( "immersion_release_uses_native_grab_and_haul", "[immersion][smoke][controls]" )
{
    clear_map();
    clear_avatar();
    avatar &you = get_avatar();
    const tripoint_bub_ms adjacent = you.pos_bub() + tripoint_rel_ms( 1, 0, 0 );
    get_map().furn_set( adjacent, furn_str_id( "f_chair" ) );
    you.grab( object_type::FURNITURE, adjacent - you.pos_bub() );
    REQUIRE( you.get_grab_type() == object_type::FURNITURE );
    CHECK( immersion_controls::release_active_drag() );
    CHECK( you.get_grab_type() == object_type::NONE );
    you.start_autohaul();
    REQUIRE( you.is_autohauling() );
    CHECK( immersion_controls::release_active_drag() );
    CHECK_FALSE( you.is_hauling() );
    CHECK_FALSE( you.is_autohauling() );
    CHECK_FALSE( immersion_controls::release_active_drag() );
}

TEST_CASE( "immersion_context_arrival_guards", "[immersion][controls]" )
{
    using immersion_controls::may_arrive;
    CHECK( may_arrive( ACTION_EXAMINE, true, true, false, false, false, true ) );
    CHECK_FALSE( may_arrive( ACTION_EXAMINE, true, true, false, false, false, false ) );
    CHECK_FALSE( may_arrive( ACTION_EXAMINE, false, true, false, false, false, true ) );
    CHECK_FALSE( may_arrive( ACTION_EXAMINE, true, false, false, false, false, true ) );
    CHECK( may_arrive( ACTION_BUTCHER, true, true, true, true, false, false ) );
    CHECK_FALSE( may_arrive( ACTION_BUTCHER, true, true, false, true, false, false ) );
    CHECK_FALSE( may_arrive( ACTION_BUTCHER, true, true, true, false, false, false ) );
    CHECK( may_arrive( ACTION_SMASH, true, true, false, true, true, false ) );
    CHECK_FALSE( may_arrive( ACTION_SMASH, true, true, false, true, false, true ) );
    CHECK_FALSE( may_arrive( ACTION_FIRE, true, true, true, true, true, true ) );
}

TEST_CASE( "immersion_context_native_destination_cancel", "[immersion][controls]" )
{
    avatar &u = get_avatar();
    const tripoint_bub_ms target = u.pos_bub() + tripoint_rel_ms( 1, 0, 0 );
    player_activity arrival( activity_id( "ACT_TRAVELLING" ) );
    arrival.str_values = { "immersion_interact", "terrain", "furniture", "", "" };
    arrival.values = { static_cast<int>( ACTION_BUTCHER ) };
    arrival.placement = get_map().get_abs( target );
    u.set_destination( { target }, arrival );
    REQUIRE( u.has_destination() );
    CHECK( u.get_destination_activity().placement == arrival.placement );
    u.abort_automove();
    CHECK_FALSE( u.has_destination() );
    CHECK_FALSE( u.has_destination_activity() );
    CHECK( u.get_destination_activity().is_null() );
}

TEST_CASE( "immersion_living_world_capacity_and_transfer", "[immersion][living_world]" )
{
    using namespace immersion_living_world;
    CHECK( pressure( 10, 100, 90, 100 ) == 0.9 );
    CHECK( pressure( 80, 100, 10, 100 ) == 0.8 );
    CHECK( pressure( 0, 0, 0, 0 ) == 0.0 );
    CHECK( pressure( 1, 0, 0, 0 ) == 1.0 );
    CHECK_FALSE( prioritize_supplies( 0.49 ) );
    CHECK( prioritize_supplies( 0.50 ) );
    CHECK_FALSE( return_for_storage( 0.74, false ) );
    CHECK( return_for_storage( 0.75, false ) );
    CHECK( return_for_storage( 0.55, true ) );
    CHECK_FALSE( return_for_storage( 0.54, true ) );
    CHECK_FALSE( suspend_scavenging( 0.89 ) );
    CHECK( suspend_scavenging( 0.9 ) );
    int source = 7;
    int destination = 0;
    CHECK_FALSE( transfer_after_insert( []() { return false; }, [&]() { source = 0; } ) );
    CHECK( source == 7 );
    CHECK( destination == 0 );
    CHECK( transfer_after_insert( [&]() { destination = source; return true; },
                                   [&]() { source = 0; } ) );
    CHECK( source + destination == 7 );
    CHECK( source == 0 );
    CHECK( marked_study( { study_key } ) );
    CHECK_FALSE( marked_study( {} ) );
    CHECK_FALSE( marked_study( { "other" } ) );
    for( int id = 0; id < 20; ++id ) {
        int checks = 0;
        for( int minute = 0; minute < 60; ++minute ) {
            checks += routine_due( id, minute );
        }
        CHECK( checks == 6 );
    }
    npc unregistered;
    overmapbuffer empty;
    CHECK_FALSE( empty.immersion_local_routines_allowed( unregistered ) );
    CHECK_FALSE( empty.immersion_local_home( unregistered ).has_value() );
    CHECK_FALSE( immersion_camp::can_study_book( unregistered, item( itype_id( "test_rock" ) ) ) );
}


TEST_CASE( "immersion_humanity_stable_habits_and_directed_memories", "[immersion][humanity]" )
{
    using namespace immersion_humanity;
    for( int id = 1; id < 200; ++id ) {
        CHECK( static_cast<int>( habit_for( id, 0 ) ) < 4 );
        CHECK( static_cast<int>( habit_for( id, 1 ) ) >= 4 );
        CHECK( has_habit( id, habit_for( id, 0 ) ) );
    }
    ledger one;
    ledger two;
    REQUIRE( remember( one, 2, 100, event_kind::chat, 2, 60 ) );
    CHECK_FALSE( remember( one, 2, 159, event_kind::chat, 2, 60 ) );
    CHECK( remember( one, 2, 160, event_kind::chat, 2, 60 ) );
    CHECK( two.empty() );
    for( int i = 0; i < 8; ++i ) {
        REQUIRE( remember( one, 2, 200 + i, event_kind::treatment, 70, 0 ) );
    }
    CHECK( one.front().affinity == 100 );
    CHECK( one.front().memories.size() == max_memories );
    CHECK( remember( one, 2, 300, event_kind::shared_food, 6, 0 ) );
    for( int i = 3; i < 100; ++i ) {
        remember( one, i, 500 + i, event_kind::chat, 1, 0 );
    }
    CHECK( one.size() == max_contacts );
    REQUIRE( find( one, 2 ) != nullptr );
    const ledger &readonly = one;
    const contact *known = find( readonly, 2 );
    REQUIRE( known != nullptr );
    CHECK( known == find( one, 2 ) );
    CHECK( known->affinity == 100 );
    CHECK( find( readonly, -1 ) == nullptr );
    CHECK( encode( decode( encode( one ) ) ) == encode( one ) );
    CHECK( decode( "" ).empty() );
    CHECK( decode( std::string( 8193, 'x' ) ).empty() );
    CHECK_FALSE( remember( one, -1, 0, event_kind::chat, 1, 0 ) );
}

TEST_CASE( "immersion_autonomy_local_policy", "[immersion][autonomy]" )
{
    using namespace immersion_autonomy;
    for( int mask = 0; mask < 64; ++mask ) {
        immersion_npc_brain::context ctx;
        ctx.organized = mask & 1; ctx.reader = mask & 2; ctx.hardworking = mask & 4;
        ctx.laid_back = mask & 8; ctx.sociable = mask & 16; ctx.wanderer = mask & 32;
        const auto ranked = immersion_npc_brain::rank( ctx );
        std::set<goal> unique;
        for( const auto &entry : ranked ) { unique.insert( entry.task ); }
        CHECK( unique.size() == immersion_npc_brain::task_ids.size() );
        CHECK( unique.count( goal::storage ) == 1 );
        CHECK( unique.count( goal::fabricate ) == 1 );
    }
    CHECK( local_eligible( true, true, true, false, false ) );
    CHECK_FALSE( local_eligible( true, true, false, true, true ) );
    CHECK_FALSE( local_eligible( false, false, true, true, true ) );
    CHECK( task_safe( true, true, true, false, false, 99, 79, false ) );
    CHECK_FALSE( task_safe( true, false, true, false, false, 0, 0, false ) );
    CHECK_FALSE( task_safe( true, true, true, true, false, 0, 0, false ) );
    CHECK_FALSE( task_safe( true, true, true, false, false, 100, 0, false ) );
    CHECK_FALSE( task_safe( true, true, true, false, false, 0, 80, false ) );
    CHECK_FALSE( task_safe( true, true, true, false, false, 0, 0, true ) );
    CHECK( resident_travel_safe( true, true, true, false, false, false ) );
    CHECK_FALSE( resident_travel_safe( true, false, true, false, false, false ) );
    CHECK_FALSE( resident_travel_safe( true, true, true, true, false, false ) );
    CHECK_FALSE( resident_travel_safe( true, true, true, false, true, false ) );
    CHECK_FALSE( resident_travel_safe( true, true, true, false, false, true ) );
    CHECK( travel_goal( goal::explore ) );
    CHECK( travel_goal( goal::return_home ) );
    CHECK_FALSE( travel_goal( goal::rest ) );
    npc fresh;
    CHECK( current( fresh ) == goal::none );
    CHECK_FALSE( marked_activity( fresh ) );
    CHECK_FALSE( safe_identity( fresh ) );
    begin( fresh, goal::explore, travel_seconds );
    CHECK( current( fresh ) == goal::explore );
    CHECK_FALSE( expired( now(), number( fresh, deadline_key ) ) );
    finish( fresh, false );
    CHECK( current( fresh ) == goal::none );
    CHECK_FALSE( due( now(), number( fresh, next_key ) ) );
    fresh.set_value( goal_key, 999 );
    CHECK( current( fresh ) == goal::none );
}

// Exercise the actual NPC move dispatcher, not just the goal-ordering policy.
TEST_CASE( "immersion_starting_resident_moves_when_hungry", "[immersion][autonomy][npc]" )
{
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    clear_map();
    map &here = get_map();
    const tripoint_bub_ms origin{ 60, 60, 0 };
    for( int dx = -3; dx <= 3; ++dx ) {
        for( int dy = -3; dy <= 3; ++dy ) {
            here.ter_set( origin + point( dx, dy ), ter_str_id( "t_floor" ) );
        }
    }
    here.build_map_cache( 0, true );
    const tripoint_bub_ms old_player = get_avatar().pos_bub();
    get_avatar().setpos( here, origin + point( 0, 3 ) );
    shared_ptr_fast<npc> resident = make_shared_fast<npc>();
    resident->normalize();
    resident->randomize( npc_class_id::NULL_ID() );
    resident->spawn_at_precise( here.get_abs( origin ) );
    overmap_buffer.insert_npc( resident );
    g->load_npcs();
    clear_character( *resident );
    resident->set_attitude( NPCATT_NULL );
    resident->mission = NPC_MISSION_SHELTER;
    resident->set_fac( faction_id( "no_faction" ) );
    resident->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
    resident->set_hunger( 100 );
    resident->set_thirst( 80 );
    resident->set_sleepiness( 0 );
    resident->set_value( immersion_autonomy::home_key, resident->pos_abs() );
    const time_point old_time = calendar::turn;
    set_time_to_day();
    REQUIRE( resident->is_active() );
    REQUIRE( immersion_life::shelter_resident( *resident ) );
    REQUIRE( overmap_buffer.immersion_local_routines_allowed( *resident ) );
    const tripoint_abs_ms start = resident->pos_abs();
    for( int i = 0; i < 30 && resident->pos_abs() == start; ++i ) {
        resident->set_moves( 100 );
        resident->move();
        calendar::turn += 10_seconds;
    }
    CHECK( resident->pos_abs() != start );
    CHECK( resident->mission == NPC_MISSION_SHELTER );
    CHECK( std::abs( resident->pos_abs().x() - start.x() ) <= 8 );
    CHECK( std::abs( resident->pos_abs().y() - start.y() ) <= 8 );
    clear_npcs();
    get_avatar().setpos( here, old_player );
    calendar::turn = old_time;
}

// Identity and permissions exercise real loaded NPCs. Native mission and
// follower orders must not be mistaken for an independent work assignment.
TEST_CASE( "immersion_native_identity_and_work_permissions", "[immersion][npc][brain]" )
{
    override_option companion( "IMM_NPC_COMPANION_AUTONOMY", "true" );
    clear_map();
    const tripoint_bub_ms origin{ 60, 60, 0 };
    auto actor = make_shared_fast<npc>();
    actor->normalize();
    actor->randomize( npc_class_id::NULL_ID() );
    actor->spawn_at_precise( get_map().get_abs( origin ) );
    overmap_buffer.insert_npc( actor );
    g->load_npcs();
    clear_character( *actor );
    actor->set_fac( faction_id( "no_faction" ) );
    actor->mission = NPC_MISSION_NULL;
    actor->set_attitude( NPCATT_NULL );
    actor->set_known_to_u( true );
    actor->op_of_u.trust = 6;
    CHECK( actor->is_active() );
    CHECK( immersion_autonomy::safe_identity( *actor ) );
    CHECK( immersion_life::set_work_priority( *actor, immersion_life::need::water, 3 ) );
    actor->mission = NPC_MISSION_GUARD;
    CHECK_FALSE( immersion_autonomy::safe_identity( *actor ) );
    CHECK_FALSE( immersion_life::set_work_priority( *actor, immersion_life::need::water, 0 ) );
    actor->mission = NPC_MISSION_NULL;
    actor->set_attitude( NPCATT_KILL );
    CHECK_FALSE( immersion_autonomy::safe_identity( *actor ) );
    CHECK( immersion_autonomy::safe_identity( *actor, true ) );
    CHECK_FALSE( immersion_life::may_suggest_work( *actor ) );
    actor->set_attitude( NPCATT_NULL );
    actor->set_fac( faction_id( "your_followers" ) );
    actor->set_attitude( NPCATT_FOLLOW );
    CHECK( actor->is_player_ally() );
    CHECK_FALSE( immersion_autonomy::companion_allowed( *actor ) );
    actor->set_attitude( NPCATT_WAIT );
    CHECK( immersion_autonomy::companion_allowed( *actor ) );
    CHECK( immersion_life::work_priority( *actor, immersion_life::need::water ) == 3 );
    clear_npcs();
}

// Sample the actual move dispatcher with five simultaneously loaded residents.
// This is not a full continuous six-hour game simulation: physiology and the
// ordinary game turn loop are covered separately by the integration gate.
TEST_CASE( "immersion_five_resident_native_dispatch", "[immersion][npc][community]" )
{
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    clear_map();
    clear_avatar();
    map &here = get_map();
    avatar &u = get_avatar();
    const tripoint_bub_ms original_player = u.pos_bub();
    const time_point original_time = calendar::turn;
    const tripoint_bub_ms origin{ 60, 60, 0 };
    for( int x = -5; x <= 8; ++x ) {
        for( int y = -5; y <= 8; ++y ) {
            here.ter_set( origin + point( x, y ), ter_str_id( "t_floor" ) );
        }
    }
    here.build_map_cache( 0, true );
    u.setpos( here, origin + point( 8, 8 ) );
    std::vector<shared_ptr_fast<npc>> actors;
    std::vector<tripoint_abs_ms> starts;
    for( int i = 4; i >= 0; --i ) {
        const auto location = origin + point( i, 0 );
        auto actor = make_shared_fast<npc>();
        actor->normalize();
        actor->randomize( npc_class_id::NULL_ID() );
        actor->spawn_at_precise( here.get_abs( location ) );
        overmap_buffer.insert_npc( actor );
        g->load_npcs();
        clear_character( *actor );
        actor->setpos( here, location );
        actor->set_attitude( NPCATT_NULL );
        actor->mission = NPC_MISSION_SHELTER;
        actor->set_fac( faction_id( "no_faction" ) );
        actor->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
        actor->set_hunger( i % 2 ? 100 : 0 );
        actor->set_thirst( i % 2 ? 0 : 80 );
        actor->set_sleepiness( 0 );
        actor->set_value( immersion_autonomy::home_key, actor->pos_abs() );
        starts.push_back( actor->pos_abs() );
        actors.push_back( actor );
    }
    // Voluntary care must respect explicit opt-out even between co-residents.
    const auto address = here.get_abs( origin );
    actors[0]->set_value( immersion_life::community_key, address );
    actors[1]->set_value( immersion_life::community_key, address );
    CHECK( immersion_life::mutually_nonhostile( *actors[0], *actors[1] ) );
    CHECK( immersion_life::community_care_allowed( *actors[0], *actors[1] ) );
    const int saved_thirst = actors[0]->get_thirst();
    const int saved_hunger = actors[0]->get_hunger();
    actors[0]->set_thirst( 0 );
    actors[0]->set_hunger( 0 );
    actors[0]->set_value( immersion_life::rebuild_supply_site_key, address );
    actors[0]->set_value( immersion_life::rebuild_supply_until_key, immersion_autonomy::now() + 600 );
    CHECK( immersion_life::rebuild_supply_live( *actors[0] ) );
    actors[0]->set_thirst( 80 );
    CHECK_FALSE( immersion_life::rebuild_supply_live( *actors[0] ) );
    immersion_life::clear_rebuild_supply( *actors[0] );
    CHECK_FALSE( immersion_life::rebuild_supply_live( *actors[0] ) );
    actors[0]->set_thirst( saved_thirst );
    actors[0]->set_hunger( saved_hunger );
    actors[1]->set_value( immersion_life::care_permission_key, 0 );
    CHECK_FALSE( immersion_life::community_care_allowed( *actors[0], *actors[1] ) );
    actors[0]->remove_value( immersion_life::community_key );
    actors[1]->remove_value( immersion_life::community_key );
    actors[1]->remove_value( immersion_life::care_permission_key );
    set_time_to_day();
    std::set<int> moved;
    for( int round = 0; round < 90; ++round ) {
        std::set<tripoint_abs_ms> positions;
        for( size_t i = 0; i < actors.size(); ++i ) {
            npc &actor = *actors[i];
            actor.set_moves( 100 );
            actor.move();
            if( actor.pos_abs() != starts[i] ) { moved.insert( actor.getID().get_value() ); }
        }
        for( const auto &actor : actors ) {
            CHECK( positions.insert( actor->pos_abs() ).second );
        }
        calendar::turn += 1_minutes;
    }
    CHECK( moved.size() >= 3 );
    clear_npcs();
    u.setpos( here, original_player );
    calendar::turn = original_time;
}

TEST_CASE( "immersion_passive_food_processing_is_not_active_equipment", "[immersion][npc][community]" )
{
    using immersion_autonomy::safe_supply_activity;
    item drink( itype_id( "water_clean" ) );
    REQUIRE( drink.has_temperature() );
    REQUIRE( drink.active );
    CHECK( safe_supply_activity( drink ) );
    drink.item_counter = 123; // elapsed native DECAYS_IN_AIR exposure
    CHECK( safe_supply_activity( drink ) );
    // An armed countdown must still be excluded, even on a food type.
    drink.countdown_point = calendar::turn + 1_minutes;
    CHECK_FALSE( safe_supply_activity( drink ) );
    item equipment( itype_id( "test_rock" ) );
    equipment.active = true;
    CHECK_FALSE( safe_supply_activity( equipment ) );
    equipment.active = false;
    CHECK( safe_supply_activity( equipment ) );
}

TEST_CASE( "immersion_native_workshop_recipe_conserves_components", "[immersion][npc][community]" )
{
    override_option autonomy( "IMM_NPC_AUTONOMY", "true" );
    override_option settlements( "IMM_DYNAMIC_SETTLEMENTS", "true" );
    clear_map();
    clear_avatar();
    map &here = get_map();
    avatar &u = get_avatar();
    const tripoint_bub_ms original_player = u.pos_bub();
    const time_point original_time = calendar::turn;
    set_time_to_day();
    const tripoint_bub_ms pos{ 60, 60, 0 };
    for( const tripoint_bub_ms &p : here.points_in_radius( pos, 3 ) ) {
        here.ter_set( p, ter_str_id( "t_floor" ) );
    }
    const tripoint_bub_ms bench = pos + point( 1, 0 );
    here.furn_set( bench, furn_str_id( "f_workbench" ) );
    here.build_map_cache( 0, true );
    u.setpos( here, pos + point( 3, 3 ) );
    auto actor = make_shared_fast<npc>();
    actor->normalize();
    actor->randomize( npc_class_id::NULL_ID() );
    actor->spawn_at_precise( here.get_abs( pos ) );
    overmap_buffer.insert_npc( actor );
    g->load_npcs();
    clear_character( *actor );
    actor->setpos( here, pos );
    const auto home = project_to<coords::omt>( here.get_abs( pos ) );
    std::ostringstream old_world;
    JsonOut old_json( old_world );
    overmap_buffer.serialize_immersion_world( old_json );
    // Register one remembered fixture, then require a real native completion
    // to advance its statistics. No fake completed action is injected.
    std::ostringstream fixture;
    JsonOut fixture_json( fixture );
    fixture_json.start_object();
    fixture_json.member( "version", 2 );
    for( const char *key : { "actors", "sites", "regions" } ) {
        fixture_json.member( key );
        fixture_json.start_array();
        fixture_json.end_array();
    }
    fixture_json.member( "settlements" );
    fixture_json.start_array();
    fixture_json.start_object();
    fixture_json.member( "position", home );
    fixture_json.member( "kind", 1 );
    fixture_json.member( "fixtures" );
    fixture_json.start_array();
    fixture_json.start_object();
    fixture_json.member( "tile", here.get_abs( bench ) );
    fixture_json.member( "furniture", "f_workbench" );
    fixture_json.member( "floor", "t_floor" );
    fixture_json.member( "kind", static_cast<int>( immersion_community::facility::workshop ) );
    fixture_json.member( "observed", calendar::turn );
    fixture_json.end_object();
    fixture_json.end_array();
    fixture_json.end_object();
    fixture_json.end_array();
    fixture_json.end_object();
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( fixture.str() ) );
    actor->set_value( immersion_life::community_key, project_to<coords::ms>( home ) );
    const faction_id id( "solo_workshop_native_" + std::to_string( actor->getID().get_value() ) );
    faction *created = g->faction_manager_ptr->add_new_faction( actor->get_name(), id,
                      faction_id( "no_faction" ) );
    CHECK( created != nullptr );
    if( created ) { actor->set_fac( id ); }
    actor->mission = NPC_MISSION_NULL;
    actor->set_attitude( NPCATT_NULL );
    actor->set_hunger( 0 );
    actor->set_thirst( 0 );
    actor->set_sleepiness( 0 );
    item pack( itype_id( "backpack" ) );
    pack.set_owner( *actor );
    actor->wear_item( pack, false );
    const recipe_id recipe( "bandages_makeshift" );
    const itype_id component( "sheet_cotton" );
    REQUIRE( recipe.is_valid() );
    REQUIRE( component.is_valid() );
    actor->learn_recipe( &*recipe );
    item material( component );
    material.set_owner( *actor );
    REQUIRE( actor->i_add( material, false, nullptr, nullptr, false, false ) );
    const auto count = [&]( const itype_id &type ) {
        int n = 0;
        for( const auto &loc : actor->all_items_loc() ) {
            if( loc && loc->typeId() == type ) {
                n += immersion_life::item_portions( *loc );
            }
        }
        return n;
    };
    REQUIRE( count( component ) == 1 );
    CHECK( count( recipe->result() ) == 0 );
    craft_command command( &*recipe, 1, false, &*actor, pos );
    const bool started = command.execute_automatic( 0, true );
    CHECK( started );
    if( started ) {
        CHECK( count( component ) == 0 );
        immersion_autonomy::begin( *actor, immersion_autonomy::goal::fabricate, 2 * 60 * 60 );
        actor->set_value( "imm_workshop_resource", static_cast<int>( immersion_life::need::medicine ) );
        immersion_autonomy::set_facility_claim( *actor, actor->pos_abs(), 600, here.get_abs( bench ) );
        immersion_autonomy::mark_activity( *actor );
        for( int second = 0; second < 600 && actor->activity; ++second ) {
            actor->set_moves( 100 );
            actor->activity.do_turn( *actor );
            calendar::turn += 1_seconds;
        }
        CHECK_FALSE( actor->activity );
        CHECK( count( recipe->result() ) > 0 );
        CHECK( count( component ) == 0 );
        const auto observed = overmap_buffer.immersion_facility_memory( *actor );
        REQUIRE( observed.size() == 1 );
        CHECK( observed.front().second.completed_uses == 1 );
    }
    clear_npcs();
    if( created ) { g->faction_manager_ptr->remove_faction( id ); }
    here.i_clear( pos );
    here.furn_set( bench, furn_str_id( "f_null" ) );
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( old_world.str() ) );
    u.setpos( here, original_player );
    calendar::turn = original_time;
}

// Direct native storage adapter regression: two hungry actors draw from one
// physical stockpile. Neither a simulated item count nor the score policy counts
// as a successful transfer here.
TEST_CASE( "immersion_native_shared_stock_two_consumers", "[immersion][npc][community]" )
{
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    clear_map();
    clear_avatar();
    map &here = get_map();
    avatar &u = get_avatar();
    const tripoint_bub_ms original_player = u.pos_bub();
    const time_point original_time = calendar::turn;
    set_time_to_day();
    const tripoint_bub_ms origin{ 60, 60, 0 };
    for( int x = -3; x <= 8; ++x ) {
        for( int y = -3; y <= 8; ++y ) {
            here.ter_set( origin + point( x, y ), ter_str_id( "t_floor" ) );
        }
    }
    here.build_map_cache( 0, true );
    u.setpos( here, origin + point( 8, 8 ) );
    const auto home = project_to<coords::omt>( here.get_abs( origin ) );
    const tripoint_bub_ms stock = origin + point( 0, 1 );
    const std::string tag = immersion_living_world::community_stockpile( home.x(), home.y(), home.z() );
    std::vector<shared_ptr_fast<npc>> actors;
    std::vector<faction_id> factions;
    for( int i = 1; i >= 0; --i ) {
        auto actor = make_shared_fast<npc>();
        actor->normalize();
        actor->randomize( npc_class_id::NULL_ID() );
        const auto position = origin + point( i, 0 );
        actor->spawn_at_precise( here.get_abs( position ) );
        overmap_buffer.insert_npc( actor );
        g->load_npcs();
        clear_character( *actor );
        actor->setpos( here, position );
        const faction_id id( "solo_immersion_stock_test_" + std::to_string( actor->getID().get_value() ) );
        faction *created = g->faction_manager_ptr->add_new_faction( actor->get_name(), id,
                           faction_id( "no_faction" ) );
        CHECK( created != nullptr );
        if( created ) {
            actor->set_fac( id );
            factions.push_back( id );
        }
        actor->mission = NPC_MISSION_SHELTER;
        actor->set_attitude( NPCATT_NULL );
        actor->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
        actor->set_hunger( 120 );
        actor->set_thirst( 0 );
        actor->set_sleepiness( 0 );
        actor->set_value( immersion_autonomy::home_key, project_to<coords::ms>( home ) );
        actor->set_value( immersion_life::community_key, project_to<coords::ms>( home ) );
        actor->set_value( immersion_living_world::stockpile_key, here.get_abs( stock ) );
        item pack( itype_id( "backpack" ) );
        pack.set_owner( *actor );
        actor->wear_item( pack, false );
        actors.push_back( actor );
    }
    // Solid food is commonly represented as individual items in this engine.
    // A default-constructed string_id can be empty rather than the null ID:
    // never instantiate it if no compatible test food was found.
    std::optional<itype_id> food_id;
    for( const char *candidate : { "crackers", "granola", "bread" } ) {
        const itype_id id( candidate );
        if( !id.is_valid() ) { continue; }
        item sample( id );
        if( immersion_life::matches( immersion_life::need::food, sample ) &&
            actors[0]->will_eat( sample ).success() && actors[1]->will_eat( sample ).success() &&
            actors[0]->can_take_that( sample ) && actors[1]->can_take_that( sample ) ) {
            food_id = id;
            break;
        }
    }
    CHECK( food_id.has_value() );
    if( food_id ) {
        item food( *food_id );
        CAPTURE( food_id->str() );
        CHECK( immersion_autonomy::safe_supply_activity( food ) );
        const bool stacked = food.count_by_charges();
        constexpr int initial = 20;
        food.set_owner( *actors.front() );
        food.set_var( immersion_living_world::stockpile_key, tag );
        if( stacked ) {
            food.charges = initial;
            here.add_item_or_charges( stock, food, false );
        } else {
            for( int i = 0; i < initial; ++i ) { here.add_item_or_charges( stock, food, false ); }
        }
        const auto on_ground = [&]( const tripoint_bub_ms &p ) {
            int count = 0;
            for( const item &it : here.i_at( p ) ) {
                if( it.typeId() == *food_id ) { count += immersion_life::item_portions( it ); }
            }
            return count;
        };
        const auto held = [&]( npc &actor ) {
            int count = 0;
            for( const item_location &loc : actor.all_items_loc() ) {
                if( loc && loc->typeId() == *food_id ) {
                    count += immersion_life::item_portions( *loc );
                    CHECK( loc->get_owner() == actor.get_fac_id() );
                }
            }
            return count;
        };
        CHECK( on_ground( stock ) == initial );
        CHECK_FALSE( here.is_outside( stock ) );
        CHECK( here.accessible_items( stock ) );
        for( const item &stored : here.i_at( stock ) ) {
            CHECK( immersion_autonomy::safe_supply_activity( stored ) );
            CHECK( stored.get_var( immersion_living_world::stockpile_key ) == tag );
            CHECK( stored.get_owner() == actors.front()->get_fac_id() );
        }
        for( const auto &actor : actors ) {
            CHECK( actor->sees( here, stock ) );
            CHECK( actor->immersion_safe() );
            CHECK( overmap_buffer.immersion_local_routines_allowed( *actor ) );
            CHECK( immersion_life::shortages( *actor ) == immersion_life::need::food );
            actor->set_value( "imm_stock_urgent", 1 );
            actor->set_moves( 100 );
            CHECK( actor->immersion_dispatch() );
            CHECK( immersion_autonomy::number( *actor, immersion_npc_brain::dispatch_key ) ==
                   static_cast<int>( immersion_npc_brain::dispatch_stage::logistics ) );
            CHECK( held( *actor ) == ( stacked ? 4 : 1 ) );
            CHECK( immersion_life::carried( *actor ).food == held( *actor ) );
        }
        const int withdrawn = stacked ? 4 : 1;
        int remaining = on_ground( stock );
        CHECK( remaining == initial - 2 * withdrawn );
        CHECK( remaining + held( *actors[0] ) + held( *actors[1] ) == initial );

        // The survivor now has a surplus and two physical destinations.
        // Prefer the designated kitchen even though the generic pile is saved.
        const tripoint_bub_ms pantry = origin + point( 1, 1 );
        std::ostringstream old_world;
        JsonOut old_json( old_world );
        overmap_buffer.serialize_immersion_world( old_json );
        std::ostringstream defined;
        JsonOut fixture( defined );
        fixture.start_object();
        fixture.member( "version", 2 );
        for( const char *key : { "actors", "sites", "regions" } ) {
            fixture.member( key );
            fixture.start_array();
            fixture.end_array();
        }
        fixture.member( "settlements" );
        fixture.start_array();
        fixture.start_object();
        fixture.member( "position", home );
        fixture.member( "kind", 1 );
        fixture.member( "storage_sites", std::vector<tripoint_abs_ms>{ here.get_abs( stock ),
                        here.get_abs( pantry ) } );
        fixture.member( "storage_kinds" );
        fixture.start_array();
        fixture.start_object();
        fixture.member( "tile", here.get_abs( pantry ) );
        fixture.member( "kind", static_cast<int>( immersion_community::storage_kind::food ) );
        fixture.end_object();
        fixture.end_array();
        fixture.end_object();
        fixture.end_array();
        fixture.end_object();
        overmap_buffer.deserialize_immersion_world( json_loader::from_string( defined.str() ) );
        npc &carrier = *actors.back();
        carrier.set_hunger( 0 );
        carrier.set_thirst( 0 );
        // A separate delivery phase needs a genuine surplus. For unstacked
        // food, seed three extra individual portions as explicit fixture inputs;
        // the accounting below includes them, not fictional previous withdrawals.
        int fixture_added = 0;
        if( !stacked ) {
            for( int i = 0; i < 3; ++i ) {
                item extra( *food_id );
                extra.set_owner( carrier );
                const int before = held( carrier );
                CHECK( static_cast<bool>( carrier.i_add( std::move( extra ), false,
                                        nullptr, nullptr, false, false ) ) );
                fixture_added += held( carrier ) - before;
            }
            CHECK( fixture_added == 3 );
        }
        CHECK( held( carrier ) == 4 );
        CHECK( immersion_life::carried( carrier ).food == 4 );
        carrier.set_value( "imm_stock_work_changed", 1 );
        carrier.set_moves( 100 );
        CHECK( carrier.immersion_dispatch() );
        CHECK( immersion_autonomy::number( carrier, immersion_npc_brain::dispatch_key ) ==
               static_cast<int>( immersion_npc_brain::dispatch_stage::logistics ) );
        const int delivered = on_ground( pantry );
        CHECK( delivered == ( stacked ? 2 : 1 ) );
        CHECK( held( carrier ) == 4 - delivered );
        CHECK( on_ground( stock ) == remaining );
        CHECK( remaining + delivered + held( *actors[0] ) +
               held( carrier ) == initial + fixture_added );
        // A real unowned source is removed only after successful inventory
        // insertion. An owned source cannot be acquired by the new adapter.
        const tripoint_bub_ms source_tile = origin + point( 2, 0 );
        item protected_food( *food_id );
        protected_food.set_owner( *actors[0] );
        item_location protected_source = here.add_item_or_charges_ret_loc( source_tile,
                                        protected_food, false );
        CHECK( protected_source );
        const int protected_count = on_ground( source_tile );
        const int held_before = held( carrier );
        CHECK_FALSE( immersion_life::collect_unowned( carrier, protected_source ) );
        CHECK( on_ground( source_tile ) == protected_count );
        CHECK( held( carrier ) == held_before );
        here.i_clear( source_tile );
        item unowned_food( *food_id );
        item_location unowned_source = here.add_item_or_charges_ret_loc( source_tile,
                                       unowned_food, false );
        CHECK( unowned_source );
        if( unowned_source ) {
            const int acquired = on_ground( source_tile );
            CHECK( immersion_life::collectable_unowned( *unowned_source ) );
            CHECK( immersion_life::collect_unowned( carrier, unowned_source ) );
            CHECK( on_ground( source_tile ) == 0 );
            CHECK( held( carrier ) == held_before + acquired );
        }
        here.i_clear( source_tile );
        here.i_clear( pantry );
        overmap_buffer.deserialize_immersion_world( json_loader::from_string( old_world.str() ) );
    }
    clear_npcs();
    for( const faction_id &id : factions ) {
        g->faction_manager_ptr->remove_faction( id );
    }
    here.i_clear( stock );
    u.setpos( here, original_player );
    calendar::turn = original_time;
}

// Exercise native body updates, turn processing and NPC dispatch with a
// real resident for a full in-game day. This is a local NPC scenario, not the entire
// game loop (weather, player actions and regional combat are not simulated).
TEST_CASE( "immersion_resident_day_body_and_dispatch", "[immersion][npc][simulation]" )
{
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    clear_map();
    clear_avatar();
    map &here = get_map();
    avatar &u = get_avatar();
    const time_point original_time = calendar::turn;
    const tripoint_bub_ms player_start = u.pos_bub();
    set_time_to_day();
    const tripoint_bub_ms origin{ 60, 60, 0 };
    for( int x = -5; x <= 8; ++x ) {
        for( int y = -5; y <= 8; ++y ) {
            here.ter_set( origin + point( x, y ), ter_str_id( "t_floor" ) );
        }
    }
    here.build_map_cache( 0, true );
    u.setpos( here, origin + point( 8, 8 ) );
    auto actor = make_shared_fast<npc>();
    actor->normalize();
    actor->randomize( npc_class_id::NULL_ID() );
    actor->spawn_at_precise( here.get_abs( origin ) );
    overmap_buffer.insert_npc( actor );
    g->load_npcs();
    clear_character( *actor );
    actor->setpos( here, origin );
    actor->mission = NPC_MISSION_SHELTER;
    actor->set_attitude( NPCATT_NULL );
    actor->set_fac( faction_id( "no_faction" ) );
    actor->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
    actor->set_hunger( 0 );
    actor->set_thirst( 0 );
    actor->set_sleepiness( 0 );
    actor->set_value( immersion_autonomy::home_key, actor->pos_abs() );
    std::set<tripoint_abs_ms> visited;
    for( int second = 0; second < 24 * 60 * 60 && !actor->is_dead_state(); ++second ) {
        actor->npc_update_body();
        actor->process_turn();
        // Native turn processing grants moves. Bound each actor's inner loop
        // just as a game turn must avoid an endless zero-cost action.
        for( int action = 0; action < 10 && actor->get_moves() > 0; ++action ) {
            const int before = actor->get_moves();
            actor->move();
            if( actor->get_moves() >= before ) { break; }
        }
        visited.insert( actor->pos_abs() );
        calendar::turn += 1_seconds;
        if( second == 6 * 60 * 60 - 1 ) {
            CHECK( visited.size() > 1 );
        }
    }
    CHECK_FALSE( actor->is_dead_state() );
    CHECK( visited.size() > 1 );
    CHECK( actor->mission == NPC_MISSION_SHELTER );
    clear_npcs();
    u.setpos( here, player_start );
    calendar::turn = original_time;
}

// A/B compares native dispatch of the same fork with added NPC systems
// disabled/enabled. It is not a separately compiled upstream binary.
TEST_CASE( "immersion_native_dispatch_ab", "[.][immersion_long_sim]" )
{
    const time_point original_time = calendar::turn;
    const auto previous_seed = rng_get_first_seed();
    std::array<std::size_t, 2> unique_tiles{};
    std::array<double, 2> elapsed{};
    for( int mode = 0; mode < 2; ++mode ) {
        const std::string enabled = mode ? "true" : "false";
        override_option autonomy( "IMM_NPC_AUTONOMY", enabled );
        override_option living( "IMM_LIVING_WORLD", enabled );
        override_option settlements( "IMM_DYNAMIC_SETTLEMENTS", enabled );
        override_option migration( "IMM_HORDE_MIGRATION", "false" );
        override_option siege( "IMM_LONG_SIEGE", "false" );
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
        here.build_map_cache( 0, true );
        u.setpos( here, origin + point( 8, 8 ) );
        auto actor = make_shared_fast<npc>();
        actor->normalize();
        rng_set_engine_seed( 12345 );
        actor->randomize( npc_class_id::NULL_ID() );
        actor->spawn_at_precise( here.get_abs( origin ) );
        overmap_buffer.insert_npc( actor );
        g->load_npcs();
        clear_character( *actor );
        actor->setpos( here, origin );
        actor->mission = NPC_MISSION_SHELTER;
        actor->set_attitude( NPCATT_NULL );
        actor->set_fac( faction_id( "no_faction" ) );
        actor->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
        actor->set_hunger( 0 );
        actor->set_thirst( 0 );
        actor->set_sleepiness( 0 );
        actor->set_value( immersion_autonomy::home_key, actor->pos_abs() );
        std::set<tripoint_abs_ms> visited;
        rng_set_engine_seed( 12345 );
        const auto start = std::chrono::steady_clock::now();
        for( int second = 0; second < 6 * 60 * 60 && !actor->is_dead_state(); ++second ) {
            actor->npc_update_body();
            actor->process_turn();
            for( int action = 0; action < 10 && actor->get_moves() > 0; ++action ) {
                const int before = actor->get_moves();
                actor->move();
                if( actor->get_moves() >= before ) { break; }
            }
            visited.insert( actor->pos_abs() );
            calendar::turn += 1_seconds;
        }
        unique_tiles[mode] = visited.size();
        elapsed[mode] = std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count();
        CHECK_FALSE( actor->is_dead_state() );
        CHECK( actor->mission == NPC_MISSION_SHELTER );
        clear_npcs();
        u.setpos( here, original_player );
    }
    calendar::turn = original_time;
    rng_set_engine_seed( previous_seed );
    WARN( "Native dispatch A/B (disabled/enabled) unique tiles: " << unique_tiles[0] << "/" <<
          unique_tiles[1] << "; wall seconds: " << elapsed[0] << "/" << elapsed[1] );
    CHECK( unique_tiles[1] > 1 );
}

// Opt-in expensive native simulator. Five real actors share a physical
// shelter and finite provisions for two continuous in-game days, with the
// actual NPC body, turn and move dispatch called every second. This is NOT
// an entire game loop and excludes unloaded combat/world map generation.
TEST_CASE( "immersion_five_resident_two_day_native_simulation", "[.][immersion_long_sim]" )
{
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    override_option living( "IMM_LIVING_WORLD", "true" );
    override_option settlements( "IMM_DYNAMIC_SETTLEMENTS", "true" );
    override_option migration( "IMM_HORDE_MIGRATION", "false" );
    override_option siege( "IMM_LONG_SIEGE", "false" );
    clear_map();
    clear_avatar();
    map &here = get_map();
    avatar &u = get_avatar();
    const tripoint_bub_ms original_player = u.pos_bub();
    const time_point original_time = calendar::turn;
    set_time_to_day();
    const tripoint_bub_ms origin{ 60, 60, 0 };
    const auto home = project_to<coords::omt>( here.get_abs( origin ) );
    const oter_id former_terrain = overmap_buffer.ter( home );
    const oter_id shelter_terrain( "house_01_north" );
    overmap_buffer.ter_set( home, shelter_terrain );
    std::ostringstream old_world;
    JsonOut old_json( old_world );
    overmap_buffer.serialize_immersion_world( old_json );
    for( int x = -5; x <= 8; ++x ) {
        for( int y = -5; y <= 8; ++y ) {
            here.ter_set( origin + point( x, y ), ter_str_id( "t_floor" ) );
        }
    }
    const auto chair = origin + point( 1, 2 );
    const auto stove = origin + point( 3, 2 );
    here.furn_set( chair, furn_str_id( "f_chair" ) );
    here.furn_set( stove, furn_str_id( "f_oven" ) );
    here.build_map_cache( 0, true );
    u.setpos( here, origin + point( 8, 8 ) );
    const tripoint_bub_ms stock = origin + point( 0, 2 );
    const std::string tag = immersion_living_world::community_stockpile( home.x(), home.y(), home.z() );
    std::vector<shared_ptr_fast<npc>> actors;
    std::vector<faction_id> factions;
    const char *classes[] = { "NC_EC_SS_COOK", "NC_EC_SS_MEDIC", "NC_EC_SS_SCOUT",
                              "NC_EC_SS_MECHANIC", "NC_EC_SS_TAILOR" };
    for( int i = 4; i >= 0; --i ) {
        const auto position = origin + point( i, 0 );
        auto actor = make_shared_fast<npc>();
        actor->normalize();
        const npc_class_id type( classes[i] );
        actor->randomize( type.is_valid() ? type : npc_class_id::NULL_ID() );
        actor->spawn_at_precise( here.get_abs( position ) );
        overmap_buffer.insert_npc( actor );
        g->load_npcs();
        clear_character( *actor );
        actor->setpos( here, position );
        const faction_id id( "solo_immersion_long_test_" + std::to_string( actor->getID().get_value() ) );
        faction *created = g->faction_manager_ptr->add_new_faction( actor->get_name(), id,
                           faction_id( "no_faction" ) );
        CHECK( created != nullptr );
        if( created ) {
            actor->set_fac( id );
            factions.push_back( id );
        }
        actor->mission = NPC_MISSION_NULL;
        actor->set_attitude( NPCATT_NULL );
        actor->set_hunger( i % 2 == 0 ? 50 : 100 );
        actor->set_thirst( i % 2 == 0 ? 80 : 20 );
        actor->set_sleepiness( 0 );
        actor->set_value( immersion_autonomy::home_key, project_to<coords::ms>( home ) );
        actor->set_value( immersion_life::community_key, project_to<coords::ms>( home ) );
        actor->set_value( immersion_living_world::stockpile_key, here.get_abs( stock ) );
        item pack( itype_id( "backpack" ) );
        pack.set_owner( *actor );
        actor->wear_item( pack, false );
        actors.push_back( actor );
    }
    const auto &owner = *actors.front();
    // Deliberately finite real supplies: not regenerated when the group is hungry.
    for( int i = 0; i < 12; ++i ) {
        item food( itype_id( "crackers" ) );
        food.set_owner( owner );
        food.set_var( immersion_living_world::stockpile_key, tag );
        here.add_item_or_charges( stock, food, false );
        item water( itype_id( "water_clean" ), calendar::turn, 2 );
        item bottle( itype_id( "bottle_plastic" ) );
        if( bottle.put_in( water, pocket_type::CONTAINER ).success() ) {
            bottle.set_owner( owner );
            bottle.set_var( immersion_living_world::stockpile_key, tag );
            here.add_item_or_charges( stock, bottle, false );
        }
    }
    // Exercise the actual loaded-region census, not a fabricated job board.
    // The current region may not be first in the native round-robin.
    for( int attempt = 0; attempt < 32; ++attempt ) {
        overmap_buffer.advance_immersion_world( calendar::turn, u.pos_abs_omt() );
        if( overmap_buffer.immersion_community_view( *actors.front() ) ) { break; }
    }
    const auto *initial_board = overmap_buffer.immersion_community_view( *actors.front() );
    CHECK( initial_board != nullptr );
    if( initial_board ) { CHECK( initial_board->residents == 5 ); }
    const auto first_memory = overmap_buffer.immersion_facility_memory( *actors.front() );
    CHECK( std::any_of( first_memory.begin(), first_memory.end(), [&]( const auto &entry ) {
        return entry.first == here.get_abs( stove ) &&
               entry.second.kind == immersion_community::facility::kitchen && !entry.second.missing;
    } ) );
    // Destroy a real fixture and ask the normal bounded census to update.
    here.furn_set( chair, furn_str_id( "f_null" ) );
    overmap_buffer.immersion_note_community_change( home );
    bool missing_observed = false;
    std::map<int, std::set<tripoint_abs_ms>> visited;
    int collisions = 0, died = 0;
    const auto begin = std::chrono::steady_clock::now();
    for( int second = 0; second < 48 * 60 * 60; ++second ) {
        if( second % ( 5 * 60 ) == 0 ) {
            overmap_buffer.advance_immersion_world( calendar::turn, u.pos_abs_omt() );
            const auto memory = overmap_buffer.immersion_facility_memory( *actors.front() );
            missing_observed |= std::any_of( memory.begin(), memory.end(), [&]( const auto &entry ) {
                return entry.first == here.get_abs( chair ) && entry.second.missing;
            } );
        }
        std::set<tripoint_abs_ms> occupied;
        for( const auto &actor : actors ) {
            if( actor->is_dead_state() || !actor->is_active() ) { continue; }
            actor->npc_update_body();
            actor->process_turn();
            for( int action = 0; action < 10 && actor->get_moves() > 0; ++action ) {
                const int before = actor->get_moves();
                actor->move();
                if( actor->get_moves() >= before ) { break; }
            }
            if( !actor->is_dead_state() ) {
                visited[actor->getID().get_value()].insert( actor->pos_abs() );
                if( !occupied.insert( actor->pos_abs() ).second ) { ++collisions; }
            }
        }
        calendar::turn += 1_seconds;
    }
    int movers = 0;
    for( const auto &actor : actors ) {
        if( visited[actor->getID().get_value()].size() > 1 ) { ++movers; }
        if( actor->is_dead_state() ) { ++died; }
    }
    INFO( "Two-day native dispatch wall seconds: " <<
          std::chrono::duration<double>( std::chrono::steady_clock::now() - begin ).count() );
    INFO( "Survivors dead following finite-provision scenario: " << died );
    CHECK( movers == 5 );
    CHECK( missing_observed );
    CHECK( collisions == 0 );
    // A shortage may be fatal. Survival is an observed outcome, not faked by
    // replenishing the group or resetting hunger to make the test pass.
    clear_npcs();
    for( const faction_id &id : factions ) {
        g->faction_manager_ptr->remove_faction( id );
    }
    here.i_clear( stock );
    here.furn_set( chair, furn_str_id( "f_null" ) );
    here.furn_set( stove, furn_str_id( "f_null" ) );
    overmap_buffer.ter_set( home, former_terrain );
    overmap_buffer.deserialize_immersion_world( json_loader::from_string( old_world.str() ) );
    u.setpos( here, original_player );
    calendar::turn = original_time;
}

// Layout definitions only reorder native slots; malformed edits cannot replace them.
TEST_CASE( "immersion_ui_studio_layout_schema", "[immersion][ui_studio]" )
{
    using namespace immersion_studio;
    std::string error;
    for( const auto &menu : menus() ) {
        layout custom = defaults( menu );
        custom.order = components( menu );
        std::reverse( custom.order.begin(), custom.order.end() );
        custom.numbers["width"] = 90;
        custom.colors["accent"] = 0x454545;
        auto parsed = parse( serialize( custom ), error );
        REQUIRE( parsed );
        CHECK( parsed->order == custom.order );
        for( int i = 0; i < static_cast<int>( custom.order.size() ); ++i ) {
            CHECK( parsed->column( parsed->at( i ) ) == i );
        }
    }
    CHECK_FALSE( parse( R"({"version":1,"menu":"inventory","toolbar":["DROP"]})", error ) );
    CHECK_FALSE( parse( R"({"version":1,"menu":"inventory","background":"#FFFFFF"})", error ) );
    CHECK_FALSE( parse( R"({"version":1,"menu":"inventory","action":"DROP"})", error ) );
}

// Radio activity evidence is bounded, recent and consumed once, without replay.
TEST_CASE( "immersion_life_event_evidence", "[immersion][survivor_network]" )
{
    using namespace immersion_life;
    std::vector<event> events;
    REQUIRE( remember( events, { event_kind::visited, 100, 2, -3, 0 } ) );
    CHECK_FALSE( remember( events, { event_kind::visited, 101, 2, -3, 0 } ) );
    REQUIRE( remember( events, { event_kind::scavenged, 120, 2, -3, 0 } ) );
    REQUIRE( remember( events, { event_kind::danger, 130, 4, -2, 0 } ) );
    REQUIRE( next_report( events, 140 ) == 2 );
    events[2].reported = true;
    auto loaded = decode( encode( events ) );
    REQUIRE( loaded.size() == 3 );
    CHECK( loaded[2].reported );
    CHECK( loaded[0].y == -3 );
    CHECK( next_report( loaded, 140 ) == 1 );
    CHECK( next_report( loaded, 130 + lifetime ) == -1 );
    CHECK( next_report( loaded, 90 ) == -1 );
    CHECK( decode( "99 100 0 0 0 0" ).empty() );
    for( int i = 0; i < 10; ++i ) {
        remember( loaded, { event_kind::returned, 200 + i, i, 0, 0 } );
    }
    CHECK( loaded.size() == capacity );
}

TEST_CASE( "immersion_life_resource_ambitions", "[immersion][autonomy]" )
{
    using namespace immersion_life;
    CHECK( supply_need( 0, 0, 0 ) == need::food );
    CHECK( supply_need( 2, 0, 0 ) == need::medicine );
    CHECK( supply_need( 2, 1, 0 ) == need::tools );
    CHECK( supply_need( 2, 1, 1 ) == need::none );
    CHECK( preferred_site( need::food, "s_grocery_1" ) );
    CHECK_FALSE( preferred_site( need::food, "s_pharm" ) );
    CHECK( preferred_site( need::medicine, "s_pharm_1" ) );
    CHECK( preferred_site( need::tools, "s_hardware" ) );
    CHECK( choose_ambition( false, true, false, false, false ) == ambition::scholar );
    CHECK( choose_ambition( false, false, false, true, false ) == ambition::explorer );
    CHECK( ambition_task( ambition::keeper ) == immersion_autonomy::goal::storage );
    CHECK( ambition_task( ambition::maker ) == immersion_autonomy::goal::repair );
}

// Role and site integration must not make protected custom facilities
// eligible for abstract scavenging or replace the native need priority.
TEST_CASE( "immersion_connected_professions_and_locations", "[immersion][integration]" )
{
    using namespace immersion_life;
    CHECK( profession_for( "NC_EC_SS_MEDIC" ) == immersion_life::profession::medic );
    CHECK( profession_for( "NC_EC_SS_MECHANIC" ) == immersion_life::profession::mechanic );
    CHECK( profession_for( "NC_EC_SS_ELECTRICIAN" ) == immersion_life::profession::electrician );
    CHECK( profession_for( "NC_EC_SS_CARPENTER" ) == immersion_life::profession::carpenter );
    CHECK( profession_for( "NC_EC_SS_SCOUT" ) == immersion_life::profession::scout );
    CHECK( profession_for( "NC_EC_SS_FARMER" ) == immersion_life::profession::farmer );
    CHECK( profession_for( "NC_EC_SS_COOK" ) == immersion_life::profession::cook );
    CHECK( profession_for( "NC_EC_SS_TAILOR" ) == immersion_life::profession::tailor );
    CHECK( profession_for( "missing" ) == immersion_life::profession::general );
    CHECK( professional_task( immersion_life::profession::mechanic ) == immersion_autonomy::goal::repair );
    CHECK( professional_task( immersion_life::profession::cook ) == immersion_autonomy::goal::meal );
    CHECK( professional_task( immersion_life::profession::general ) == immersion_autonomy::goal::none );
    CHECK( preferred_job( immersion_life::profession::mechanic, "ACT_VEHICLE_REPAIR" ) );
    CHECK_FALSE( preferred_job( immersion_life::profession::mechanic, "ACT_VEHICLE_DECONSTRUCTION" ) );
    CHECK( preferred_job( immersion_life::profession::farmer, "ACT_MULTIPLE_FARM" ) );
    CHECK( preferred_job( immersion_life::profession::carpenter, "ACT_MULTIPLE_CONSTRUCTION" ) );
    CHECK( resource_need( { 1, 8, 5, 5, 2 }, immersion_life::profession::medic ) == need::food );
    CHECK( resource_need( { 2, 2, 1, 3, 2 }, immersion_life::profession::medic ) == need::medicine );
    CHECK( resource_need( { 2, 1, 1, 1, 2 }, immersion_life::profession::mechanic ) == need::materials );
    CHECK( resource_need( { 2, 1, 1, 1, 2 }, immersion_life::profession::general ) == need::none );
    CHECK_FALSE( surplus( { 2, 3, 2, 3 }, need::food ) );
    CHECK_FALSE( surplus( { 2, 3, 2, 3 }, need::medicine ) );
    CHECK_FALSE( surplus( { 2, 3, 2, 3 }, need::tools ) );
    CHECK( surplus( { 3, 4, 3, 4 }, need::materials ) );
    CHECK( material( "rag" ) );
    CHECK_FALSE( material( "ec_lp_composite_stock" ) );
    CHECK( prototype( "ec_lp_service_tool" ) );
    CHECK( custom_visit( "ec_bi_cottage" ) );
    CHECK( custom_visit( "ec_scp_abandoned_work_camp" ) );
    CHECK_FALSE( custom_visit( "ec_bi_cottage_roof" ) );
    CHECK_FALSE( custom_visit( "ec_lp_blacksite_0_0_g" ) );
    CHECK_FALSE( custom_visit( "ec_ss_relief" ) );
    CHECK( specialist_home( "ec_ss_relief" ) );
    CHECK_FALSE( specialist_home( "ec_ss_relief_roof" ) );
    CHECK( classify_site( "ec_lp_blacksite_0_0_g" ) == site_kind::research );
    CHECK( classify_site( "ec_vc_medical_v1_0_0_z0" ) == site_kind::medical );
    CHECK( classify_site( "ec_aq_shipyard_0_0_0" ) == site_kind::industrial );
    CHECK( preferred_site( need::materials, "ec_scp_abandoned_work_camp" ) );
}

TEST_CASE( "immersion_connected_radio_observations", "[immersion][integration]" )
{
    using namespace immersion_life;
    std::vector<event> events;
    CHECK( remember( events, { request_event( need::materials ), 100, 2, 3, 0 } ) );
    CHECK_FALSE( remember( events, { request_event( need::materials ), 101, 2, 3, 0 } ) );
    CHECK( remember( events, { event_kind::stored, 102, 3, 4, 0 } ) );
    CHECK( remember( events, { event_kind::supplies_shared, 103, 3, 4, 0 } ) );
    CHECK( remember( events, { event_kind::vehicle_seen, 104, 3, 5, 0 } ) );
    const auto decoded = decode( encode( events ) );
    REQUIRE( decoded.size() == 4 );
    CHECK( decoded[0].kind == event_kind::request_materials );
    CHECK( decoded[3].kind == event_kind::vehicle_seen );
    CHECK( next_report( decoded, 105 ) == 2 );
    CHECK( next_report( decoded, 104 + lifetime ) == -1 );
}

TEST_CASE( "immersion_reliability_policy", "[immersion][autonomy]" )
{
    using namespace immersion_autonomy;
    using namespace immersion_life;
    CHECK( personal_task_allowed( goal::explore, true, false ) );
    CHECK( personal_task_allowed( goal::water, true, false ) );
    CHECK_FALSE( personal_task_allowed( goal::study, true, false ) );
    CHECK( personal_task_allowed( goal::explore, false, true ) );
    CHECK( personal_task_allowed( goal::study, false, true ) );
    CHECK( independent_attitude( true, true ) );
    CHECK_FALSE( independent_attitude( true, false ) );
    CHECK( excursion_allowed( false, true, 8, 12 ) );
    CHECK_FALSE( excursion_allowed( false, true, 9, 12 ) );
    CHECK_FALSE( excursion_allowed( false, true, 4, 22 ) );
    CHECK( social_due( 3600, 0, 0, 3600 ) );
    CHECK_FALSE( social_due( 3600, 0, 3500, 3600 ) );
    CHECK( resource_need( { 5, 3, 3, 3, 0 }, immersion_life::profession::general, 0, 100 ) == need::water );
    CHECK( resource_need( { 0, 3, 3, 3, 2 }, immersion_life::profession::general, 100, 0 ) == need::food );
    CHECK( preferred_site( need::water, "s_grocery" ) );
    CHECK( relocation_allowed( need::water, 43200, 86400, false, true, true ) );
    CHECK_FALSE( relocation_allowed( need::water, 43200, 86400, true, true, true ) );
    CHECK_FALSE( relocation_allowed( need::food, 43199, 86400, false, true, true ) );
    std::vector<event> events;
    CHECK( remember( events, { request_event( need::water ), 100, 2, 3, 0 } ) );
    REQUIRE( decode( encode( events ) ).size() == 1 );
    CHECK( decode( encode( events ) ).front().kind == event_kind::request_water );
}

// Native fixture: two loaded neutral shelter residents may socialize while the
// avatar sleeps. No real world or save is modified by this regression.
TEST_CASE( "immersion_social_pair_independent_of_player_sleep", "[immersion][npc]" )
{
    override_option enabled( "IMM_NPC_AUTONOMY", "true" );
    clear_map();
    map &here = get_map();
    avatar &u = get_avatar();
    const tripoint_bub_ms old_player = u.pos_bub();
    const time_point old_time = calendar::turn;
    const tripoint_bub_ms a_pos{ 60, 60, 0 };
    const tripoint_bub_ms b_pos{ 61, 60, 0 };
    u.setpos( here, { 65, 65, 0 } );
    for( int dx = -3; dx <= 4; ++dx ) {
        for( int dy = -3; dy <= 3; ++dy ) {
            here.ter_set( a_pos + point( dx, dy ), ter_str_id( "t_floor" ) );
        }
    }
    here.build_map_cache( 0, true );
    const auto create = [&]( const tripoint_bub_ms &p ) {
        shared_ptr_fast<npc> actor = make_shared_fast<npc>();
        actor->normalize();
        actor->randomize( npc_class_id::NULL_ID() );
        actor->spawn_at_precise( here.get_abs( p ) );
        overmap_buffer.insert_npc( actor );
        g->load_npcs();
        clear_character( *actor );
        actor->setpos( here, p );
        actor->set_attitude( NPCATT_NULL );
        actor->mission = NPC_MISSION_SHELTER;
        actor->set_fac( faction_id( "no_faction" ) );
        actor->toggle_trait( trait_id( "NPC_STARTING_NPC" ) );
        actor->set_hunger( 0 );
        actor->set_thirst( 0 );
        actor->set_sleepiness( 0 );
        actor->set_value( immersion_autonomy::home_key, actor->pos_abs() );
        return actor;
    };
    // Create the offset actor first because clear_character moves to (60,60).
    auto b = create( b_pos );
    auto a = create( a_pos );
    set_time_to_day();
    u.add_effect( efftype_id( "sleep" ), 30_minutes );
    REQUIRE( u.in_sleep_state() );
    REQUIRE( a->is_active() );
    REQUIRE( b->is_active() );
    a->immersion_socialize();
    CHECK( a->maybe_get_value( "imm_humanity_last_chat" ) != nullptr );
    CHECK( b->maybe_get_value( "imm_humanity_last_chat" ) != nullptr );
    monster &threat = spawn_test_monster( "mon_zombie", a_pos + point( 0, 2 ), false );
    threat.anger = 100;
    threat.morale = 100;
    here.build_map_cache( 0, true );
    CHECK( threat.attitude_to( *a ) == Creature::Attitude::HOSTILE );
    CHECK( a->sees( here, threat ) );
    a->regen_ai_cache();
    CHECK_FALSE( a->immersion_safe() );
    const int elapsed = immersion_autonomy::now();
    a->set_value( "imm_humanity_last_chat", elapsed - 2 * 60 * 60 );
    b->set_value( "imm_humanity_last_chat", elapsed - 2 * 60 * 60 );
    CHECK_FALSE( a->immersion_socialize() );
    CHECK( immersion_autonomy::number( *a, "imm_humanity_last_chat" ) == elapsed - 2 * 60 * 60 );
    u.remove_effect( efftype_id( "sleep" ) );
    clear_npcs();
    clear_creatures();
    u.setpos( here, old_player );
    set_time( old_time );
}

TEST_CASE( "immersion_shared_stockpile_scope", "[immersion]" )
{
    using namespace immersion_living_world;
    const std::string home = community_stockpile( 12, -4, 0 );
    CHECK( shared_stock_access( home, home ) );
    CHECK_FALSE( shared_stock_access( home, community_stockpile( 12, -4, 1 ) ) );
    CHECK_FALSE( shared_stock_access( home, "" ) );
    CHECK_FALSE( shared_stock_access( "17", home ) );
    CHECK( immersion_autonomy::personal_task_allowed( immersion_autonomy::goal::storage, false, true ) );
    CHECK( immersion_autonomy::personal_task_allowed( immersion_autonomy::goal::study, false, true ) );
    CHECK( immersion_life::resource_need( { 0, 3, 1, 1, 0 },
           immersion_life::profession::general, 150, 120 ) == immersion_life::need::water );
}

TEST_CASE( "immersion_radio_critical_evidence_and_semantic_cooldowns", "[immersion][radio]" )
{
    namespace life = immersion_life;
    namespace radio = immersion_survivor_radio;
    std::vector<life::event> events;
    REQUIRE( life::remember( events, { life::event_kind::siege_near, 10, 4, 5, 0 } ) );
    for( int i = 0; i < 10; ++i ) {
        life::remember( events, { life::event_kind::stored, 20 + i, 20 + i, 5, 0 } );
    }
    REQUIRE( life::next_report( events, 40 ) >= 0 );
    CHECK( events[life::next_report( events, 40 )].kind == life::event_kind::siege_near );
    REQUIRE( life::remember( events, { life::event_kind::evacuated, 41, 4, 5, 0 } ) );
    const auto restored = life::decode( life::encode( events ) );
    REQUIRE( life::next_report( restored, 42 ) >= 0 );
    CHECK( restored[life::next_report( restored, 42 )].kind == life::event_kind::evacuated );
    CHECK( life::next_report( restored, 41 + life::lifetime ) == -1 );
    CHECK( life::urgent_report( life::event_kind::danger ) );
    CHECK( life::urgent_report( life::event_kind::evacuated ) );
    CHECK_FALSE( life::urgent_report( life::event_kind::stored ) );
    CHECK( life::report_delay( life::event_kind::danger ) == 3600 );
    CHECK( life::report_delay( life::event_kind::request_food ) == 7200 );
    CHECK( life::report_delay( life::event_kind::visited ) == 14400 );

    CHECK( radio::in_contact_range( 60, 2 ) );
    CHECK( radio::in_contact_range( 180, 2 ) );
    CHECK_FALSE( radio::in_contact_range( 181, 0 ) );
    CHECK_FALSE( radio::in_contact_range( 19, -3 ) );
    radio::recent_reports recent;
    const auto key = radio::location_key( "landmark", 4, 5, 0 );
    radio::record( recent, key, 100 );
    CHECK_FALSE( radio::urgent_ready( recent, 100 + radio::urgent_spacing - 1 ) );
    CHECK( radio::urgent_ready( recent, 100 + radio::urgent_spacing ) );
    CHECK_FALSE( radio::available( recent, key, 100 + 24 * 60 * 60 ) );
    CHECK( radio::available( recent, key, 100 + 48 * 60 * 60 ) );
    CHECK( radio::already_covered( recent, key, 99 ) );
    CHECK_FALSE( radio::already_covered( recent, key, 101 ) );
    CHECK( radio::dispatchable_population( 20, 8, true ) == 8 );
    CHECK( radio::dispatchable_population( 20, 8, false ) == 8 );
    CHECK( radio::dispatchable_population( 0, 8, true ) == 0 );
}

TEST_CASE( "immersion_radio_cooldown_save_roundtrip", "[immersion][radio]" )
{
    overmapbuffer state;
    state.deserialize_immersion_world( json_loader::from_string(
        R"({"version":2,"actors":[],"sites":[],"regions":[],"settlements":[],"radio_recent":[{"key":"landmark:4:5:0","when":100}]})" ) );
    std::ostringstream out;
    JsonOut json( out );
    state.serialize_immersion_world( json );
    CHECK( out.str().find( "landmark:4:5:0" ) != std::string::npos );
    overmapbuffer restored;
    restored.deserialize_immersion_world( json_loader::from_string( out.str() ) );
    std::ostringstream saved;
    JsonOut json2( saved );
    restored.serialize_immersion_world( json2 );
    CHECK( saved.str() == out.str() );
}

TEST_CASE( "immersion_connected_reliability_2_policy", "[immersion][integration]" )
{
    namespace life = immersion_life;
    namespace radio = immersion_survivor_radio;
    using life::need;
    using life::event_kind;
    CHECK( life::portions( true, 50 ) == 50 );
    CHECK( life::portions( true, -2 ) == 0 );
    CHECK( life::portions( false, 0 ) == 1 );
    CHECK( life::community_shortage( { 20, 5, 5, 5, 1 }, 5 ) == need::water );
    CHECK( life::community_objective( need::medicine, need::water, { 3, 0, 1, 1, 2 }, 0, 0 ) == need::water );
    CHECK( life::community_objective( need::food, need::water, { 0, 0, 1, 1, 2 }, 150, 0 ) == need::food );
    CHECK( life::relocation_allowed( need::water, 48 * 3600, 86400, true, true, true ) );
    CHECK( life::report_delay( event_kind::evacuated ) == 0 );
    CHECK( life::priority( event_kind::request_water ) >= 4 );
    CHECK( radio::personal_key( "event:17:1:1:0", 1 ) != radio::personal_key( "event:17:1:1:0", 2 ) );
    CHECK_FALSE( radio::already_covered( { { "future", 2000 } }, "future", 1000, 1000 ) );
    std::vector<life::event> events;
    for( int i = 0; i < 8; ++i ) {
        CHECK( life::remember( events, { event_kind::siege_near, 100 + i, i, 0, 0 } ) );
    }
    CHECK( life::remember( events, { event_kind::request_water, 109, 0, 0, 0 } ) );
    CHECK( life::decode( life::encode( events ) ).size() == 9 );
    CHECK( radio::dispatchable_population( 100, 50, false ) == 50 );
}

TEST_CASE( "immersion_artifact_profile_evolution", "[immersion][artifact]" )
{
    namespace art = immersion_artifact;
    for( unsigned seed = 1; seed <= 1024; ++seed ) {
        const auto a = art::generate( seed, 1 );
        const auto b = art::generate( seed, 2 );
        const auto c = art::generate( seed, 3 );
        CHECK( a.female == b.female );
        CHECK( b.female == c.female );
        CHECK( a.drop_roll == c.drop_roll );
        CHECK( a.quality <= b.quality );
        CHECK( b.quality <= c.quality );
        CHECK( c.positive_count > b.positive_count );
        for( unsigned i = 0; i < static_cast<unsigned>( art::trait::count ); ++i ) {
            CHECK( a.powers[i] <= b.powers[i] );
            CHECK( b.powers[i] <= c.powers[i] );
        }
        CHECK( art::generate( seed, 3 ).powers == c.powers );
    }
    CHECK( art::drops( 1, 5 ) );
    CHECK_FALSE( art::drops( 1, 6 ) );
    CHECK( art::drops( 2, 12 ) );
    CHECK_FALSE( art::drops( 2, 13 ) );
    CHECK( art::drops( 3, 25 ) );
    CHECK_FALSE( art::drops( 3, 26 ) );
    const immersion_life::event sighting{ immersion_life::event_kind::artifact_seen, 100, 5, 6, 0 };
    const auto restored = immersion_life::decode( immersion_life::encode( { sighting } ) );
    REQUIRE( restored.size() == 1 );
    CHECK( restored.front().kind == immersion_life::event_kind::artifact_seen );
    CHECK( immersion_life::priority( sighting.kind ) == immersion_life::priority( immersion_life::event_kind::danger ) );
}

TEST_CASE( "immersion_artifact_native_relic_save_and_evolution", "[.][immersion_enabled][artifact]" )
{
    clear_map();
    const mtype_id first( "mon_ec_artifact_zombie" );
    const mtype_id second( "mon_ec_strange_zombie" );
    const mtype_id third( "mon_ec_bizarre_zombie" );
    REQUIRE( first.is_valid() );
    REQUIRE( second.is_valid() );
    REQUIRE( third.is_valid() );
    monster original( first );
    original.initialize_artifact();
    REQUIRE( original.artifact_seed > 0 );
    REQUIRE( original.artifact_relic );
    CHECK( original.artifact_relic->is_relic() );
    const int seed = original.artifact_seed;
    const bool female = original.artifact_female();
    const int roll = original.artifact_profile.drop_roll;
    original.set_hp( original.get_hp_max() / 2 );

    std::ostringstream out;
    JsonOut json( out );
    original.serialize( json );
    monster restored;
    restored.deserialize( json_loader::from_string( out.str() ) );
    REQUIRE( restored.artifact_relic );
    CHECK( restored.artifact_seed == seed );
    CHECK( restored.artifact_female() == female );
    CHECK( restored.artifact_profile.powers == original.artifact_profile.powers );
    CHECK( restored.artifact_relic->is_same_relic( *original.artifact_relic ) );
    CHECK( restored.get_hp() == original.get_hp() );

    restored.poly( second );
    REQUIRE( restored.artifact_relic );
    CHECK( restored.artifact_stage() == 2 );
    CHECK( restored.artifact_seed == seed );
    CHECK( restored.artifact_female() == female );
    CHECK( restored.artifact_profile.drop_roll == roll );
    restored.poly( third );
    REQUIRE( restored.artifact_relic );
    CHECK( restored.artifact_stage() == 3 );
    CHECK( restored.artifact_seed == seed );
    CHECK( restored.artifact_profile.drop_roll == roll );

    restored.artifact_spent = true;
    restored.artifact_relic.reset();
    restored.initialize_artifact();
    CHECK_FALSE( restored.artifact_relic );
    CHECK( restored.artifact_power( immersion_artifact::trait::speed ) == 0 );
    CHECK( restored.artifact_female() == female );
    monster ordinary( mtype_id( "mon_zombie" ) );
    ordinary.initialize_artifact();
    CHECK( ordinary.artifact_seed == 0 );
    CHECK_FALSE( ordinary.artifact_relic );
}

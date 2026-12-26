#include <array>
#include <string>

#include "avatar.h"
#include "calendar.h"
#include "cata_variant.h"
#include "cata_catch.h"
#include "coordinates.h"
#include "map.h"
#include "game_inventory.h"
#include "item_pocket.h"
#include "map_selector.h"
#include "pocket_type.h"
#include "map_helpers.h"
#include "player_helpers.h"
#include "player_activity.h"
#include "mapgen_functions.h"
#include "mapgendata.h"
#include "mongroup.h"
#include "options.h"
#include "overmapbuffer.h"
#include "type_id.h"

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

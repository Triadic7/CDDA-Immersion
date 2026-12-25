#include <array>
#include <string>

#include "avatar.h"
#include "calendar.h"
#include "cata_variant.h"
#include "cata_catch.h"
#include "coordinates.h"
#include "map.h"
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

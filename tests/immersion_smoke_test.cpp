#include "avatar.h"
#include "calendar.h"
#include "cata_catch.h"
#include "coordinates.h"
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

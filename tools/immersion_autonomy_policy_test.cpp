// Standalone regression: g++ -std=c++17 -Wall -Wextra -Werror this file.
#include "../src/immersion_autonomy_policy.h"
#include <cassert>
#include <set>

int main()
{
    using namespace immersion_autonomy;
    for( int mask = 0; mask < 64; ++mask ) {
        const auto tasks = priorities( mask & 1, mask & 2, mask & 4,
                                       mask & 8, mask & 16, mask & 32 );
        const std::set<goal> unique( tasks.begin(), tasks.end() );
        assert( unique.size() == 10 );
        for( int i = static_cast<int>( goal::storage ); i <= static_cast<int>( goal::explore ); ++i ) {
            assert( unique.count( static_cast<goal>( i ) ) == 1 );
        }
    }
    assert( priorities( true, false, false, false, false, false ).front() == goal::storage );
    assert( priorities( false, true, false, false, false, false ).front() == goal::study );
    assert( priorities( false, false, false, false, false, true )[2] == goal::explore );
    for( int mask = 0; mask < 32; ++mask ) {
        const bool identity = mask & 1, known = mask & 2, enabled = mask & 4;
        const bool enrolled = mask & 8, living = mask & 16;
        assert( local_eligible( identity, known, enabled, enrolled, living ) ==
                ( identity && ( enabled || ( !known && enrolled && living ) ) ) );
    }
    assert( task_safe( true, true, true, false, false, 99, 79, false ) );
    assert( !task_safe( false, true, true, false, false, 0, 0, false ) );
    assert( !task_safe( true, false, true, false, false, 0, 0, false ) );
    assert( !task_safe( true, true, false, false, false, 0, 0, false ) );
    assert( !task_safe( true, true, true, true, false, 0, 0, false ) );
    assert( !task_safe( true, true, true, false, true, 0, 0, false ) );
    assert( !task_safe( true, true, true, false, false, 100, 0, false ) );
    assert( !task_safe( true, true, true, false, false, 0, 80, false ) );
    assert( !task_safe( true, true, true, false, false, 0, 0, true ) );
    assert( !valid_goal( -1 ) && valid_goal( 0 ) && !valid_goal( 99 ) );
    assert( !due( 99, 100 ) && due( 100, 100 ) && expired( 100, 100 ) );
    assert( task_cooldown( goal::rest ) < task_cooldown( goal::repair ) );
    assert( task_cooldown( goal::explore ) < task_cooldown( goal::meal ) );
    assert( retry_seconds > travel_seconds && successful_pause > retry_seconds );
}

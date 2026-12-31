#include "immersion_humanity_policy.h"
#include <cassert>
#include <set>
int main() {
    using namespace immersion_humanity;
    std::set<int> habits;
    for( int id = 1; id < 1000; id++ ) {
        assert( habit_for( id, 0 ) == habit_for( id, 0 ) );
        assert( static_cast<int>( habit_for( id, 0 ) ) < 4 );
        assert( static_cast<int>( habit_for( id, 1 ) ) >= 4 );
        habits.insert( static_cast<int>( habit_for( id, 0 ) ) );
        habits.insert( static_cast<int>( habit_for( id, 1 ) ) );
    }
    assert( habits.size() == 9 );
    ledger a, b;
    assert( remember( a, 7, 100, event_kind::chat, 2, 60 ) );
    assert( !remember( a, 7, 159, event_kind::chat, 2, 60 ) );
    assert( remember( a, 7, 160, event_kind::chat, 2, 60 ) );
    assert( b.empty() );
    for( int i = 0; i < 8; i++ ) {
        assert( remember( a, 7, 200 + i, event_kind::treatment, 70, 0 ) );
    }
    assert( a.front().affinity == 100 );
    assert( a.front().memories.size() == 4 );
    assert( remember( a, 7, 300, event_kind::shared_food, 4, 0 ) );
    for( int i = 8; i < 100; i++ ) {
        remember( a, i, 500 + i, event_kind::chat, 1, 0 );
    }
    assert( a.size() == max_contacts );
    assert( find( a, 7 ) );
    assert( encode( decode( encode( a ) ) ) == encode( a ) );
    assert( decode( "" ).empty() );
    assert( decode( std::string( 8193, 'x' ) ).empty() );
    auto old = decode( "12 999 14\n12 3 1\n-1 0 0\n13 -999 14\n" );
    assert( old.size() == 2 );
    assert( old.front().affinity == 100 && old.back().affinity == -100 );
    assert( !remember( a, -1, 0, event_kind::chat, 1, 0 ) );
    return 0;
}

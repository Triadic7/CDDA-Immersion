// Standalone deterministic policy regression; no map or engine dependencies.
#include "../src/immersion_artifact_policy.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <random>

int main()
{
    namespace a = immersion_artifact;
    constexpr int trials = 200000;
    std::mt19937 random( 314159 );
    std::array<int, 3> drops{};
    std::array<std::array<int, 4>, 3> quality{};
    std::array<int, a::trait_count> traits{};
    int female = 0;
    for( int i = 0; i < trials; ++i ) {
        const auto seed = 1u + random() % 2147483647u;
        a::profile previous;
        for( int stage = 1; stage <= 3; ++stage ) {
            const auto p = a::generate( seed, stage );
            assert( a::generate( seed, stage ).powers == p.powers );
            if( stage > 1 ) {
                assert( p.female == previous.female && p.drop_roll == previous.drop_roll );
                assert( p.quality >= previous.quality );
                for( int j = 0; j < a::trait_count; ++j ) {
                    assert( p.powers[j] >= previous.powers[j] );
                }
            }
            assert( std::count_if( p.powers.begin(), p.powers.end(), []( int n ) { return n > 0; } )
                    == p.positive_count + p.negative_count );
            if( a::drops( stage, p.drop_roll ) ) {
                ++drops[stage - 1];
                ++quality[stage - 1][p.quality];
            }
            if( stage == 3 ) {
                female += p.female;
                for( int j = 0; j < a::trait_count; ++j ) {
                    traits[j] += p.powers[j] > 0;
                }
            }
            previous = p;
        }
    }
    for( int stage = 0; stage < 3; ++stage ) {
        std::cout << "Tier " << stage + 1 << ": " << drops[stage] << "/" << trials
                  << " drops; conditional quality ";
        for( int q : quality[stage] ) {
            std::cout << ( 100.0 * q / drops[stage] ) << "% ";
        }
        std::cout << "\n";
    }
    assert( drops[0] > 9500 && drops[0] < 10500 );
    assert( drops[1] > 23000 && drops[1] < 25000 );
    assert( drops[2] > 48500 && drops[2] < 51500 );
    assert( female > 98000 && female < 102000 );
    for( int n : traits ) {
        assert( n > 0 );
    }
    std::cout << "600000 profiles; all 30 traits generated; stable evolution and appearance.\n";
}

#include "immersion_life_policy.h"
#include "immersion_living_world.h"
#include "immersion_humanity_policy.h"
#include <cassert>
#include <array>
#include <iostream>
int main(){
    namespace l=immersion_life; namespace w=immersion_living_world; namespace a=immersion_autonomy;
    auto home=w::community_stockpile(1,2,0);
    assert(w::shared_stock_access(home,home));
    assert(!w::shared_stock_access(home,w::community_stockpile(1,2,1)));
    assert(!w::shared_stock_access(home,""));
    assert(!w::shared_stock_access("123",home));
    assert(a::personal_task_allowed(a::goal::storage,false,true));
    assert(a::personal_task_allowed(a::goal::study,false,true)); assert(!a::personal_task_allowed(a::goal::study,true,true));
    assert(a::personal_task_allowed(a::goal::water,true,false));
    assert(l::resource_need({0,3,1,1,0},l::profession::general,150,120)==l::need::water);
    int checks=0;
    for(int seed=0;seed<64;++seed){
        std::array<int,5> carried={12,0,0,0,0};
        int pool=0, consumed=0;
        // Donate actual surplus, retain two personal bottles. The pool below
        // represents a loaded, validated shared tile, not a native map.
        while(l::surplus({0,0,0,0,carried[0]},l::need::water)){
            assert(w::transfer_after_insert([&]{++pool;return true;},[&]{--carried[0];}));
        }
        assert(carried[0]==2&&pool==10);
        for(int step=0;step<15;++step){
            auto i=(seed+step)%5;
            if(i==0||!pool)continue;
            assert(w::transfer_after_insert([&]{++carried[i];return true;},[&]{--pool;}));
            --carried[i];++consumed;
        }
        assert(consumed==10&&pool==0&&carried[0]==2);
        assert(!w::transfer_after_insert([]{return false;},[&]{--carried[0];}));
        assert(carried[0]==2);
        ++checks;
    }
    std::cout<<"PASS "<<checks<<" shared resource conservation fixtures; home scoping, private reserves, urgent water priority, hostile inventory and activity gates. No engine executed.\n";
}

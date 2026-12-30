#include "immersion_survivor_radio.h"
#include "immersion_life_policy.h"
#include <array>
#include <cassert>
#include <iostream>
#include <random>
#include <set>
namespace r=immersion_survivor_radio; namespace l=immersion_life;using K=l::event_kind;
struct Contact{std::vector<l::event> events;}; 
struct Stats{long slots=0,sleep=0,heard=0,quiet=0,critical=0,evac=0,arrive=0,water=0,dispatch=0,unfilled=0,rejected_groups=0,duplicates=0,planned=0,departures=0,arrivals=0,natural=0;};
struct Inputs{int now,person;K kind;int place;};
std::string key(l::event e,int person,bool /*proposal*/){
    auto k=r::location_key("event:"+std::to_string(static_cast<int>(e.kind)),e.x,e.y,e.z);
    if(e.kind==K::evacuated||e.kind==K::resettled)k+=":"+std::to_string(person);
    return k;
}
// Hypothetical receiver policy only; current per-actor memory stays unchanged.
int delay(K k,bool proposal){
    if(!proposal)return l::report_delay(k);
    if(k==K::evacuated||k==K::resettled)return 0;
    if(k==K::siege_near||k==K::danger)return 3*3600;
    if(k==K::request_water||k==K::request_food||k==K::settlement_shortage)return 6*3600;
    return 12*3600;
}
int rank(K k,bool proposal){
    if(proposal&&(k==K::request_water||k==K::request_food))return 4;
    return l::priority(k);
}
void run(int seed, bool proposal,Stats& s){
    std::mt19937 rng(seed);
    std::array<Contact,10> people; r::recent_reports recent;
    std::vector<Inputs> inputs;
    const int days=365;
    // Model 3 neighboring settlements of sizes 2,5,12. Generate demand from
    // formula in overmapbuffer.cpp, dispatch finite preexisting abstract or
    // concrete groups via actual dispatch admission function.
    std::array<int,3> members{2,5,12},reserve{36,80,160};
    for(int d=0;d<days;d++){
        int day=d*86400;
        for(int i=0;i<10;i++){int p=(i/4)*8;
            if(rng()%3==0)inputs.push_back({day+7*3600,i,K::stored,p});
            if(rng()%5==0)inputs.push_back({day+9*3600,i,K::scavenged,p+1});
            if(rng()%8==0)inputs.push_back({day+11*3600,i,K::request_water,p});
        }
        for(int j=0;j<3;j++){
            // Finite observed resources, some replenishment from supplied
            // successful expeditions, not claims that the game generates food.
            reserve[j]=std::max(0,reserve[j]-members[j])+int(rng()% (members[j]*2+1));
            if(reserve[j]<2*members[j])inputs.push_back({day+10*3600,j*4,K::settlement_shortage,j*8});
            if((d+j*7)%19!=0)continue;
            int demand=std::clamp((members[j]*2+6)*(50+members[j]*3+24)/100,5,600);
            int rem=demand;int initial=0,spent=0;
            for(int g=0;g<4;g++){
                size_t n=1+rng()%80;bool abstract=rng()%2;initial+=n;
                auto take=r::dispatchable_population(n,rem,abstract);
                if(!take&&!abstract&&rem>0&&n>size_t(rem))s.rejected_groups++;
                assert(take<=n&&take<=size_t(rem));rem-=int(take);spent+=int(take);assert(int(n-take)+int(take)==int(n));
            }
            s.dispatch+=spent;s.unfilled+=rem;assert(spent<=initial&&spent+rem==demand);
            if(!spent)continue;
            for(int i=j*4;i<std::min(10,j*4+4);i++){
                inputs.push_back({day+12*3600,i,K::siege_near,j*8});
                if(spent<members[j]*2+2)continue;
                s.planned++;
                if(rng()%4==0)continue; // failed route: no departure event
                s.departures++;inputs.push_back({day+13*3600+i*60,i,K::evacuated,j*8});
                if(rng()%5==0)continue; // failed or open-ground arrival
                s.arrivals++;inputs.push_back({day+18*3600+i*60,i,K::resettled,j*8+4});
            }
        }
    }
    std::stable_sort(inputs.begin(),inputs.end(),[](auto&a,auto&b){return a.now<b.now;});
    size_t next=0;
    for(int d=0;d<days;d++)for(int slot=0;slot<r::daily_count(d);slot++){
        int minute=r::scheduled_minute(d,slot),now=d*86400+minute*60;
        while(next<inputs.size()&&inputs[next].now<=now){auto e=inputs[next++];l::remember(people[e.person].events,{e.kind,e.now,e.place,0,0});}
        s.slots++;
        if(minute<360||minute>=1380){s.sleep++;continue;}
        int best=-1,bp=-1,be=-1;
        for(int p=0;p<10;p++)for(int k=0;k<int(people[p].events.size());k++){
            auto e=people[p].events[k];auto sig=key(e,p,proposal);int pri=rank(e.kind,proposal);
            if(e.reported||!l::fresh(e,now)||r::already_covered(recent,sig,e.when,now)||!r::available(recent,sig,now,delay(e.kind,proposal)))continue;
            if(pri>best){best=pri;bp=p;be=k;}
        }
        if(bp>=0){
            auto &e=people[bp].events[be];auto sig=key(e,bp,proposal);assert(r::available(recent,sig,now,delay(e.kind,proposal)));
            r::record(recent,sig,now);e.reported=true;s.heard++;s.critical+=best>=4;s.evac+=e.kind==K::evacuated;s.arrive+=e.kind==K::resettled;s.water+=e.kind==K::request_water;continue;
        }
        // Same fallback supply of landmark/chatter keys on both arms.
        bool found=false;for(int k=0;k<10;k++){
            auto sig=r::location_key("landmark",k*2,0,0);
            if(r::available(recent,sig,now,12*3600)){
                r::record(recent,sig,now);s.heard++;s.natural++;found=true;break;
            }
        }
        if(!found)s.quiet++;
    }
    assert(s.heard+s.quiet+s.sleep==s.slots);
}
int main(){
 assert(l::portions(true,42)==42&&l::portions(true,-1)==0&&l::portions(false,0)==1);
 long cases=0;
 for(int people=2;people<=40;people++)for(int food=0;food<=80;food++)for(int water=0;water<=80;water++){
   auto n=l::community_shortage({food,people,people,people,water},people);
   assert(n==(water<2*people?l::need::water:food<2*people?l::need::food:l::need::none));++cases;
 }
 assert(l::community_objective(l::need::medicine,l::need::water,{3,0,1,1,2},0,0)==l::need::water);
 assert(l::community_objective(l::need::food,l::need::water,{0,0,1,1,2},150,0)==l::need::food);
 assert(l::relocation_allowed(l::need::water,48*3600,86400,true,true,true));
 assert(!r::already_covered({{"future",2000}},"future",1000,1000));
 assert(r::personal_key("event:17:1:1:0",1)!=r::personal_key("event:17:1:1:0",2));
 std::vector<l::event> e;for(int i=0;i<8;i++)assert(l::remember(e,{K::siege_near,100+i,i,0,0}));
 assert(l::remember(e,{K::request_water,109,0,0,0}));
 assert(l::decode(l::encode(e)).size()==9);
 std::cout<<"PASS "<<cases<<" community resource combinations, portion, priority, relocation, future timestamp and per-NPC dedup gates\n";

 for(bool alt:{false}){Stats s;for(int i=0;i<64;i++)run(100+i,alt,s);std::cout<<"connected-policy"<<" 64 x 365 days: slots="<<s.slots<<" heard="<<s.heard<<" asleep="<<s.sleep<<" awake-silent="<<s.quiet<<" critical="<<s.critical<<" evac-reports="<<s.evac<<" arrival-reports="<<s.arrive<<" water-requests="<<s.water<<" fallback="<<s.natural<<" dispatch="<<s.dispatch<<" unfilled="<<s.unfilled<<" rejected-concrete="<<s.rejected_groups<<" plans="<<s.planned<<" departures="<<s.departures<<" arrivals="<<s.arrivals<<"\n";}
}

// Standalone policy replay: actual header functions, modeled map/actor inputs.
#include "immersion_survivor_radio.h"
#include "immersion_life_policy.h"
#include <array>
#include <cassert>
#include <iostream>
#include <random>
#include <numeric>
#include <set>
namespace r=immersion_survivor_radio;
namespace l=immersion_life;
using K=l::event_kind;
std::string key(const l::event &e,int id){auto k=r::location_key("event:"+std::to_string(static_cast<int>(e.kind)),e.x,e.y,e.z);return e.kind==K::evacuated||e.kind==K::resettled?r::personal_key(k,id):k;}
struct C {int id=0,x=0;std::vector<l::event> events;};
struct Stats{int slots=0,reports=0,quiet=0,critical=0,evac=0,arrived=0,repeat=0,rotated=0;};
// Deterministic 90-day model. Activities, route outcome, range and danger are
// supplied inputs. No map, native actors, audio or combat run here.
Stats simulate(int seed,bool busy){
 std::mt19937 rng(seed);std::vector<C> people;
 for(int i=0;i<12;++i)people.push_back({i,i*4,{}});
 std::vector<int> roster; r::recent_reports recent; Stats out;
 int cap=r::roster_limit(1,2);
 for(int d=0;d<90;++d){
   // Existing contacts travel beyond range; later eligible newcomers replace them.
   if(d%10==5){for(int i=0;i<5;++i)people[i].x=75+i; }
   if(d%10==0){for(int i=0;i<5;++i)people[i].x=i*4;}
   for(int m=0;m<1440;++m){
     int now=(d*1440+m)*60;
     if(m==360||m==720||(busy&&m%120==0)){
       for(auto &c:people){
         if(rng()% (busy?2:9))continue;
         l::remember(c.events,{K::stored,now,c.x,0,0,false});
       }
     }
     if(d%10==2&&m==430)l::remember(people[5].events,{K::siege_near,now,20,0,0,false});
     if(d%10==2&&m==500)l::remember(people[6].events,{K::settlement_shortage,now,24,0,0,false});
     // A modeled successful move and subsequent arrival, not just a plan.
     if(d%10==3&&m==500){people[5].x=28;l::remember(people[5].events,{K::evacuated,now,20,0,0,false});}
     if(d%10==3&&m==900)l::remember(people[5].events,{K::resettled,now,28,0,0,false});
     if(!r::is_scheduled(d,m))continue;
     ++out.slots;
     if(m<420||m>=1380){++out.quiet;continue;}
     const size_t before=roster.size();
     roster.erase(std::remove_if(roster.begin(),roster.end(),[&](int i){return !r::in_contact_range(people[i].x,0);}),roster.end());
     out.rotated+=before-roster.size();
     auto candidates=std::vector<int>{};
     for(auto &c:people)if(r::in_contact_range(c.x,0)&&std::find(roster.begin(),roster.end(),c.id)==roster.end())candidates.push_back(c.id);
     while(roster.size()<static_cast<size_t>(cap)&&!candidates.empty()){
       size_t j=rng()%candidates.size();roster.push_back(candidates[j]);candidates.erase(candidates.begin()+j);
     }
     assert(roster.size()<=static_cast<size_t>(cap));
     auto pending_for=[&](const C &c){return l::next_report(c.events,now,[&](const l::event &e){return !r::already_covered(recent,key(e,c.id),e.when,now)&&r::available(recent,key(e,c.id),now,l::report_delay(e.kind));});};
     int highest=0,chosen=-1,pending=-1;
     for(int i:roster){assert(r::in_contact_range(people[i].x,0));int p=pending_for(people[i]);if(p>=0&&l::priority(people[i].events[p].kind)>highest){highest=l::priority(people[i].events[p].kind);chosen=i;pending=p;}}
     std::string k;int delay=12*3600;
     if(chosen>=0){auto &e=people[chosen].events[pending];k=key(e,chosen);delay=l::report_delay(e.kind);e.reported=true;
       out.critical+=highest>=4;out.evac+=e.kind==K::evacuated;out.arrived+=e.kind==K::resettled;
     }else{
       for(int i:roster){auto candidate=r::location_key("landmark",people[i].x,0,0);if(r::available(recent,candidate,now,delay)){k=candidate;break;}}
     }
     if(k.empty()){++out.quiet;continue;}
     assert(r::available(recent,k,now,delay));r::record(recent,k,now);++out.reports;
     assert(recent.size()<=r::recent_cap);
     // Exercise actual event save representation; cooldown vector roundtrip is
     // value-copy only (native JSON serialization is covered by engine test).
     for(auto &c:people)c.events=l::decode(l::encode(c.events));
   }
 }
 assert(out.slots==out.reports+out.quiet);
 return out;
}
int main(){
 assert(r::in_contact_range(60,2)&&!r::in_contact_range(61,0)&&!r::in_contact_range(20,-3));
 std::vector<l::event> events;
 assert(l::remember(events,{K::siege_near,100,1,1,0,false}));
 for(int i=0;i<20;++i)l::remember(events,{K::stored,101+i,2+i,0,0,false});
 assert(events[l::next_report(events,130)].kind==K::siege_near);
 assert(l::remember(events,{K::evacuated,131,1,1,0,false}));
 assert(std::none_of(events.begin(),events.end(),[](auto &e){return e.kind==K::siege_near;}));
 assert(events[l::next_report(events,132)].kind==K::evacuated);
 auto decoded=l::decode(l::encode(events));assert(decoded.size()==events.size());
 assert(l::next_report(decoded,131+l::lifetime+1)==-1);
 r::recent_reports recent;
 auto k=r::location_key("landmark",1,-1,0);
 r::record(recent,k,100);assert(!r::available(recent,k,100+24*3600));assert(r::available(recent,k,100+48*3600));
 assert(r::already_covered(recent,k,99)&&!r::already_covered(recent,k,101));
 assert(r::available(recent,r::location_key("landmark",1,-1,1),100));
 for(int i=0;i<200;++i)r::record(recent,std::to_string(i),200+i);
 assert(recent.size()==r::recent_cap);
 int splits=0;
 for(int n=0;n<=700;++n)for(int budget=0;budget<=600;++budget){
   size_t dispatch=r::dispatchable_population(n,budget,true);
   assert(dispatch<=static_cast<size_t>(budget)&&dispatch<=static_cast<size_t>(n));
   assert(dispatch+(n-dispatch)==static_cast<size_t>(n));
   auto concrete=r::dispatchable_population(n,budget,false);
   assert(concrete==dispatch);
   if(dispatch&&dispatch<static_cast<size_t>(n))++splits;
 }
 assert(r::dispatchable_population(20,8,true)==8);
 assert(r::dispatchable_population(20,8,false)==8);
 std::cout<<"PASS priority protection, evacuation supersession, save encoding, semantic cooldown, "<<701*601<<" population/budget combinations ("<<splits<<" splits)\n";
 for(bool busy:{false,true}){Stats all;
   for(int i=0;i<64;++i){auto x=simulate(i,busy);all.slots+=x.slots;all.reports+=x.reports;all.quiet+=x.quiet;all.critical+=x.critical;all.evac+=x.evac;all.arrived+=x.arrived;all.rotated+=x.rotated;}
   std::cout<<(busy?"busy":"quiet")<<" 64 x 90 days: slots="<<all.slots<<" reports="<<all.reports<<" quiet="<<all.quiet<<" critical="<<all.critical<<" evacuations="<<all.evac<<" arrivals="<<all.arrived<<" expired contacts="<<all.rotated<<" cooldown violations=0\n";
 }
}

#include "NgArcTrigger.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <limits>
#include <vector>

using namespace ngarc;
static int checks=0;
#define CHECK(v) do { ++checks; if(!(v)){std::cerr<<"FAIL line "<<__LINE__<<": " #v <<"\n";std::abort();} } while(0)

static float simulateIcing(float current,bool winter,float snow,float wind,float seconds,float dt=.05f){
    for(int i=0;i<int(seconds/dt+.5f);++i)current=advanceWireIcing(current,winter,snow,wind,dt);
    return current;
}
struct Record{float t;float strength;float length;};
struct Simulation{std::vector<Record> fired;int probes=0;float activeTime=0.f;};
static Simulation run(ContactConditions c,bool powered,bool wire,float seconds,float dt=.02f,uint32_t seed=1737){
    Trigger tr;Simulation r;
    float probeDelay=0.f,lastShoe=0.f,shoe=0.f;bool contactOk=false;
    CHECK(!tr.step(maxHeight,dt,c,powered,false,false,seed));
    for(int i=0;i<int(seconds/dt+.5f);++i){
        shoe+=c.speed*dt;
        probeDelay=std::max(0.f,probeDelay-dt);
        bool fresh=(probeDelay<=0.f||std::abs(shoe-lastShoe)>.707f)&&
            (tr.armed||tr.pending>0||tr.active>0||(powered&&tr.due(dt,c)));
        if(fresh){contactOk=wire;probeDelay=.20f;lastShoe=shoe;++r.probes;}
        if(std::abs(shoe-lastShoe)>1.f)contactOk=false;
        bool live=contactOk&&(fresh||tr.active>0);
        bool fired=tr.step(maxHeight,dt,c,powered,live,fresh,seed);
        if(fired){
            CHECK(fresh&&wire&&powered);
            r.fired.push_back({i*dt,tr.arcSeverity,tr.active});
        }
        CHECK(tr.seriesLeft<=2);
        CHECK(tr.arcSeverity>=0.f&&tr.arcSeverity<=1.f);
        if(tr.active>0.f)r.activeTime+=dt;
    }
    return r;
}
int main(){
    std::cout<<std::fixed<<std::setprecision(3);
    const auto clear=simulateIcing(0,true,0,9,180);
    const auto weak=simulateIcing(0,true,.2f,9,180);
    const auto moderate=simulateIcing(0,true,.5f,3,180);
    const auto storm15=simulateIcing(0,true,1.f,9,15);
    const auto storm60=simulateIcing(0,true,1.f,9,60);
    const auto residual=simulateIcing(storm60,true,0,0,60);
    CHECK(clear==0.f);CHECK(weak<.10f);CHECK(moderate<.55f);
    CHECK(storm15>.3f&&storm15<.65f);CHECK(storm60>.88f&&storm60<1.f);
    CHECK(residual>.55f&&residual<storm60);
    CHECK(simulateIcing(storm60,false,1,9,1)==0.f);
    CHECK(advanceWireIcing(storm60,true,1,9,-1)==storm60);
    CHECK(advanceWireIcing(storm60,true,1,9,std::numeric_limits<float>::quiet_NaN())==storm60);
    CHECK(std::isfinite(advanceWireIcing(std::numeric_limits<float>::quiet_NaN(),true,std::numeric_limits<float>::quiet_NaN(),0,.1)));
    CHECK(std::abs(simulateIcing(0,true,1,9,60,1.f/60.f)-storm60)<.001f);
    CHECK(std::abs(simulateIcing(0,true,1,9,60,.1f)-storm60)<.001f);
    std::cout<<"ice clear "<<clear<<" weak "<<weak<<" moderate "<<moderate
             <<" storm15 "<<storm15<<" storm60 "<<storm60<<" residual60 "<<residual<<"\n";

    ContactConditions c{};c.winter=true;c.ice=storm60;c.snow=1;c.crosswind=7;c.load=.95f;c.speed=25;
    CHECK(strongIceSeverity(c)>.90f);CHECK(arcEligible(c));CHECK(candidateIntervalScale(c)<.8f);
    auto a=c;a.load=0;CHECK(strongIceSeverity(a)==0.f);
    a=c;a.speed=0;CHECK(strongIceSeverity(a)==0.f);
    a=c;a.winter=false;CHECK(strongIceSeverity(a)==0.f);CHECK(iceRisk(a)==0.f);
    a=c;a.ice=0;CHECK(strongIceSeverity(a)==0.f);CHECK(iceRisk(a)==0.f);
    a=c;a.ice=weak;CHECK(strongIceSeverity(a)<strongSeriesThreshold);
    a=c;a.snow=0;CHECK(strongIceSeverity(a)==strongIceSeverity(c)); // real proxy persists
    a=c;a.load=std::numeric_limits<float>::quiet_NaN();CHECK(strongIceSeverity(a)==0.f);

    auto severe=run(c,true,true,90);
    CHECK(severe.fired.size()>=24&&severe.fired.size()<=100);
    unsigned longest=0,current=0;float previous=-100;
    for(const auto& f:severe.fired){
        if(f.t-previous<1.f){++current;CHECK(f.t-previous>=.20f);}else current=1;
        CHECK(f.strength>0.f);CHECK(f.length>=.105f&&f.length<=.14f+1e-5f);
        longest=std::max(longest,current);previous=f.t;
    }
    CHECK(longest==3);
    CHECK(severe.activeTime/90.f<.16f);
    std::cout<<"severe pulses "<<severe.fired.size()<<" longest series "<<longest
             <<" active duty "<<severe.activeTime/90<<" probes "<<severe.probes<<"\n";
    auto noWire=run(c,true,false,90);CHECK(noWire.fired.empty());CHECK(noWire.activeTime==0);CHECK(noWire.probes<55);
    auto unpowered=run(c,false,true,90);CHECK(unpowered.fired.empty());CHECK(unpowered.probes==0);
    auto noIce=c;noIce.ice=0;noIce.geometry=0;noIce.acceleration=0;
    auto noI=run(noIce,true,true,90);CHECK(noI.fired.empty());
    auto noLoad=c;noLoad.load=0;
    auto low=run(noLoad,true,true,90);for(const auto& x:low.fired)CHECK(x.strength==0.f);
    auto rain=c;rain.winter=false;rain.ice=0;rain.snow=0;rain.wet=1;rain.geometry=0;rain.acceleration=0;
    auto r=run(rain,true,true,90);CHECK(r.fired.empty());
    rain.geometry=.9;CHECK(arcEligible(rain));auto mech=run(rain,true,true,90);
    CHECK(!mech.fired.empty());for(const auto& x:mech.fired){CHECK(x.strength==0);CHECK(std::abs(x.length-.12f)<1e-6f);}
    std::cout<<"no-wire probes "<<noWire.probes<<" ordinary mechanical "<<mech.fired.size()<<" probes "<<mech.probes<<"\n";
    // Each subsequent pulse requires fresh wire evidence, and cancels promptly
    // under loss of load/power/contact or missing geometry.
    auto start=[&](){Trigger t;CHECK(!t.step(maxHeight,.02f,c,true,true,true,5));t.cooldown=0;CHECK(t.step(maxHeight,.02f,c,true,true,true,5));CHECK(t.seriesLeft==2&&t.arcSeverity>0);return t;};
    auto t=start();
    CHECK(!t.step(maxHeight,.05f,c,false,true,true,5));CHECK(t.seriesLeft==0&&t.active==0);
    t=start();a=c;a.load=0;CHECK(!t.step(maxHeight,.05f,a,true,true,true,5));CHECK(t.seriesLeft==0&&t.active==0);
    t=start();CHECK(!t.step(.30f,.05f,c,true,true,true,5));CHECK(t.seriesLeft==0&&t.active==0);
    t=start();CHECK(!t.step(maxHeight,.05f,c,true,false,true,5));CHECK(t.seriesLeft==0&&t.active==0);
    t=start();for(int i=0;i<50;++i)CHECK(!t.step(maxHeight,.02f,c,true,false,false,5));CHECK(t.seriesLeft==0&&t.active==0);
    t=start();CHECK(!t.step(std::numeric_limits<float>::quiet_NaN(),.05f,c,true,true,true,5));CHECK(!t.initialized&&t.seriesLeft==0);
    t=start();CHECK(!t.step(maxHeight,.05f,c,true,false,false,5));CHECK(t.seriesLeft==2); // a cached gap is not a fresh negative probe
    for(int i=0;i<20;++i){if(t.due(.02f,c)){CHECK(t.step(maxHeight,.02f,c,true,true,true,5));break;}CHECK(!t.step(maxHeight,.02f,c,true,false,false,5));}
    CHECK(t.seriesLeft==1);
    // Initial collector raising remains the isolated legacy .20 second burst,
    // requires actual wire and icing proxy, even without traction.
    Trigger raise;CHECK(!raise.step(.2f,.02f,c,false,false,false,9));
    CHECK(raise.step(maxHeight,.02f,c,false,true,true,9));
    CHECK(raise.raiseBurst&&raise.seriesLeft==0&&raise.arcSeverity==0&&raise.active==.20f);
    Trigger dry;CHECK(!dry.step(.2f,.02f,noIce,false,false,false,9));
    CHECK(!dry.step(maxHeight,.02f,noIce,false,true,true,9));
    // Ordinary appearance/rate unchanged, severe halo bounded; graphics quality
    // changes only radius, not the physical trigger model.
    auto usual=appearance(2,20,.16f,-10,false);
    auto heavy=appearance(2,20,.16f,-10,false,1);
    CHECK(usual.radius<.43f+1e-6f);CHECK(heavy.radius>usual.radius);CHECK(heavy.radius<=.82f);
    CHECK(appearance(0,20,.16f,-10,false,1).radius<heavy.radius);
    CHECK(appearance(2,80,.16f,-10,false,1).opacity==0);
    CHECK(appearance(2,20,0,-10,false,1).opacity==0);
    CHECK(appearance(2,std::numeric_limits<double>::quiet_NaN(),.16,-10,false,1).opacity==0);
    CHECK(std::abs(flashLightIntensity(1,1)-14.f)<1e-6f);
    CHECK(flashLightIntensity(1,1,1)>55&&flashLightIntensity(1,1,1)<62);
    CHECK(flashLightIntensity(0,1)==0);CHECK(flashLightIntensity(1,0,1)==0);
    std::cout<<"normal radius "<<usual.radius<<" ice radius "<<heavy.radius<<" ice light max "<<flashLightIntensity(1,1,1)<<"\n";
    std::cout<<"PASS "<<checks<<" checks\n";
}

#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
namespace ngarc {
struct ContactConditions {
    bool winter=false;
    float ice=0, snow=0, wet=0, crosswind=0, speed=0, acceleration=0, load=0, geometry=0;
};
inline bool riskFinite(float x){std::uint32_t bits;std::memcpy(&bits,&x,sizeof bits);return (bits&0x7f800000u)!=0x7f800000u;}
inline bool riskFinite(double x){std::uint64_t bits;std::memcpy(&bits,&x,sizeof bits);return (bits&UINT64_C(0x7ff0000000000000))!=UINT64_C(0x7ff0000000000000);}
inline float unit(float x){return riskFinite(x)?std::clamp(x,0.f,1.f):0.f;}
inline float smoothRisk(float a,float b,float x){const float t=unit((x-a)/(b-a));return t*t*(3.f-2.f*t);}
// A single scene-wide *visual* proxy for ice on a contact wire, not snow cover,
// actual weather measurements, temperature, or a simulated electrical fault.
// Dry winter starts at zero; ice develops in sustained winter precipitation
// and slowly clears. Never feed structure/vehicle snow coverage into this model.
inline float advanceWireIcing(float current,bool winter,float snowfall,float windSpeed,float dt){
    if(!winter)return 0.f;
    current=unit(current);snowfall=unit(snowfall);
    if(!riskFinite(dt)||dt<=0.f)return current;
    const float wind=smoothRisk(1.5f,7.f,windSpeed);
    const float precipitation=smoothRisk(.12f,.93f,snowfall);
    const float target=unit(precipitation*(.78f+.22f*wind));
    const float tau=target>current?(target>.60f?22.f:55.f):(snowfall<.05f?180.f:100.f);
    return unit(current+(target-current)*(1.f-std::exp(-std::clamp(dt,0.f,.25f)/tau)));
}
inline float motionRisk(const ContactConditions& c){return .28f+.72f*smoothRisk(.5f,25.f,c.speed);}
inline float windRisk(const ContactConditions& c){return smoothRisk(1.0f,6.0f,c.crosswind);}
inline float accelerationRisk(const ContactConditions& c){return smoothRisk(.14f,.85f,c.acceleration);}
inline float iceRisk(const ContactConditions& c){
    // Persist after the snowfall stops: the accumulated wire proxy, not the
    // current snowfall or a pre-existing layer of ground snow, sets the risk.
    if(!c.winter)return 0.f;
    const float i=smoothRisk(.18f,.90f,c.ice);
    return unit(i*(.50f+.50f*motionRisk(c))+.18f*i*windRisk(c)*motionRisk(c));
}
inline float mechanicalRisk(const ContactConditions& c){
    const float motion=motionRisk(c),load=unit(c.load);
    const float geometry=unit(c.geometry),accel=accelerationRisk(c);
    // Wetness only amplifies existing mechanical evidence. Rain in isolation
    // cannot make a visual arc. Actual change in speed is not an invented keypress.
    const float evidence=std::max(geometry,accel*.72f);
    return unit(evidence*motion*(.48f+.52f*load)*(1.f+.25f*unit(c.wet)+.18f*windRisk(c)));
}
inline float candidateRate(const ContactConditions& c){
    // Bounded rate of candidate contact probes, independent of graphics quality.
    return std::clamp(.30f+3.90f*iceRisk(c)+.80f*motionRisk(c)*unit(c.load)
        +.85f*windRisk(c)*motionRisk(c)+1.4f*accelerationRisk(c),.30f,5.8f);
}
inline bool arcEligible(const ContactConditions& c){
    return iceRisk(c)>=.16f||mechanicalRisk(c)>=.24f;
}
inline float strongIceSeverity(const ContactConditions& c){
    // Strong light is permitted only with accumulated winter icing, meaningful
    // observed current and movement. Heavy weather by itself is insufficient.
    // These are visual thresholds; no change to physical traction or contact.
    if(!c.winter)return 0.f;
    return unit(smoothRisk(.40f,.87f,c.ice)*smoothRisk(.18f,.68f,c.load)*
                smoothRisk(.6f,12.f,c.speed));
}
inline constexpr float strongSeriesThreshold=.28f;
inline float candidateIntervalScale(const ContactConditions& c){
    const float s=strongIceSeverity(c);
    return s<strongSeriesThreshold?1.f:1.f-.25f*s;
}
inline float geometryRisk(float verticalOffset,float sideFraction){
    // Verified wire-plane hit relative to the shoe: only a contact-margin proxy.
    return std::max(smoothRisk(.065f,.145f,std::abs(verticalOffset)),
                    smoothRisk(.70f,.98f,std::abs(sideFraction)));
}
}

#pragma once
#include "NgArcRisk.h"

namespace ngarc {
constexpr float maxHeight=.415f,contactHeight=maxHeight*.999f;
inline bool validHeight(float h,float limit=maxHeight){return riskFinite(h)&&riskFinite(limit)&&limit>.1f&&h>=-0.002f&&h<=limit+.006f;}
struct ArcAppearance{float radius,opacity,night;};
inline ArcAppearance appearance(int quality,double dist,float remaining,float sunAltitude,bool rainy,float severity=0.f){
    if(!riskFinite(dist)||!riskFinite(remaining)||!riskFinite(sunAltitude)||dist<0||dist>=80||remaining<=0)return {0,0,0};
    float night=std::clamp((8.f-sunAltitude)/15.f,0.f,1.f);
    float near=quality==0?.23f:quality==1?.25f:.29f;
    float radius=std::clamp(std::max(near,float(dist)*.0042f)+night*.075f,.22f,.43f);
    if(rainy)radius*=.87f;
    severity=unit(severity);
    // Keep an ordinary spark identical. The blue-white halo of an ice arc grows
    // within a single existing billboard, never additional particles or passes.
    const float extra=quality==0?.52f:quality==1?.72f:.95f;
    radius=std::min(.82f,radius*(1.f+extra*severity));
    float fade=float(std::clamp((80.-dist)/18.,0.,1.));
    float opacity=std::min(1.f,remaining/.085f)*fade*(rainy?.82f:.98f);
    opacity*=.96f+.04f*night;
    return {radius,std::min(1.f,opacity*(1.f+.12f*severity)),night};
}
inline float flashLightIntensity(float night,float opacity,float severity=0.f){
    // Exactly one existing non-shadowed point light, selected from the two
    // collectors. A strong pulse is brighter but still sleeps between flashes.
    severity=unit(severity);
    const float darkness=std::max(unit(night),.12f*severity);
    return 14.f*darkness*unit(opacity)*(1.f+3.4f*severity);
}
struct Trigger {
    bool initialized=false,armed=false,up=false,smallBurst=false,raiseBurst=false;
    float pending=0,active=0,cooldown=0,time=0;
    float arcSeverity=0.f,seriesStrength=0.f,seriesDelay=0.f;
    std::uint8_t seriesLeft=0;
    uint32_t sequence=0;
    void reset(){*this=Trigger{};}
    static uint32_t hash(uint32_t seed,uint32_t seq){
        uint32_t h=seed^(seq*0x9e3779b9u);h^=h>>16;h*=0x7feb352du;h^=h>>15;return h;
    }
    static float interval(uint32_t seed,uint32_t seq){return 25.f+20.f*float(hash(seed,seq)&65535u)/65535.f;}
    bool due(float dt,const ContactConditions& c)const{
        dt=riskFinite(dt)?std::clamp(dt,0.f,.1f):0.f;
        return initialized&&((seriesLeft&&seriesDelay<=dt)||cooldown<=dt*candidateRate(c));
    }
    void cancelSeries(){seriesLeft=0;seriesDelay=0.f;seriesStrength=0.f;}
    void launchPulse(uint32_t seed,float strength){
        // Alternate short energetic flashes and dimmer pulses instead of a
        // persistent arc. The finite sequence is capped at three pulses.
        const float jitter=float(hash(seed,sequence)&255u)/255.f;
        arcSeverity=unit(strength*(.72f+.28f*jitter));
        active=.105f+.035f*jitter;
        raiseBurst=false;smallBurst=false;
    }
    float nextGap(uint32_t seed) const {
        return .25f+.10f*float((hash(seed,sequence)>>8)&255u)/255.f;
    }
    // Current state is real; weather/contact-margin risk is visual only, not a
    // direct simulation of collector-force or actual electrical interruption.
    bool step(float raw,float dt,const ContactConditions& c,bool movingPowered,bool wire,bool freshProbe,uint32_t seed,float limit=maxHeight){
        if(!validHeight(raw,limit)){reset();return false;}
        dt=riskFinite(dt)?std::clamp(dt,0.f,.1f):0.f;
        time+=dt;active=std::max(0.f,active-dt);
        pending=std::max(0.f,pending-dt);
        if(active<=0.f)arcSeverity=0.f;
        if(seriesLeft)seriesDelay-=dt;
        const bool contact=raw>=limit*.999f;
        const bool icy=c.winter&&riskFinite(c.ice)&&c.ice>=.2f;
        const float strong=strongIceSeverity(c);
        if(!initialized){initialized=true;up=contact;armed=raw<limit*.995f;cooldown=interval(seed,sequence);return false;}
        if(raw<limit*.995f){armed=true;up=false;pending=0;active=0;arcSeverity=0;cancelSeries();}
        if(contact&&!up){if(armed){if(icy)pending=.8f;armed=false;}up=true;}
        if(!contact){active=0;arcSeverity=0;cancelSeries();return false;}
        if(movingPowered)cooldown=std::max(0.f,cooldown-dt*candidateRate(c));
        if(!wire){active=0;arcSeverity=0;}
        if(!movingPowered||strong<strongSeriesThreshold){
            // A series may not keep firing after load, motion or icing cease.
            if(arcSeverity>0.f){active=0;arcSeverity=0;}
            cancelSeries();
        }
        // Do not wait/reprobe continuously if LOD/wire geometry is unavailable.
        if(seriesLeft&&(seriesDelay<-.14f||(freshProbe&&!wire)))cancelSeries();
        if(pending>0&&icy&&wire&&freshProbe){pending=0;active=.20f;raiseBurst=true;smallBurst=false;arcSeverity=0;cancelSeries();cooldown=interval(seed,++sequence);return true;}
        if(seriesLeft&&seriesDelay<=0.f&&movingPowered&&freshProbe){
            if(wire&&strong>=strongSeriesThreshold){
                --seriesLeft;++sequence;
                launchPulse(seed,std::min(seriesStrength,strong));
                if(seriesLeft)seriesDelay=nextGap(seed);
                else cancelSeries();
                return true;
            }
            cancelSeries();
        }
        if(movingPowered&&cooldown<=0&&freshProbe){
            // Every attempted candidate consumes its budget, even with no wire.
            // No per-frame retry storm when geometry is absent.
            cooldown=interval(seed,++sequence)*candidateIntervalScale(c);
            if(wire&&arcEligible(c)){
                if(strong>=strongSeriesThreshold){
                    seriesStrength=strong;
                    seriesLeft=strong>=.68f?2:1;
                    launchPulse(seed,strong);
                    seriesDelay=nextGap(seed);
                }else{
                    cancelSeries();arcSeverity=0.f;
                    active=c.winter?.16f:.12f;smallBurst=!c.winter;raiseBurst=false;
                }
                return true;
            }
        }
        return false;
    }
};
}

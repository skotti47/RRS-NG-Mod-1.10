#pragma once
#include <vsg/all.h>
#include <vsg/utils/ComputeBounds.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>
#include <functional>
#include "NgSnowOcclusion.h"
#include "Logger.h"

// Visual-only wheel powder. World-space trail, separate from falling snow, sand,
// exhaust and actual physical/traction calculations. No model or game-state mutations.
namespace ngwheelsnow {
struct Axles {
    std::array<double,12> y{};
    size_t count=0;
    bool verified=false;
};
inline Axles fallback(double length){
    Axles p;if(!std::isfinite(length)||length<3.0||length>40.0)return p;
    // Aggregate bogie zones, not invented exact axle coordinates.
    p.y[0]=-length*.28;p.y[1]=length*.28;p.count=2;return p;
}
inline bool wheelName(const std::string& n){
    if(n.rfind("Wheel-",0)!=0||n.size()<7||n.size()>8)return false;
    return std::all_of(n.begin()+6,n.end(),[](char c){return c>='0'&&c<='9';});
}
class AxleFinder : public vsg::ConstVisitor {
    std::vector<const vsg::Transform*> stack;
public:
    Axles result;
    void sample(const vsg::Node& n){
        if(result.count>=result.y.size())return;
        std::string name;n.getValue("name",name);if(name.empty())n.getValue("Name",name);
        if(!wheelName(name))return;
        // Real named wheel geometry bounding centre, in vehicle-local axes, not a ray.
        vsg::ComputeBounds cb;cb.useNodeBounds=false;n.accept(cb);
        if(!cb.bounds.valid())return;
        vsg::dmat4 m;for(auto* t:stack)m=t->transform(m);
        const auto center=m*((cb.bounds.min+cb.bounds.max)*.5);
        if(!ngsnow::finite(center))return;
        for(size_t i=0;i<result.count;++i)if(std::abs(center.y-result.y[i])<.12)return;
        result.y[result.count++]=center.y;
    }
    void apply(const vsg::Node& n)override{sample(n);n.traverse(*this);}
    void apply(const vsg::Group& n)override{sample(n);n.traverse(*this);}
    void apply(const vsg::Transform& n)override{sample(n);stack.push_back(&n);n.traverse(*this);stack.pop_back();}
    void apply(const vsg::MatrixTransform& n)override{apply(static_cast<const vsg::Transform&>(n));}
    void apply(const vsg::PagedLOD& n)override{if(n.children[0].node)n.children[0].node->accept(*this);}
    Axles finish(double length){
        if(result.count<2)return fallback(length);
        std::sort(result.y.begin(),result.y.begin()+result.count);
        if(result.y.front()<-length*.5-.4||result.y[result.count-1]>length*.5+.4||result.y[result.count-1]-result.y.front()<1.0)return fallback(length);
        result.verified=true;return result;
    }
};
inline double speed(vsg::dvec3 v){return ngsnow::finite(v)?std::hypot(v.x,v.y):0.;}
// Snowfall is the current cloud precipitation (not drift or the winter texture).
// A very small residual describes visually loose fresh powder; no measured snow depth.
inline float unit(float x){return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;}
inline float looseAfter(float loose,float snowfall,float dt){
    const float s=unit(snowfall),old=unit(loose),t=std::clamp(dt,0.f,.1f);
    return unit(old+(s-old)*(1.f-std::exp(-t/(s>old?20.f:75.f))));
}
inline float powderAmount(float snowfall,float loose){
    // Even after cloud precipitation ends, the visibly snow-covered track
    // still has a modest loose surface fraction. Fresh snowfall raises it.
    const float s=unit(snowfall),residual=.18f+.36f*unit(loose);
    return s+(1.f-s)*residual;
}
inline float rate(double mps,float snowCoverage,double length,int quality,float snowfall,float loose){
    if(!std::isfinite(mps)||!std::isfinite(snowCoverage)||mps<.5||snowCoverage<=.1f||length<3.||length>40.)return 0.f;
    float moving=std::sqrt(std::clamp(float((mps-.5)/22.),0.f,1.f));
    const float q[4]={6.0f,10.0f,14.0f,18.0f};
    return q[std::clamp(quality,0,3)]*moving*std::clamp(snowCoverage,0.f,1.f)*std::clamp(float(length/16.),.7f,1.3f)*std::sqrt(powderAmount(snowfall,loose));
}
// Visual roles come from the real server-provided neighbour indices. Position
// projected on actual velocity resolves forward and reverse without guessing the cab.
enum class Role { Solo, Head, Middle, Tail };
template<class Vehicles> Role role(const Vehicles& vehicles,size_t idx){
    const auto& v=vehicles[idx];bool ahead=false,behind=false,known=false;
    const auto dir=vsg::length2(v.velocity)>.25?vsg::normalize(v.velocity):v.orth;
    for(int id:{v.prev_vehicle,v.next_vehicle}){
        if(id<0||size_t(id)>=vehicles.size()||size_t(id)==idx)continue;
        const auto& other=vehicles[size_t(id)];
        if(other.train_id!=v.train_id||!ngsnow::finite(other.position))continue;
        known=true;
        const double along=vsg::dot(other.position-v.position,dir);
        if(along>.1)ahead=true;else if(along<-.1)behind=true;
    }
    if(!known)return Role::Solo;
    if(ahead&&behind)return Role::Middle;
    if(behind)return Role::Head;
    if(ahead)return Role::Tail;
    return Role::Middle;
}
// Estimate how much of a real consist has already passed this axle. Follow
// actual neighbour indices in the current movement direction, bound work to
// 24 links; never use nearby independent stock as part of the same train.
template<class Vehicles> unsigned upstreamCount(const Vehicles& vehicles,size_t idx){
    size_t cur=idx,last=vehicles.size();unsigned rank=0;
    for(;rank<24;++rank){
        const auto& v=vehicles[cur];
        const auto dir=vsg::length2(v.velocity)>.25?vsg::normalize(v.velocity):v.orth;
        size_t next=vehicles.size();double best=.10;
        for(int id:{v.prev_vehicle,v.next_vehicle}){
            if(id<0||size_t(id)>=vehicles.size()||size_t(id)==last||size_t(id)==cur||size_t(id)==idx)continue;
            const auto& other=vehicles[size_t(id)];if(other.train_id!=v.train_id||!ngsnow::finite(other.position))continue;
            const double along=vsg::dot(other.position-v.position,dir);
            if(along>best){best=along;next=size_t(id);}
        }
        if(next>=vehicles.size())break;
        last=cur;cur=next;
    }
    return rank;
}
// Real connected lengths, not a guessed car count. A bounded walk in both directions;
// invalid links/cycles stop at the last verified vehicle. Long consists saturate the visual scale.
template<class Vehicles,class LengthAt> double consistLength(const Vehicles& vehicles,size_t idx,LengthAt lengthAt){
    if(idx>=vehicles.size())return 0.;
    std::array<size_t,49> seen{};size_t n=1;seen[0]=idx;
    auto validLength=[&](size_t i){double x=lengthAt(i);return std::isfinite(x)&&x>=3.&&x<=40.?x:0.;};
    double span=validLength(idx);
    for(int branch:{vehicles[idx].prev_vehicle,vehicles[idx].next_vehicle}){
        int next=branch;size_t prev=idx;
        for(int k=0;k<24;++k){
            if(next<0||size_t(next)>=vehicles.size()||std::find(seen.begin(),seen.begin()+n,size_t(next))!=seen.begin()+n)break;
            const size_t j=size_t(next);const auto& v=vehicles[j];
            if(v.train_id!=vehicles[idx].train_id||!ngsnow::finite(v.position)||(v.prev_vehicle!=int(prev)&&v.next_vehicle!=int(prev)))break;
            const double len=validLength(j);if(len<=0.)break;
            span+=len;seen[n++]=j;next=v.prev_vehicle==int(prev)?v.next_vehicle:v.prev_vehicle;prev=j;
        }
    }
    return std::min(span,1960.);
}
inline float spanFactor(double metres){return unit(float((metres-20.)/240.));}
// Normalized loose-snow availability, not physical measurements in centimetres.
inline float depthProxy(float cover,float powder){return unit(cover)*(.22f+.78f*unit(powder));}
inline float waveEnergy(double speed,float depth){return unit(float((speed-3.)/22.))*std::sqrt(unit(depth));}
// Weather transition intensity is shared by the Viewer/server. Ordinary snow has
// calm wind (.4), while blizzard wind reaches 1.2; use a continuous response.
inline float stormRegime(float snowfall,float windFactor){
    const auto smooth=[](float x){x=unit(x);return x*x*(3.f-2.f*x);};
    return smooth((windFactor-.43f)/.72f)*smooth((snowfall-.18f)/.48f);
}
inline float followingMix(unsigned rank){
    auto smooth=[](float v){v=unit(v);return v*v*(3.f-2.f*v);};
    return 1.f+.42f*smooth(float(rank)/3.f)-.53f*smooth((float(rank)-7.f)/15.f);
}
inline bool exposed(Role r){return r==Role::Head||r==Role::Solo;}
inline bool trailing(Role r){return r==Role::Tail||r==Role::Solo;}
inline float tailEnergy(double mps,float coverage,float powder,Role r){
    return trailing(r)?unit(float((mps-6.)/19.))*unit(coverage)*std::sqrt(unit(powder))*(r==Role::Solo?.9f:1.f):0.f;
}
struct WakeRoll {double lateral=0.,vertical=0.;};
// Low-cost visual cross-section of a pair of counter-rotating wake vortices.
// Near-ground air is entrained inward, rises in the middle and curls outward
// higher up. The cores follow ambient wind, not the moving vehicle.
inline WakeRoll wakeRoll(double x,double z,float energy,float age){
    auto smooth=[](float v){v=unit(v);return v*v*(3.f-2.f*v);};
    const double open=smooth((age-.15f)/.5f)*(1.-smooth((age-2.7f)/1.4f));
    const double coreX=1.55+.45*smooth(age/2.5f),coreZ=.80+1.00*smooth(age/2.0f);
    WakeRoll out;
    for(double side:{-1.,1.}){
        const double dx=x-side*coreX,dz=z-coreZ;
        const double k=-side*2.7*energy*open/(.95+dx*dx+dz*dz);
        out.lateral-=k*dz;out.vertical+=k*dx;
    }
    out.lateral=std::clamp(out.lateral,-2.5,2.5);
    out.vertical=std::clamp(out.vertical,-2.5,2.5);
    return out;
}
inline float liftAccel(float energy,float age){
    auto smooth=[](float x){x=unit(x);return x*x*(3.f-2.f*x);};
    return 3.6f*energy*smooth((age-.22f)/.58f)*(1.f-smooth((age-1.85f)/1.20f));
}
// Exact stock 1.9.4 VL60k/pk signal profile: wheel_rotation_angle/2pi,
// WHEELSET_1..6 (1..6), original 1.236 m wheel diameter; post-GV and traction gauges.
// Other vehicle DLLs are intentionally not guessed.
struct WheelEvidence {bool valid=false,powered=false;std::array<float,6> turns{};};
inline WheelEvidence wheels(const std::string& dir,std::string file,const std::vector<float>* a){
    WheelEvidence out;
    if(file.size()>4&&file.substr(file.size()-4)==".xml")file.resize(file.size()-4);
    const bool k=dir=="vl60k",pk=dir=="vl60pk";
    const std::string base=k?"vl60k-1737":"vl60pk-1543";
    if((!k&&!pk)||!a||a->size()<=145||
        !(file==base||file==base+"-ny-body"||file==base+"-ny-lights"||file==base+"-ny-lights-cab-off"))return out;
    if(!ngsnow::finite(double((*a)[0]))||std::abs((*a)[0]-(k?1737.f:1543.f))>.01f)return out;
    for(size_t i=0;i<6;++i){const float x=(*a)[i+1];if(!ngsnow::finite(double(x))||std::abs(x)>1e6f)return out;out.turns[i]=x;}
    out.valid=true;
    const auto high=[&](size_t i,float limit){return ngsnow::finite(double((*a)[i]))&&std::abs((*a)[i])>limit;};
    out.powered=(high(42,.1f)||high(142,.1f))&&(high(44,.12f)||high(45,.12f)||high(144,.12f)||high(145,.12f));
    return out;
}
inline float slipSample(const WheelEvidence& prev,const WheelEvidence& now,double groundDistance,float dt,double groundSpeed){
    if(!prev.valid||!now.valid||!prev.powered||!now.powered||dt<.20f||dt>.65f||groundSpeed>8.||
       !ngsnow::finite(groundDistance)||groundDistance>8.)return 0.f;
    float excess=0.f;
    for(size_t i=0;i<6;++i){
        double wheelDist=std::abs(double(now.turns[i])-double(prev.turns[i]))*3.141592653589793*1.236;
        // Reject discontinuities and implausible frame jumps. Do not unwrap or infer.
        if(wheelDist>dt*24.||wheelDist<groundDistance+.42)continue;
        if(wheelDist>groundDistance*1.35+.42)excess=std::max(excess,float((wheelDist-groundDistance)/dt));
    }
    return unit((excess-1.4f)/4.5f);
}
inline float wakeEnergy(double mps,float coverage,float powder,Role r){
    const float energy=unit(float((mps-6.)/20.))*unit(coverage)*std::sqrt(unit(powder));
    return energy*(r==Role::Head?1.f:r==Role::Solo?.58f:r==Role::Tail?.32f:.30f);
}
inline float rateBoost(Role r,float energy){
    return 1.f+(r==Role::Head?.9f:r==Role::Solo?.75f:r==Role::Tail?.45f:.20f)*energy;
}
inline float cloudRadius(float size,float t){return size*(.8f+1.90f*unit(t));}
inline float cloudAlpha(float strength,float powder,float wake,float t){
    t=unit(t);return std::clamp((.16f+.48f*unit(strength)+.15f*unit(wake))*std::sqrt(unit(powder))*std::pow(1.f-t,.62f)*std::min(1.f,t*7.f),0.f,.85f);
}
// The shared map contains only verified terrain, in map-relative metres.
// Unknown cells never invent a ground height; actual rail height remains a lower bound.
inline bool groundAt(const ngsnow::HeightMap* map,vsg::dvec3 p,double& z){
    if(!map||!map->available||!map->hasGround)return false;
    auto d=p-map->origin;int x=int(std::floor((d.x+32.)/2.)),y=int(std::floor((d.y+32.)/2.));
    if(x<0||x>=32||y<0||y>=32)return false;
    float g=map->ground[size_t(y*32+x)];if(!ngsnow::finite(double(g))||g<=-900)return false;
    z=map->origin.z+g;return ngsnow::finite(z);
}
} // namespace ngwheelsnow

class NgWheelSnow {
    static constexpr int Max=192,MaxEmitters=32,MaxBodyBoxes=8;
    struct Particle {
        vsg::dvec3 p{},v{},wakeCenter{},axisRight{1,0,0},axisForward{0,1,0};
        float age=0,life=.8f,size=.12f,seed=0,strength=0,powder=0,wake=0,tailLift=0;
        bool front=false,bow=false,trace=false;
        float mixing=0.f,storm=1.f;
        double floor=0,ceiling=0,rail=0;
    };
    struct Emitter {
        size_t idx=0;double length=0,consist=0;ngwheelsnow::Axles axles{};
        float carry=0;size_t wheel=0;bool tried=false,side=false;ngwheelsnow::Role role=ngwheelsnow::Role::Solo;
        bool motionValid=false,wheelValid=false;float previousSpeed=0,startBoost=0,slip=0,wheelElapsed=0;unsigned slipSamples=0,upstream=0;
        ngwheelsnow::WheelEvidence previousWheel{};vsg::dvec3 wheelPosition{};
    };
    struct Candidate{size_t i;double dist;ngwheelsnow::WheelEvidence wheels;};
    vsg::ref_ptr<vsg::Switch> visible;
    vsg::ref_ptr<vsg::MatrixTransform> anchor;
    vsg::ref_ptr<vsg::vec4Array> data;
    vsg::ref_ptr<vsg::Draw> draw;
    std::vector<Particle> particles;
    std::array<Emitter,MaxEmitters> emitters{};
    size_t emitterCount=0,cursor=0;
    int quality=2,capacity=144,limit=24;
    double range=110.;
    uint32_t rng=0x70b6e21u;
    bool on=false;
    const void* ownerIdentity=nullptr;size_t ownerSize=0;
    float scanDelay=0,quietLogDelay=0,visibleLogDelay=0,looseSnow=0,surfaceTime=0.f;
    // Fixed-size world-cell powder reservoir; never alters route geometry or textures.
    // A passing bogie locally reduces available loose powder; snowfall replenishes it.
    struct SurfaceCell{int32_t x=0,y=0;float fraction=1.f,last=-1.f;};
    std::array<SurfaceCell,512> surface{};
    float looseAt(vsg::dvec3 where,float energy,float snowfall){
        if(!ngsnow::finite(where)||std::abs(where.x)>1.e7||std::abs(where.y)>1.e7)return 1.f;
        const int32_t x=int32_t(std::floor(where.x/2.5)),y=int32_t(std::floor(where.y/2.5));
        uint32_t hash=uint32_t(x)*73856093u ^ uint32_t(y)*19349663u;
        auto& c=surface[hash%surface.size()];
        if(c.last<0.f||c.x!=x||c.y!=y)c={x,y,1.f,surfaceTime};
        const float elapsed=std::clamp(surfaceTime-c.last,0.f,120.f);
        c.fraction=1.f-(1.f-c.fraction)*std::exp(-elapsed*(.002f+.035f*ngwheelsnow::unit(snowfall)));
        const float before=c.fraction;
        c.fraction=std::max(.30f,c.fraction-(.035f+.055f*ngwheelsnow::unit(energy)));
        c.last=surfaceTime;return before;
    }
    vsg::dvec3 lastEye{1e15,1e15,0};
    uint64_t spawned=0,verifiedProfiles=0;
    float random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(rng>>8)*(1.f/16777216.f);}
    void markOff(){draw->instanceCount=0;if(on){visible->setAllChildren(false);on=false;}}
    template<class V>static bool loaded(const V& v){for(auto& lod:v.animated_nodes)if(lod&&lod->children[0].node)return true;return false;}
    template<class V>ngwheelsnow::Axles profile(const V& v,double length){
        ngwheelsnow::AxleFinder finder;
        // Exclude vehicle world transform; include actual local model shifts and
        // all loaded attachments. Exact Wheel-N naming verified for stock meshes.
        if(v.transform)for(auto& child:v.transform->children)if(child)child->accept(finder);
        return finder.finish(length);
    }
    template<class V>bool spawn(const V& v,Emitter& e,double mps,float coverage,float powder,vsg::dvec3 wind,const ngsnow::HeightMap* ground,float dt,float snowfall,float storm){
        if(particles.size()>=size_t(capacity)||e.axles.count==0||mps<=.5||coverage<=.1f||powder<=.005f)return false;
        if(!ngsnow::finite(v.position)||!ngsnow::finite(v.orth)||!ngsnow::finite(v.right)||!ngsnow::finite(v.up)||!ngsnow::finite(v.velocity))return false;
        if(vsg::length2(v.right)<.7||vsg::length2(v.orth)<.7||vsg::length2(v.up)<.7)return false;
        const double actual=ngwheelsnow::speed(v.velocity);
        const double travelSign=vsg::dot(v.velocity,v.orth)>=0?1.:-1.;
        const float wake=ngwheelsnow::unit(ngwheelsnow::wakeEnergy(actual,coverage,powder,e.role)*(e.role==ngwheelsnow::Role::Middle?ngwheelsnow::followingMix(e.upstream):1.f))*(.32f+.68f*storm);
        const float span=ngwheelsnow::spanFactor(e.consist);
        const float depth=ngwheelsnow::depthProxy(coverage,powder);
        const float windWave=ngwheelsnow::waveEnergy(actual,depth);
        const float tail=ngwheelsnow::tailEnergy(actual,coverage,powder,e.role)*(e.role==ngwheelsnow::Role::Tail?(.88f+.16f*span):1.f)*storm;
        // A third of the existing budget circulates through the central wake.
        const bool core=actual>5.&&e.wheel%3==2;
        const float tailLift=(tail>.12f&&(e.wheel%2==0||core))?tail*(core?.65f:(.75f+random()*.25f)):0.f;
        const bool bow=ngwheelsnow::exposed(e.role)&&!core&&tailLift<.01f&&windWave>.16f;
        const bool trace=actual>6.&&((core&&ngwheelsnow::trailing(e.role))||(e.role==ngwheelsnow::Role::Middle&&e.wheel%6==5));
        const float irregular=.72f+.56f*random();
        size_t axle=e.wheel%e.axles.count;
        if(tailLift>0.f){
            const size_t nearEnd=(e.wheel/2)%std::min<size_t>(2,e.axles.count);
            axle=travelSign>0?nearEnd:e.axles.count-1-nearEnd;
        }else if(wake>.15f&&ngwheelsnow::exposed(e.role)&&e.wheel%3!=2){
            const size_t nearEnd=e.wheel%std::min<size_t>(2,e.axles.count);
            axle=travelSign>0?e.axles.count-1-nearEnd:nearEnd;
        }
        const double y=e.axles.y[axle];if(e.side)++e.wheel;
        double side=e.side?1.:-1.;e.side=!e.side;
        // Wheel/rail contact is near the gauge, not at cab/body height.
        auto rail=v.position+v.orth*y+v.right*(side*.76);
        double floor=rail.z,terrain;
        if(ngwheelsnow::groundAt(ground,rail,terrain)){
            // A terrain cap above the measured rail point is a tunnel/cut/
            // geometry conflict; do not generate powder inside that obstacle.
            if(terrain>rail.z+.32)return false;
            floor=std::max(floor,terrain+.015);
        }
        const float available=looseAt(rail,windWave,snowfall);
        Particle p;p.bow=bow;p.trace=trace;p.mixing=trace?(.35f+.5f*span)*storm:0.f;p.storm=storm;
        p.rail=rail.z;p.floor=floor;
        // Vary the roof of each volume in world space, rather than one horizontal line
        // at bogie height. The tail has higher billows but centre remains filled.
        const double calmTop=(.58+.45*std::clamp(actual/30.,0.,1.))*irregular;
        const double stormTop=std::max((1.10+std::clamp(actual/24.,0.,1.)*.60+wake*1.35)*irregular,1.35+tailLift*4.15*irregular)+(trace?.45f*depth:0.f);
        p.ceiling=rail.z+calmTop+(stormTop-calmTop)*storm;
        p.wake=wake;p.tailLift=tailLift;p.front=ngwheelsnow::exposed(e.role)&&wake>.15f;
        p.wakeCenter=v.position+v.orth*y;p.axisRight=v.right;p.axisForward=v.orth*travelSign;
        p.p=rail+v.right*(core?(-side*(.52+random()*.40)):(side*(.12+random()*.24)))+v.orth*((double(random())-.5)*.42);
        p.p.z=std::max(p.p.z+.12,floor+.10);
        float strength=ngwheelsnow::unit(float(mps/18.)+.18f*e.startBoost+.22f*e.slip)*std::clamp(coverage,0.f,1.f)*std::sqrt(powder)*(.68f+.32f*available);
        // Snow leaves the contact patch and subsequently moves in world space.
        // Predominantly horizontal/outward, rapidly settling near the track.
        p.v=v.velocity*.13+v.right*(side*(.85+random()*.75+strength*1.35+wake*1.75+e.startBoost*.4+e.slip*.6))-v.orth*(travelSign*(.25+strength*.90))+wind*.32;
        if(core){p.v=v.velocity*.10-v.orth*(travelSign*(.25+strength*.90))+v.right*((double(random())-.5)*.45)+wind*.24;}
        if(bow)p.v+=v.right*(side*.85*windWave*irregular)-v.orth*(travelSign*.2*windWave);
        // The middle flow follows passing bogies, and the low-density trail
        // recirculates, expands, then drifts independently with ambient wind.
        if(trace)p.v+=wind*.12;
        p.v.z=((.42+random()*.25+strength*.40+wake*.65+(core?.25:0.))*irregular+(bow?.18f*windWave:0.f))*(.48f+.52f*storm);
        p.life=std::min(5.4f,1.20f+.60f*random()+strength*.95f+wake*.60f+tailLift*1.35f+(core?.70f:0.f)+(trace?(.55f+span*.85f)*depth:0.f))*(.72f+.28f*storm);
        p.size=(.23f+.14f*random()+strength*.38f+wake*.37f+tailLift*.13f)*(core?1.14f:1.f)*(.83f+.34f*irregular)*(trace?1.10f:1.f);
        p.seed=random();p.strength=strength*(core?.77f:1.f)*(trace?.86f:1.f)*(.68f+.32f*storm);p.powder=powder;
        p.age=std::min(dt*random(),p.life*.1f);
        if(p.p.z>=p.ceiling-.05)return false;
        particles.push_back(p);spawned++;return true;
    }
public:
    explicit NgWheelSnow(int q):quality(std::clamp(q,0,3)){
        constexpr int limits[4]={42,80,136,Max},emitLimits[4]={12,18,24,32};
        constexpr double ranges[4]={65.,95.,130.,165.};
        capacity=limits[quality];limit=emitLimits[quality];range=ranges[quality];particles.reserve(Max);
        visible=vsg::Switch::create();anchor=vsg::MatrixTransform::create();
        vsg::Data::Properties props;props.dataVariance=vsg::DYNAMIC_DATA;
        // <14 kB UBO even at ultra: three particle vec4 arrays, one metadata,
        // map origin, and the same 32x32 compact verified terrain heights.
        data=vsg::vec4Array::create(2+3*Max+256+4*MaxBodyBoxes,vsg::vec4(),props);
        static const std::string vs=R"glsl(#version 450
layout(push_constant) uniform Push {mat4 projection;mat4 modelview;} pc;
layout(set=0,binding=0) uniform Powder {vec4 meta;vec4 groundOrigin;vec4 pos[192];vec4 paint[192];vec4 shape[192];vec4 ground[256];vec4 body[32];} u;
layout(location=0) out vec3 viewPlane;
layout(location=1) out vec3 rayLocal;
layout(location=2) flat out vec3 eyeLocal;
layout(location=3) flat out vec4 cloud;
layout(location=4) flat out vec4 attrs;
layout(location=5) flat out vec4 depthCoefficients;
layout(location=6) flat out vec4 shapeData;
const vec2 corners[6]=vec2[](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
void main(){
    int i=gl_InstanceIndex;
    cloud=u.pos[i];attrs=u.paint[i];shapeData=u.shape[i];
    vec4 eye=pc.modelview*vec4(cloud.xyz,1.);
    mat3 inverseRotation=transpose(mat3(pc.modelview));
    eyeLocal=-inverseRotation*pc.modelview[3].xyz;
    depthCoefficients=vec4(pc.projection[2][2],pc.projection[3][2],pc.projection[2][3],pc.projection[3][3]);
    float stretch=fract(shapeData.z)*4.;float bound=cloud.w*max(1.35,stretch);
    if(eye.z>=-.05||length(eye.xyz)>u.meta.x+bound+4.||attrs.x<.0005){attrs.x=0.;viewPlane=vec3(0,0,-1);rayLocal=vec3(0,0,-1);gl_Position=vec4(0,0,0,1);return;}
    // Conservative quad encloses the 3D ellipsoid, and is only a raster bound.
    float expansion=1.10*clamp(abs(eye.z)/max(.2,abs(eye.z)-bound),1.,2.8);
    vec2 shift=corners[gl_VertexIndex]*bound*expansion;
    viewPlane=vec3(eye.xy+shift,eye.z);
    rayLocal=inverseRotation*viewPlane;
    gl_Position=pc.projection*vec4(viewPlane,1.);
}
)glsl";
        static const std::string fs=R"glsl(#version 450
layout(set=0,binding=0) uniform Powder {vec4 meta;vec4 groundOrigin;vec4 pos[192];vec4 paint[192];vec4 shape[192];vec4 ground[256];vec4 body[32];} u;
layout(location=0) in vec3 viewPlane;
layout(location=1) in vec3 rayLocal;
layout(location=2) flat in vec3 eyeLocal;
layout(location=3) flat in vec4 cloud;
layout(location=4) flat in vec4 attrs;
layout(location=5) flat in vec4 depthCoefficients;
layout(location=6) flat in vec4 shapeData;
layout(location=0) out vec4 outColor;
// Analytically clip the visible chord at a measured, conservative vehicle hull.
// This limits integration to the snow actually in front of the vehicle, instead
// of drawing the full ellipsoid when only its first sample passes the depth test.
float bodyEntry(int i,vec3 ray){
    vec3 delta=eyeLocal-u.body[4*i].xyz;
    vec4 x=u.body[4*i+1],y=u.body[4*i+2],z=u.body[4*i+3];
    vec3 o=vec3(dot(delta,x.xyz),dot(delta,y.xyz),dot(delta,z.xyz));
    vec3 d=vec3(dot(ray,x.xyz),dot(ray,y.xyz),dot(ray,z.xyz));
    vec3 h=vec3(x.w,y.w,z.w);
    float a=-1.e6,b=1.e6;
    for(int k=0;k<3;k++){
        if(abs(d[k])<1.e-5){if(abs(o[k])>h[k])return 1.e6;continue;}
        float m=(-h[k]-o[k])/d[k],n=(h[k]-o[k])/d[k];a=max(a,min(m,n));b=min(b,max(m,n));
    }
    // Do not block a view whose eye is inside its own cab: ordinary depth handles it.
    return b>a&&a>.03?a:1.e6;
}
float groundFloor(vec2 p,float fallback){
    if(u.meta.y<.5)return fallback;
    // Interpolate valid terrain samples; missing map cells never create a wall.
    vec2 cell=(p-u.groundOrigin.xy+vec2(32.))/2.-vec2(.5);
    ivec2 c=ivec2(floor(cell));vec2 f=fract(cell);
    float z=0.,w=0.;
    for(int y=0;y<2;y++)for(int x=0;x<2;x++){
        ivec2 n=c+ivec2(x,y);
        if(n.x<0||n.y<0||n.x>=32||n.y>=32)continue;
        int idx=n.y*32+n.x;float h=u.ground[idx/4][idx%4];
        if(h<=-900.)continue;
        float a=(x==0?1.-f.x:f.x)*(y==0?1.-f.y:f.y);
        z+=a*h;w+=a;
    }
    return w>.15?max(fallback,u.groundOrigin.z+z/w):fallback;
}
void main(){
    if(attrs.x<.0005||cloud.w<=.03)discard;
    // Intersect a world-axis aligned shallow ellipsoid, not a flat screen card.
    vec3 ray=normalize(rayLocal);
    vec2 forward=normalize(shapeData.xy);vec2 right=vec2(forward.y,-forward.x);
    float storm=clamp(floor(shapeData.z)/15.,0.,1.);float stretch=fract(shapeData.z)*4.;
    float elongated=smoothstep(1.45,2.65,stretch);
    // Calm snow is a flattened, elongated ground veil. Only storms develop
    // vertically thick billows; no change in world precipitation itself.
    vec3 axes=vec3(1.35,stretch,mix(.36,mix(.76,1.06,elongated),storm))*cloud.w;
    vec3 delta=eyeLocal-cloud.xyz;
    vec3 o=vec3(dot(delta.xy,right),dot(delta.xy,forward),delta.z)/axes;
    vec3 d=vec3(dot(ray.xy,right),dot(ray.xy,forward),ray.z)/axes;
    float a=dot(d,d),b=dot(o,d),c=dot(o,o)-1.;float discriminant=b*b-a*c;
    if(discriminant<=0.)discard;
    float sr=sqrt(discriminant);
    float lo=max(.055,(-b-sr)/a),hi=(-b+sr)/a;
    int bodyMask=int(floor(shapeData.w));
    if(bodyMask!=0)for(int k=0;k<8;k++){if((bodyMask&(1<<k))!=0)hi=min(hi,bodyEntry(k,ray)-.02);}
    if(hi<=lo)discard;
    float terrain=groundFloor((eyeLocal+ray*((lo+hi)*.5)).xy,attrs.z);
    int samples=u.meta.z<1.5?3:4;
    float ds=(hi-lo)/float(samples),total=0.,first=-1.;
    for(int i=0;i<4;i++){
        if(i>=samples)break;
        float t=lo+(float(i)+.5)*ds;vec3 p=eyeLocal+ray*t;
        vec3 local=p-cloud.xyz;
        vec3 q=vec3(dot(local.xy,right),dot(local.xy,forward),local.z)/axes;
        float shell=max(0.,1.-dot(q,q));
        float phase=fract(shapeData.w)*6.283185;
        float lobe=.5+.5*sin(q.x*4.1+sin(q.y*3.3+phase)*1.55+q.z*3.4+phase);
        float tuft=.5+.5*cos(q.x*7.9+q.y*5.3-q.z*4.1+phase*2.);
        float billow=.49+.51*mix(lobe,tuft,.35);
        // Fade the density gradually into the ground and the top of the plume.
        float feather=clamp(cloud.w*.70,.40,1.25);
        float top=attrs.w+(lobe-.5)*min(.55,cloud.w*.42);
        float edge=smoothstep(terrain,terrain+.30,p.z)*(1.-smoothstep(top-feather,top+feather*.20,p.z));
        float density=shell*shell*billow*edge;
        if(density>.012&&first<0.)first=t;
        total+=density;
    }
    if(first<0.)discard;
    // Optical thickness of the sampled chord. No glowing solid cutout.
    float optical=attrs.x*total*ds/max(.15,cloud.w)*.56;
    float alpha=min(.48,1.-exp(-optical));
    if(alpha<.001)discard;
    // Lock depth to the first actual visible density inside the world volume.
    // The usual reverse-Z opaque depth test still hides it behind vehicles/terrain.
    float z=normalize(viewPlane).z*max(lo,first-.24*ds);
    float denominator=depthCoefficients.z*z+depthCoefficients.w;
    if(abs(denominator)<1.e-6)discard;
    gl_FragDepth=clamp((depthCoefficients.x*z+depthCoefficients.y)/denominator,0.,1.);
    outColor=vec4(attrs.y*vec3(.91,.97,1.),alpha);
}
)glsl";
        auto stages=vsg::ShaderStages{vsg::ShaderStage::create(VK_SHADER_STAGE_VERTEX_BIT,"main",vs),vsg::ShaderStage::create(VK_SHADER_STAGE_FRAGMENT_BIT,"main",fs)};
        auto layout=vsg::DescriptorSetLayout::create(vsg::DescriptorSetLayoutBindings{{0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}});
        auto pipelineLayout=vsg::PipelineLayout::create(vsg::DescriptorSetLayouts{layout},vsg::PushConstantRanges{{VK_SHADER_STAGE_VERTEX_BIT,0,128}});
        auto descriptor=vsg::DescriptorBuffer::create(data,0,0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
        auto set=vsg::DescriptorSet::create(layout,vsg::Descriptors{descriptor});
        auto raster=vsg::RasterizationState::create();raster->cullMode=VK_CULL_MODE_NONE;
        auto blend=vsg::ColorBlendState::create();blend->configureAttachments(true);
        auto depth=vsg::DepthStencilState::create();depth->depthWriteEnable=VK_FALSE;depth->depthCompareOp=VK_COMPARE_OP_GREATER_OR_EQUAL;
        auto pipeline=vsg::GraphicsPipeline::create(pipelineLayout,stages,vsg::GraphicsPipelineStates{vsg::VertexInputState::create(),vsg::InputAssemblyState::create(),raster,vsg::MultisampleState::create(),blend,depth});
        auto state=vsg::StateGroup::create();state->add(vsg::BindGraphicsPipeline::create(pipeline));state->add(vsg::BindDescriptorSet::create(VK_PIPELINE_BIND_POINT_GRAPHICS,pipelineLayout,0,set));
        draw=vsg::Draw::create(6,0,0,0);state->addChild(draw);
        // GLTF track/ribbon BLEND surfaces use bin 10. Render powder after them,
        // along with other world precipitation (11), before cab glass coatings (12/20).
        auto sorted=vsg::DepthSorted::create(11,vsg::dsphere(0.,0.,0.,range+12.),state);
        anchor->addChild(sorted);visible->addChild(false,anchor);
    }
    vsg::ref_ptr<vsg::Node> node()const{return visible;}
    size_t count()const{return particles.size();}
#ifdef RRS_NG_WHEEL_CLOUD_TEST
    const auto& testParticles()const{return particles;}
    float testLoose(vsg::dvec3 where,float energy,float snowfall,float time){surfaceTime=time;return looseAt(where,energy,snowfall);}
#endif
    uint32_t drawCount()const{return draw->instanceCount;}
    uint64_t emitted()const{return spawned;}
    uint64_t profiles()const{return verifiedProfiles;}
    bool wantsPowder(float coverage,float snowfall)const{return coverage>.1f&&(ngwheelsnow::powderAmount(snowfall,looseSnow)>.005f||!particles.empty());}
    void clear(){particles.clear();emitterCount=0;cursor=0;scanDelay=0;ownerIdentity=nullptr;ownerSize=0;markOff();}
    template<class Vehicles,class LengthAt>
    void update(float dt,vsg::dvec3 eye,float sunAltitude,vsg::dvec3 wind,
                const Vehicles& vehicles,LengthAt lengthAt,bool connected,bool winter,float snowCoverage,float snowfall,
                const ngsnow::HeightMap* ground=nullptr,vsg::dvec3 viewForward={},std::function<ngwheelsnow::WheelEvidence(size_t)> wheelAt={},bool cabin=false,const ngsnow::VehicleBlockers* bodies=nullptr,float windFactor=1.2f){
        if(!connected||!winter||!(snowCoverage>.1f)){looseSnow=0;if(surfaceTime>0.f){surfaceTime=0;for(auto& cell:surface)cell.last=-1.f;}clear();return;}
        dt=std::clamp(dt,0.f,.1f);surfaceTime+=dt;looseSnow=ngwheelsnow::looseAfter(looseSnow,snowfall,dt);
        const float powder=ngwheelsnow::powderAmount(snowfall,looseSnow);const float storm=ngwheelsnow::stormRegime(snowfall,windFactor);
        if(!ngsnow::finite(eye)||(ground&&ground->available&&ground->cameraBelow)||!wantsPowder(snowCoverage,snowfall)){clear();return;}
        if(!ngsnow::finite(wind)||vsg::length2(wind)>225.)wind={};
        if(ownerIdentity!=vehicles.data()||ownerSize!=vehicles.size()){
            clear();ownerIdentity=vehicles.data();ownerSize=vehicles.size();
        }
        dt=std::clamp(dt,0.f,.1f);scanDelay-=dt;quietLogDelay=std::max(0.f,quietLogDelay-dt);visibleLogDelay=std::max(0.f,visibleLogDelay-dt);
        if(scanDelay<=0||vsg::length2(eye-lastEye)>9.){
            scanDelay=.25f;lastEye=eye;
            std::array<Candidate,MaxEmitters> selected{};size_t n=0,nearbyMoving=0;double peakSpeed=0;
            const bool cullBehind=vsg::length2(viewForward)>1e-8;
            if(cullBehind)viewForward=vsg::normalize(viewForward);
            for(size_t i=0;i<vehicles.size();++i){
                const auto& v=vehicles[i];double mps=ngwheelsnow::speed(v.velocity);if(mps>100||!ngsnow::finite(v.position))continue;
                double len=lengthAt(i);if(!std::isfinite(len)||len<3.||len>40.)continue;
                auto delta=v.position-eye;double dist=vsg::length2(delta);if(dist>range*range)continue;
                if(cullBehind&&vsg::dot(delta,viewForward)<-25.&&dist>30.*30.)continue;
                auto wheels=wheelAt&&mps<=8.?wheelAt(i):ngwheelsnow::WheelEvidence{};
                if(mps<=.5&&!wheels.powered)continue;
                if(mps>.5){nearbyMoving++;peakSpeed=std::max(peakSpeed,mps);}
                size_t at=0;while(at<n&&selected[at].dist<dist)at++;
                if(at>=size_t(limit))continue;size_t end=std::min(n,size_t(limit)-1);
                for(size_t j=end;j>at;--j)selected[j]=selected[j-1];selected[at]={i,dist,wheels};n=std::min(n+1,size_t(limit));
            }
            auto old=emitters;const size_t oldCount=emitterCount;emitterCount=n;int profilesBudget=2;
            for(size_t k=0;k<n;++k){const size_t idx=selected[k].i;const double len=lengthAt(idx);
                Emitter e;e.idx=idx;e.length=len;e.axles=ngwheelsnow::fallback(len);
                for(size_t j=0;j<oldCount;++j)if(old[j].idx==idx){e=old[j];break;}
                if(!e.tried&&profilesBudget>0&&loaded(vehicles[idx])){e.axles=profile(vehicles[idx],len);e.tried=true;profilesBudget--;if(e.axles.verified)verifiedProfiles++;}
                e.role=ngwheelsnow::role(vehicles,idx);e.upstream=ngwheelsnow::upstreamCount(vehicles,idx);e.consist=ngwheelsnow::consistLength(vehicles,idx,lengthAt);
                const auto& w=selected[k].wheels;
                if(!w.valid||!w.powered){e.wheelValid=false;e.slipSamples=0;e.slip=0.f;e.wheelElapsed=0.f;}
                else if(!e.wheelValid||e.wheelElapsed>=.22f){
                    float raw=e.wheelValid?ngwheelsnow::slipSample(e.previousWheel,w,vsg::length(vehicles[idx].position-e.wheelPosition),e.wheelElapsed,ngwheelsnow::speed(vehicles[idx].velocity)):0.f;
                    e.slipSamples=raw>.05f?std::min(3u,e.slipSamples+1):0u;
                    e.slip=e.slipSamples>=2?raw:e.slip*.35f;
                    e.previousWheel=w;e.wheelPosition=vehicles[idx].position;e.wheelElapsed=0.f;e.wheelValid=true;
                }
                emitters[k]=e;
            }
            if(nearbyMoving>0&&!on&&quietLogDelay<=0){
                size_t exact=0;for(size_t i=0;i<emitterCount;++i)if(emitters[i].axles.verified)exact++;
                LOG_INFO("NG wheel snow: %llu nearby moving vehicles, %llu selected vehicles (%llu measured axle profiles, %llu aggregate zones), max actual speed %.1f km/h, cover %.2f, snowfall %.2f, loose powder %.2f (visual availability)",(unsigned long long)nearbyMoving,(unsigned long long)n,(unsigned long long)exact,(unsigned long long)(n-exact),peakSpeed*3.6,snowCoverage,ngwheelsnow::unit(snowfall),looseSnow);
                quietLogDelay=4.f;
            }
        }
        // Emitter fairness: accumulated rate per vehicle, round-robin bounded
        // spawn quota. No unbounded allocations even for hundreds of wagons.
        for(size_t i=0;i<emitterCount;++i){
            auto& e=emitters[i];const double actual=ngwheelsnow::speed(vehicles[e.idx].velocity);
            e.wheelElapsed+=dt;
            const float accel=e.motionValid&&dt>.001f?std::clamp((float(actual)-e.previousSpeed)/dt,0.f,1.4f):0.f;
            const float start=ngwheelsnow::unit(accel/.9f)*ngwheelsnow::unit(float((9.-actual)/7.));
            e.startBoost=std::max(e.startBoost*std::exp(-dt/1.4f),start);
            e.previousSpeed=float(actual);e.motionValid=true;
            const double mps=e.slip>.05f?std::max(actual,.55+double(e.slip)*4.5):actual;
            const float energy=ngwheelsnow::wakeEnergy(actual,snowCoverage,powder,e.role);
            const float r=ngwheelsnow::rate(mps,snowCoverage,e.length,quality,snowfall,looseSnow)*ngwheelsnow::rateBoost(e.role,energy)*(1.f+.70f*e.startBoost+.85f*e.slip)*(e.role==ngwheelsnow::Role::Middle?ngwheelsnow::followingMix(e.upstream):1.f);e.carry=powder>.005f&&r>0.f?std::min(2.f,e.carry+r*dt):0.f;
        }
        const unsigned quota=quality==0?4u:quality==1?7u:quality==2?10u:14u;
        unsigned created=0;
        bool fastFront=false;
        for(size_t i=0;i<emitterCount;++i){const auto& e=emitters[i];fastFront|=ngwheelsnow::exposed(e.role)&&ngwheelsnow::wakeEnergy(ngwheelsnow::speed(vehicles[e.idx].velocity),snowCoverage,powder,e.role)>.15f;}
        size_t nonFront=std::count_if(particles.begin(),particles.end(),[](const Particle& p){return !p.front;});
        const size_t nonFrontCap=size_t(capacity)-(fastFront?size_t(capacity/5):0u);
        for(int pass=0;pass<2&&created<quota;++pass)
        for(size_t k=0;k<emitterCount&&created<quota&&particles.size()<size_t(capacity);++k){
            size_t i=(cursor+k)%emitterCount;auto& e=emitters[i];auto& v=vehicles[e.idx];
            const bool front=ngwheelsnow::exposed(e.role)&&ngwheelsnow::wakeEnergy(ngwheelsnow::speed(v.velocity),snowCoverage,powder,e.role)>.15f;
            if(front!=(pass==0)||(!front&&nonFront>=nonFrontCap))continue;
            if(e.carry>=1.f){e.carry-=1.f;if(spawn(v,e,e.slip>.05f?std::max(ngwheelsnow::speed(v.velocity),.55+double(e.slip)*4.5):ngwheelsnow::speed(v.velocity),snowCoverage,powder,wind,ground,dt,snowfall,storm)){created++;if(!front)nonFront++;}}
        }
        if(emitterCount>0)cursor=(cursor+1)%emitterCount;
        for(auto& p:particles){
            p.age+=dt;p.p+=p.v*double(dt);
            const double drift=p.trace?.42:.32;const double drag=p.bow?1.25:1.10;
            p.v.x+=(wind.x*drift-p.v.x)*dt*drag;p.v.y+=(wind.y*drift-p.v.y)*dt*drag;
            p.v.z-=dt*(p.trace?.39:.55);
            // Low-amplitude independent turbulent eddies break up a flat strip.
            if(p.trace){const double wave=std::sin(p.age*2.7+p.seed*6.283185);p.v+=p.axisRight*(dt*.22*wave);p.v.z+=dt*.15*p.mixing*wave;}
            if(p.tailLift>.01f){
                p.wakeCenter.x+=wind.x*.25*dt;p.wakeCenter.y+=wind.y*.25*dt;
                const double cross=vsg::dot(p.p-p.wakeCenter,p.axisRight);
                const auto roll=ngwheelsnow::wakeRoll(cross,p.p.z-p.rail,p.tailLift,p.age);
                // Both sides share one coherent velocity field; don't attach to the
                // locomotive or force independent particles into synchronized circles.
                p.v+=p.axisRight*(roll.lateral*1.8*dt);
                p.v.z+=dt*(roll.vertical*2.05+ngwheelsnow::liftAccel(p.tailLift,p.age)*.80);
                p.v.x+=dt*p.tailLift*.25*std::sin(p.age*3.7+p.seed*6.283185);
                p.v.y+=dt*p.tailLift*.20*std::cos(p.age*2.9+p.seed*6.283185);
            } // airborne powder lingers near the rails, then settles
            double g;if(ngwheelsnow::groundAt(ground,p.p,g))p.floor=std::max(p.rail,g+.015);
            if(p.p.z<=p.floor+.015||p.p.z>=p.ceiling||p.floor>=p.ceiling-.04)p.age=p.life;
        }
        particles.erase(std::remove_if(particles.begin(),particles.end(),[&](const Particle& p){return p.age>=p.life||vsg::length2(p.p-eye)>range*range;}),particles.end());
        if(particles.empty()){markOff();return;}
        // Keep the bounded world-space simulation alive in the cabin, but send
        // only particles whose bounds can cross the camera near plane.
        // Mirrors already exclude this full weather pass.
        const bool packCull=cabin&&vsg::length2(viewForward)>1e-8;
        if(packCull)viewForward=vsg::normalize(viewForward);
        size_t drawCount=0;
        // Stable far-to-near alpha composition in one instanced draw.
        std::sort(particles.begin(),particles.end(),[&](const Particle& a,const Particle& b){return vsg::length2(a.p-eye)>vsg::length2(b.p-eye);});
        auto origin=ngsnow::anchor(eye);anchor->matrix=vsg::translate(origin);
        const bool mapReady=ground&&ground->available&&ground->hasGround&&ground->matches(origin);
        data->at(0)=vsg::vec4(float(range),mapReady?1.f:0.f,float(quality),0);
        data->at(1)=mapReady?vsg::vec4(float(ground->origin.x-origin.x),float(ground->origin.y-origin.y),float(ground->origin.z-origin.z),0):vsg::vec4();
        if(mapReady)for(size_t i=0;i<256;++i)data->at(2+3*Max+i)=vsg::vec4(ground->ground[4*i],ground->ground[4*i+1],ground->ground[4*i+2],ground->ground[4*i+3]);
        const size_t bodyCount=bodies?std::min(bodies->count(),size_t(MaxBodyBoxes)):0;
        constexpr size_t bodyStart=2+3*Max+256;
        for(size_t k=0;k<bodyCount;++k){const auto& b=bodies->box(k);const auto c=b.center-origin;
            data->at(bodyStart+4*k)=vsg::vec4(float(c.x),float(c.y),float(c.z),0.f);
            data->at(bodyStart+4*k+1)=vsg::vec4(float(b.right.x),float(b.right.y),float(b.right.z),float(b.half.x));
            data->at(bodyStart+4*k+2)=vsg::vec4(float(b.forward.x),float(b.forward.y),float(b.forward.z),float(b.half.y));
            data->at(bodyStart+4*k+3)=vsg::vec4(float(b.up.x),float(b.up.y),float(b.up.z),float(b.half.z));
        }
        const float day=std::clamp((sunAltitude+7.f)/20.f,0.f,1.f),shade=.075f+.700f*day;
        for(size_t i=0;i<particles.size();++i){auto& p=particles[i];auto d=p.p-origin;float t=p.age/p.life;
            float radius=ngwheelsnow::cloudRadius(p.size,t);
            float alpha=ngwheelsnow::cloudAlpha(p.strength,p.powder,p.wake,t)*(p.trace?.85f:1.f)*(.66f+.34f*p.storm);
            if(packCull&&vsg::dot(p.p-eye,viewForward)<-double(radius)*3.2-.25)continue;
            const size_t j=drawCount++;
            data->at(2+j)=vsg::vec4(float(d.x),float(d.y),float(d.z),radius);
            data->at(2+Max+j)=vsg::vec4(alpha,shade,float(p.floor-origin.z),float(p.ceiling-origin.z));
            const float thickStretch=std::min(2.85f,1.35f+p.wake*(.35f+.72f*t)+p.strength*.22f+p.tailLift*(.35f+.92f*std::min(1.f,t*1.5f)));
            const float stretch=2.70f+(thickStretch-2.70f)*p.storm;
            const float packedStretch=std::round(p.storm*15.f)+stretch*.25f;
            const double n=std::hypot(p.axisForward.x,p.axisForward.y);
            unsigned mask=0;const double bound=radius*std::max(1.35f,stretch)+.20;
            for(size_t k=0;k<bodyCount;++k){const auto& b=bodies->box(k);const auto delta=p.p-b.center;
                if(std::abs(vsg::dot(delta,b.right))<=b.half.x+bound&&std::abs(vsg::dot(delta,b.forward))<=b.half.y+bound&&std::abs(vsg::dot(delta,b.up))<=b.half.z+bound)mask|=1u<<k;
            }
            // Integer part stores 8 local hull indices, fractional part is the original seed.
            data->at(2+2*Max+j)=vsg::vec4(n>.1?float(p.axisForward.x/n):0.f,n>.1?float(p.axisForward.y/n):1.f,packedStretch,float(mask)+std::min(.999f,p.seed));
        }
        if(!drawCount){markOff();return;}
        draw->instanceCount=uint32_t(drawCount);data->dirty();
        if(!on){on=true;visible->setAllChildren(true);}
        if(visibleLogDelay<=0.f){visibleLogDelay=10.f;size_t fronts=std::count_if(particles.begin(),particles.end(),[](const Particle& p){return p.front;});LOG_INFO("NG wheel snow cloud: emitters %llu particles %llu, front cloud %llu, verified axle profiles %llu, emitted %llu",(unsigned long long)emitterCount,(unsigned long long)particles.size(),(unsigned long long)fronts,(unsigned long long)verifiedProfiles,(unsigned long long)spawned);}
    }
};

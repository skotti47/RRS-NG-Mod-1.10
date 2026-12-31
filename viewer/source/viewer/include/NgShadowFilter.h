#pragma once
#include <string>
#include <string_view>
namespace ngshadow {
// RRS 1.10 stock uses lambda .25, native normalOffset 5mm and hardware PCF.
// A/B: .90 split removes cabin acne but costs ~32% GPU FPS. Keep stock
// split in balanced mode; use a bounded normal offset for wide High/Ultra
// cascades. 15mm reduced but did not remove Ultra striping, 20mm passed.
inline constexpr bool wideCascades(bool enabled,double distance,int cascades,int resolution)
{
    return enabled && distance>=150.0 && cascades>=3 && resolution>=4096;
}
inline constexpr double cascadeLambda(bool enabled,int filter,double distance,int cascades,int resolution)
{
    return wideCascades(enabled,distance,cascades,resolution) && (filter==2 || filter==3) ? 0.90 : 0.25;
}
inline constexpr float normalOffset(bool enabled,int filter,double distance,int cascades,int resolution)
{
    if(!wideCascades(enabled,distance,cascades,resolution)||filter!=1) return 0.005f;
    return distance>=200.0 ? 0.020f : 0.015f;
}

// Return no replacement unless the complete native RRS 1.10 include chain
// is understood. No extra depth bias: native ShadowMapBias stays authoritative.
inline bool replaceOnce(std::string& code, const std::string& from, const std::string& to)
{
    const auto at=code.find(from);
    if(at==std::string::npos || code.find(from,at+from.size())!=std::string::npos) return false;
    code.replace(at,from.size(),to); return true;
}
inline std::string hardSample(int filter)
{
    const std::string common = "vec2 ngtexel = 1.0 / vec2(textureSize(sampler2DArrayShadow(shadowMaps, shadowMapShadowSampler),0).xy);\n            overallCoverage=0.0;\n";
    const std::string sample="texture(sampler2DArrayShadow(shadowMaps, shadowMapShadowSampler),vec4(sm_tc.st+vec2(ngx,ngy)*ngtexel*";
    // Balanced mode deliberately retains the native one bilinear compare; additional PCF is opt-in.
    if(filter==2) return common+"for(int ngy=-1;ngy<=1;++ngy) for(int ngx=-1;ngx<=1;++ngx) overallCoverage += "+sample+"1.5,shadowMapIndex,sm_tc.z)).r*float((2-abs(ngx))*(2-abs(ngy)))/16.0;";
    if(filter==3) return common+"float ngMin=1.0,ngMax=0.0,ngSum=0.0;\nfor(int ngy=-2;ngy<=2;ngy+=2) for(int ngx=-2;ngx<=2;ngx+=2){float ngSample="+sample+"2.25,shadowMapIndex,sm_tc.z)).r;ngMin=min(ngMin,ngSample);ngMax=max(ngMax,ngSample);ngSum+=ngSample*float((3-abs(ngx))*(3-abs(ngy)));}\nif(ngMax<=0.00001||ngMin>=0.99999){overallCoverage=ngMax;}else{for(int ngy=-2;ngy<=2;++ngy) for(int ngx=-2;ngx<=2;++ngx){if((abs(ngx)%2)==0&&(abs(ngy)%2)==0)continue;ngSum+="+sample+"2.25,shadowMapIndex,sm_tc.z)).r*float((3-abs(ngx))*(3-abs(ngy)));}overallCoverage=ngSum/81.0;}";
    return {};
}
inline bool patchSamples(std::string& hard,int filter)
{
    if(filter<2 || filter>3) return false;
    const std::string original="overallCoverage = texture(sampler2DArrayShadow(shadowMaps, shadowMapShadowSampler), vec4(sm_tc.st, shadowMapIndex, sm_tc.z)).r;";
    const auto replacement=hardSample(filter);
    unsigned count=0;
    for(size_t p=0;(p=hard.find(original,p))!=std::string::npos;){hard.replace(p,original.size(),replacement);p+=replacement.size();++count;}
    if(count!=2 || hard.find("calculateShadowCoverageForDirectionalLightHard(")==std::string::npos || hard.find("calculateShadowCoverageForSpotLightHard(")==std::string::npos) return false;
    return true;
}
inline bool patch(std::string& fragment,std::string dispatch,std::string hard,int filter)
{
    if(filter<2 || filter>3) return false;
    // VSG GLSL reader may already expand the source includes. Patch that exact
    // in-memory shader copy if so, rather than opening includes a second time.
    if(fragment.find("uniform ShadowMapBias")!=std::string::npos){
        auto expanded=fragment;
        if(!patchSamples(expanded,filter)) return false;
        fragment=std::move(expanded);return true;
    }
    if(dispatch.find("uniform ShadowMapBias")==std::string::npos || !patchSamples(hard,filter)) return false;
    if(!replaceOnce(dispatch,"#include \"shadows_hard.glsl\"",hard)) return false;
    return replaceOnce(fragment,"#include \"shadows.glsl\"",dispatch);
}
}

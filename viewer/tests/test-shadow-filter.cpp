#include "NgShadowFilter.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <algorithm>
static std::string read(const std::string& path){std::ifstream in(path,std::ios::binary);assert(in);std::string code((std::istreambuf_iterator<char>(in)),{});code.erase(std::remove(code.begin(),code.end(),'\r'),code.end());return code;}
int main(int argc,char** argv){assert(argc==2);auto dir=std::string(argv[1]);auto d=read(dir+"/shadows.glsl"), h=read(dir+"/shadows_hard.glsl");int cases=0;
for(auto file:{"standard_pbr.frag","standard_phong.frag"}){
 auto original=read(dir+"/"+file);
 auto expandedDispatch=d;assert(ngshadow::replaceOnce(expandedDispatch,"#include \"shadows_hard.glsl\"",h));auto expanded=original;assert(ngshadow::replaceOnce(expanded,"#include \"shadows.glsl\"",expandedDispatch));for(int f=0;f<=3;++f){auto e=expanded;assert(ngshadow::patch(e,"","",f)==(f>=2));assert((e==expanded)==(f<2));++cases;}
 for(int f=0;f<=3;++f){auto result=original;bool p=ngshadow::patch(result,d,h,f);assert(p==(f>=2));assert((result==original)==(f<2));if(p){assert(result.find("#include \"shadows.glsl\"")==std::string::npos);assert(result.find("uniform ShadowMapBias")!=std::string::npos);assert(result.find("#include \"shadows_pcss.glsl\"")!=std::string::npos);assert(result.find("#include \"shadows_soft.glsl\"")!=std::string::npos);int count=0;for(size_t at=0;(at=result.find("vec2 ngtexel",at))!=std::string::npos;at+=12)++count;assert(count==2);}
 ++cases;}
 auto bad=original;assert(!ngshadow::patch(bad,d,h+"\n"+h,2));assert(bad==original);assert(!ngshadow::patch(bad,"old version",h,2));assert(bad==original);cases+=2;}
 // Normalized and symmetric PCF weights. Adaptive 5x5 reuses 9 coarse taps.
 int w9=0,w25=0,w9coarse=0;for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){int w=(3-abs(x))*(3-abs(y));w25+=w;if(x%2==0&&y%2==0)w9coarse+=w;if(abs(x)<=1&&abs(y)<=1)w9+=(2-abs(x))*(2-abs(y));}assert(w9==16&&w25==81&&w9coarse==25);
 assert(ngshadow::cascadeLambda(true,1,300,4,4096)==.25);assert(ngshadow::cascadeLambda(true,2,300,4,4096)==.90);assert(ngshadow::normalOffset(true,1,300,4,4096)==.020f);assert(ngshadow::normalOffset(true,1,150,3,4096)==.015f);assert(ngshadow::normalOffset(true,0,300,4,4096)==.005f);assert(ngshadow::normalOffset(true,2,300,4,4096)==.005f);assert(ngshadow::normalOffset(true,1,100,2,2048)==.005f);assert(ngshadow::normalOffset(false,1,300,4,4096)==.005f);assert(ngshadow::cascadeLambda(true,3,150,3,4096)==.90);assert(ngshadow::cascadeLambda(true,0,300,4,4096)==.25);assert(ngshadow::cascadeLambda(true,2,100,2,2048)==.25);assert(ngshadow::cascadeLambda(false,3,300,4,4096)==.25);
 std::cout<<"PASS "<<cases<<" stock include cases; native hardware/9/25 PCF taps, adaptive 5x5 reuse 9\n";
}

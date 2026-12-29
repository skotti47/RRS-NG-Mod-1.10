#include "NgGlassProfiles.h"
#include "NgNyProfile.h"
#include "NgTepGlassHeat.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
 int n=0;bool sides[2][2]{};
 for(const auto& p:ngglass::measuredGlassProfiles())if(p.model=="/tep70-0545/tep70-0545.gltf"){
  assert(p.cab>=0&&p.cab<2&&p.side>=0&&p.side<2&&p.kind==0);assert(!sides[p.cab][p.side]);sides[p.cab][p.side]=true;++n;
  assert(p.surfaceStrip.size()==106&&p.points.size()==106);
  for(size_t i=0;i<p.surfaceStrip.size();i+=2){auto a=p.surfaceStrip[i],b=p.surfaceStrip[i+1];assert(a.x<b.x&&std::abs(a.y-b.y)<1.e-7);assert(a.y>3.1&&a.y<4.0);assert(std::abs(a.z)>9.7&&std::abs(b.z)>9.7);assert((a.z<0)==(p.cab==0));if(i)assert(a.y>p.surfaceStrip[i-2].y);}
 }
 assert(n==4);
 assert(ngny::profilePath("C:/RRS 1.10/data/models/VL60k-1737/VL60k-cabview-ny-body-frames.gltf").find("/vl60k-1737/vl60k-cabview.gltf")!=std::string::npos);
 assert(!ngny::holidayModel("/vl60k-1737/vl60k-cabview-ny-body-frames.gltf"));assert(!ngny::holidayModel("/vl60pk-1543/vl60pk-cabview-ny-body-frames.gltf"));
 ngtepheat::Thermal t;for(int i=0;i<600;++i)t.step({true,false},.1f);assert(t.glassTemp(0,-8.f)>0);assert(t.glassTemp(1,-8.f)==-8.f);assert(t.meltWater(t.glassTemp(0,-8.f),.8f,.3f)>0);assert(t.meltWater(t.glassTemp(1,-8.f),.8f,.3f)==0);
 for(int i=0;i<1500;++i)t.step({false,true},.1f);assert(t.glassTemp(0,-8.f)<0);assert(t.glassTemp(1,-8.f)>0);
 std::cout<<"PASS 4 measured panes, 2 aliases, independent two-cab heating and cooling\n";
}

#include "NgDieselExhaust.h"
#include <cassert>
#include <iostream>
struct Vehicle { vsg::dvec3 position,velocity; vsg::ref_ptr<vsg::MatrixTransform> transform; };
int main(){
 for (auto model:{ngdiesel::profile("tem15","tem15-010"),ngdiesel::profile("tep70","tep70-0545-cold")})for (float sun:{-20.f,0.f,20.f,45.f})for(int q=0;q<4;q++){
  std::vector<Vehicle> v{{{0,0,0},{0,0,0},vsg::MatrixTransform::create()}};
  std::vector<float> a(400,-100.999f); a[50]=a[51]=0.f;
  NgDieselExhaust e(q);auto update=[&](){e.update(.016f,{0,-30,5},sun,{},v,[&](size_t){return model;},[&](size_t){return &a;},true,{0,1,0});};
  update();a[362]=100.999f;update();assert(e.count()==0);a[316]=650.001f;update();assert(e.starts()==1&&e.count()>0&&e.drawCount()>0);
  a[362]=-100.999f;a[316]=677.774f;for(int j=0;j<320;j++)update();assert(e.count()==0);e.clear();assert(e.drawCount()==0);
 }
 std::cout<<"PASS 32 VSG renderer-batch startup cases across quality/day/night: particles and draw instances on exact ignition frame; fade and clear. No GPU display.\n";
}

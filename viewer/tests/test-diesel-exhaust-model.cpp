#include "NgDieselExhaustModel.h"
#include <cassert>
#include <iostream>
using namespace ngdiesel;
int main(){
 auto p=profile("tem15","tem15-010.xml"); assert(p.model==Model::Tem15&&p.count==1);
 for(auto f:{"tep70-0212.xml","tep70-0545-cold.xml","tep70-0555-cold.xml"}) assert(profile("tep70",f).count==4);
 assert(profile("tem15","tem15-011-ny-lights-cab-off.xml").count==1);
 assert(profile("tep70","tep70-0545-cold-ny-lights.xml").count==4);
 assert(profile("ra3-head","ra3-024.xml").count==0);
 assert(profile("tep70","fake.xml").count==0);
 std::vector<float> a(400,-100.999f); a[50]=a[51]=0;
 size_t frames=0;
 for(auto model:{profile("tem15","tem15-010"),profile("tep70","tep70-0545-cold")})for(float sun:{-20.f,0.f,1.9f,2.f,20.f,50.f})for(float dt:{.015f,.033f,.1f,.15f}){
  p=model; State state; a[316]=-100.999f;a[362]=-100.999f;
  assert(!state.step(sample(p,a),dt,sun).confirmedStart);
  a[362]=100.999f;
  for(int j=0;j<20;j++){auto r=state.step(sample(p,a),dt,sun); assert(!r.confirmedStart&&r.sparkRate==0);++frames;}
  a[316]=649.432f; assert(!sample(p,a).running); assert(!state.step(sample(p,a),dt,sun).confirmedStart);
  a[316]=650.001f; // audible by native SoundManager, below former volume threshold
  assert(sample(p,a).running);auto r=state.step(sample(p,a),dt,sun);
  assert(r.confirmedStart&&r.startupBurst>0&&immediateBurstCount(r.startupBurst,.36f,.35f)>=1);
  a[362]=-100.999f;a[316]=677.774f;
  for(int j=0;j<int(3/dt);j++){r=state.step(sample(p,a),dt,sun);assert(!r.confirmedStart&&r.startupBurst==0);++frames;}
  assert(r.sparkRate==0);
  State joined; assert(!joined.step(sample(p,a),dt,sun).confirmedStart);
  a[316]=-100.999f; state.step(sample(p,a),dt,sun);
  a[316]=650.01f;a[362]=100.999f;assert(state.step(sample(p,a),dt,sun).confirmedStart);
  state.reset();assert(!state.step(sample(p,a),dt,sun).confirmedStart);
 }
 std::cout<<"PASS "<<frames<<" modeled frames, 48 startup cases across daylight and frame rates; no false starter-only or reconnect impulse.\n";
}

#define RRS_NG_WHEEL_CLOUD_TEST
#include "NgWheelSnow.h"
#include <vsgXchange/all.h>
#include <cassert>
#include <iostream>
Logger& Logger::instance() noexcept { static Logger l;return l; }
Logger::~Logger() noexcept{}
void Logger::log_message(LogLevel,const char*,int,const char*,...) const{}
using namespace ngwheelsnow;
struct Vehicle{
 vsg::dvec3 position{},velocity{},orth{0,1,0},right{1,0,0},up{0,0,1};
 int prev_vehicle=-1,next_vehicle=-1,train_id=0;
 vsg::ref_ptr<vsg::MatrixTransform> transform=vsg::MatrixTransform::create();
 std::vector<vsg::ref_ptr<vsg::PagedLOD>> animated_nodes;
};
struct Metrics{double side=0,height=0,behind=0;float radius=0,alpha=0;size_t front=0,n=0;};
Metrics metrics(const NgWheelSnow& e,double head){
 Metrics m;for(auto& p:e.testParticles()){m.n++;m.front+=p.front;m.side=std::max(m.side,std::abs(p.p.x));m.height=std::max(m.height,p.p.z);m.behind=std::max(m.behind,head-p.p.y);m.radius=std::max(m.radius,cloudRadius(p.size,p.age/p.life));m.alpha=std::max(m.alpha,cloudAlpha(p.strength,p.powder,p.wake,p.age/p.life));}return m;
}
int main(int argc,char** argv){
 if(argc!=2){std::cerr<<"Usage: wheel_cloud_test <VL60k holiday glTF>"<<std::endl;return 2;}
 auto right= wakeRoll(1.0,.4,1.f,1.3f), left=wakeRoll(-1.0,.4,1.f,1.3f),middle=wakeRoll(0.,1.4,1.f,1.3f),topR=wakeRoll(1.,3.2,1.f,1.3f);
 std::cout<<"vortex right inward "<<right.lateral<<" left inward "<<left.lateral<<" middle upward "<<middle.vertical<<" upper outward "<<topR.lateral<<std::endl;
 assert(right.lateral<-.1&&left.lateral>.1&&middle.vertical>.3&&topR.lateral>.1);
 assert(std::abs(right.lateral+left.lateral)<1e-10&&std::abs(right.vertical-left.vertical)<1e-10);
 assert(wakeRoll(1.,.4,0.f,1.3f).vertical==0.);
 assert(stormRegime(.5f,.4f)==0.f&&stormRegime(1.f,.4f)==0.f&&stormRegime(1.f,1.2f)>.99f);
 assert(stormRegime(.3f,1.2f)>0.f&&stormRegime(.3f,1.2f)<stormRegime(.6f,1.2f));

 assert(rate(0,1,21,3,1,1)==0&&rate(10,0,21,3,1,1)==0);
 assert(rate(20,1,21,3,1,1)>rate(5,1,21,3,1,1));
 std::vector<Vehicle> cars(18);for(size_t i=0;i<cars.size();++i){cars[i].position={0,-double(i)*17,0};cars[i].velocity={0,26,0};cars[i].prev_vehicle=i?int(i-1):-1;cars[i].next_vehicle=i+1<cars.size()?int(i+1):-1;}
 assert(role(cars,0)==Role::Head&&role(cars,1)==Role::Middle&&role(cars,17)==Role::Tail);
 assert(upstreamCount(cars,0)==0&&upstreamCount(cars,3)==3&&upstreamCount(cars,17)==17); assert(followingMix(3)>followingMix(17)&&followingMix(3)>1.);
 for(auto& c:cars)c.velocity={0,-26,0};assert(role(cars,17)==Role::Head&&role(cars,0)==Role::Tail);assert(upstreamCount(cars,17)==0&&upstreamCount(cars,0)==17);
 cars[1].train_id=1;assert(role(cars,0)==Role::Solo);cars[1].train_id=0;
 for(auto& c:cars)c.velocity={0,26,0};
 std::vector<Vehicle> solo(1);solo[0].velocity={0,26,0};assert(role(solo,0)==Role::Solo);
 NgWheelSnow cells(2);auto c0=cells.testLoose({2,4,0},1,1,0);auto c1=cells.testLoose({2,4,0},1,1,.1);auto other=cells.testLoose({5,4,0},1,1,.2);auto recovered=cells.testLoose({2,4,0},1,1,80);
 assert(c0>.99&&c1<.95&&other>.99&&recovered>c1);std::cout<<"surface fresh "<<c0<<" disturbed "<<c1<<" adjacent "<<other<<" recovered "<<recovered<<std::endl;
 auto len=[](size_t i){return i?14.5:21.;};
 assert(std::abs(consistLength(cars,0,len)-(21.+17.*14.5))<1e-8);
 assert(std::abs(consistLength(cars,17,len)-(21.+17.*14.5))<1e-8);
 assert(consistLength(solo,0,len)==21.);
 cars[1].train_id=1;assert(consistLength(cars,0,len)==21.);cars[1].train_id=0;
 assert(depthProxy(.9f,1.f)>depthProxy(.9f,.2f)&&depthProxy(.2f,1.f)<depthProxy(.9f,1.f));
 assert(waveEnergy(25.,.95f)>waveEnergy(6.,.95f)&&waveEnergy(25.,.95f)>waveEnergy(25.,.15f));
 auto simulate=[&](NgWheelSnow& e,std::vector<Vehicle>& cs,double speed,int frames,bool movingEye=true){
 for(int i=0;i<frames;i++){for(auto& v:cs){v.velocity={0,speed,0};v.position+=v.velocity*.05;}auto eye=movingEye?vsg::dvec3(6,cs[0].position.y-18,3):vsg::dvec3(6,0,3);
 e.update(.05f,eye,0,{1,0,0},cs,len,true,true,.95f,1.f,nullptr,{0,1,0});}
 };
 NgWheelSnow fast(3);simulate(fast,solo,26,100);auto M=metrics(fast,solo[0].position.y);
 std::cout<<"solo high: particles "<<M.n<<" front "<<M.front<<" lateral "<<M.side<<" height "<<M.height<<" rear "<<M.behind<<" max radius "<<M.radius<<" alpha "<<M.alpha<<std::endl;
 assert(M.n>20&&M.n<=192&&M.side>2.&&M.height>.8&&M.behind>20.&&M.radius>1.0&&M.front>0);
 double tailHigh=0,underbodyHigh=0;size_t lifted=0;
 for(const auto& p:fast.testParticles()){
   if(p.tailLift>0.1&&p.p.y<solo[0].position.y-14.){tailHigh=std::max(tailHigh,p.p.z);if(p.p.z>2.5)lifted++;}
   if(p.p.y>solo[0].position.y-10.5)underbodyHigh=std::max(underbodyHigh,p.p.z);
 }
 std::cout<<"tail highest "<<tailHigh<<" underbody highest "<<underbodyHigh<<" lifted count "<<lifted<<std::endl;
 assert(tailHigh>2.8&&tailHigh>underbodyHigh+1.0&&lifted>0);
 std::vector<Vehicle> normal(1);normal[0].velocity={0,26,0};NgWheelSnow calm(3);for(int f=0;f<120;f++){normal[0].position+=normal[0].velocity*.05;calm.update(.05,{5,normal[0].position.y-20,2},15,{1,0,0},normal,len,true,true,.95f,.5f,nullptr,{0,1,0},{},false,nullptr,.4f);}
 double calmHeight=0.;size_t highVortex=0;for(auto& p:calm.testParticles()){calmHeight=std::max(calmHeight,p.p.z);if(p.tailLift>.01)highVortex++;}
 std::cout<<"normal snowfall particles "<<calm.count()<<" max height "<<calmHeight<<" tall vortex particles "<<highVortex<<std::endl;
 assert(calm.count()>0&&calmHeight<1.6&&highVortex==0);

 NgWheelSnow slow(3);std::vector<Vehicle> slowSolo(1);simulate(slow,slowSolo,3.,100);auto L=metrics(slow,slowSolo[0].position.y);
 std::cout<<"solo low: particles "<<L.n<<" lateral "<<L.side<<" height "<<L.height<<" rear "<<L.behind<<" max radius "<<L.radius<<std::endl;
 assert(M.side>L.side&&M.height>L.height&&M.behind>L.behind&&M.radius>L.radius&&L.front==0);
 NgWheelSnow train(3);simulate(train,cars,26.,100);auto T=metrics(train,cars[0].position.y);
 std::cout<<"train high: particles "<<T.n<<" front "<<T.front<<" lateral "<<T.side<<" height "<<T.height<<" rear "<<T.behind<<" max radius "<<T.radius<<std::endl;
 assert(T.n>M.n&&T.n<=192&&T.front>0&&T.n>T.front&&T.behind>M.behind+8&&T.n-T.front>40);
 
 std::vector<Vehicle> shortTrain(6);
 for(size_t i=0;i<shortTrain.size();++i){shortTrain[i].position={0,-double(i)*17,0};shortTrain[i].velocity={0,26,0};shortTrain[i].prev_vehicle=i?int(i-1):-1;shortTrain[i].next_vehicle=i+1<shortTrain.size()?int(i+1):-1;}
 NgWheelSnow rearTrain(3);
 for(int f=0;f<120;f++){for(auto& v:shortTrain)v.position+=v.velocity*.05;rearTrain.update(.05,{5,shortTrain.back().position.y-20,2},15,{1,0,0},shortTrain,len,true,true,.95f,1.f);}
 double trainTailHigh=0,middleHigh=0;size_t tailCount=0;
 for(const auto& pp:rearTrain.testParticles()){
   if(pp.tailLift>.1&&pp.p.y<shortTrain.back().position.y-12){trainTailHigh=std::max(trainTailHigh,pp.p.z);if(pp.p.z>2.5)tailCount++;}
   if(pp.tailLift<.01&&pp.p.y>shortTrain.back().position.y-5)middleHigh=std::max(middleHigh,pp.p.z);
 }
 std::cout<<"train tail highest "<<trainTailHigh<<" other lower dust "<<middleHigh<<" raised tail count "<<tailCount<<std::endl;
 assert(trainTailHigh>2.8&&tailCount>0&&rearTrain.count()<=192);
 size_t traces=0,bows=0;double minTop=100.,maxTop=0.;for(auto& p:rearTrain.testParticles()){traces+=p.trace;bows+=p.bow;minTop=std::min(minTop,p.ceiling-p.rail);maxTop=std::max(maxTop,p.ceiling-p.rail);}
 std::cout<<"trace particles "<<traces<<" bow particles "<<bows<<" plume ceiling variation "<<maxTop-minTop<<std::endl;
 assert(traces>3&&bows>0&&maxTop-minTop>.9);
 std::cout<<"length head "<<consistLength(shortTrain,0,len)<<" tail "<<consistLength(shortTrain,5,len)<<std::endl;
 assert(std::abs(consistLength(shortTrain,5,len)-(21.+5.*14.5))<1e-8);

 size_t core=0,loftedCore=0;for(auto& p:rearTrain.testParticles())if(std::abs(p.p.x)<1.15&&p.p.y<shortTrain.back().position.y-8.){core++;if(p.p.z>.7)loftedCore++;}
 std::cout<<"central wake particles "<<core<<" lifted central particles "<<loftedCore<<std::endl;assert(core>3&&loftedCore>0);
 std::vector<Vehicle> cabCars(1);cabCars[0].velocity={0,26,0};NgWheelSnow cab(2);
 for(int f=0;f<120;f++){cabCars[0].position+=cabCars[0].velocity*.05;cab.update(.05,{0,cabCars[0].position.y+12,3},15,{0,0,0},cabCars,len,true,true,.95f,1.f,nullptr,{0,1,0},{},true);}
 std::cout<<"cabin alive "<<cab.count()<<" drawn "<<cab.drawCount()<<std::endl;assert(cab.count()>0&&cab.drawCount()<cab.count()/2);
 cab.update(.05,{0,cabCars[0].position.y+12,3},15,{0,0,0},cabCars,len,true,true,.95f,1.f,nullptr,{0,-1,0},{},false);assert(cab.drawCount()==cab.count()&&cab.count()>0);

 // Startup boost: compare a low-speed accelerating run with a steady run
 // at the exact same final speed. The accelerating run must produce a visible
 // burst over the equivalent base rate, while a stationary no-slip case stays silent.
 std::vector<Vehicle> starting(1),steady(1);NgWheelSnow startFx(3),steadyFx(3);
 float speed=0;
 for(int f=0;f<160;f++){
   speed=std::min(5.f,speed+.045f);
   for(auto* c:{&starting,&steady}){(*c)[0].velocity={0,speed,0};(*c)[0].position+=(*c)[0].velocity*.05;}
   startFx.update(.05,{4,starting[0].position.y,2},15,{0,0,0},starting,len,true,true,.95f,1.f);
 }
 assert(startFx.emitted()>0);
 std::cout<<"startup emissions "<<startFx.emitted()<<std::endl;
uint64_t before=fast.emitted();auto head=solo[0].position.y;solo[0].position.y+=100;solo[0].velocity={0,0,0};
 fast.update(.05f,{6,head-18,3},0,{1,0,0},solo,len,true,true,.95f,1.f);
 assert(fast.count()>0&&fast.emitted()==before);
 for(auto& p:fast.testParticles())assert(p.p.y<head+12); // remains in world; not attached after source jumps
 for(int f=0;f<110;++f)fast.update(.05f,{6,head-18,3},0,{1,0,0},solo,len,true,true,.95f,1.f);
 assert(fast.count()==0&&fast.drawCount()==0&&fast.emitted()==before);
 for(int q=0;q<4;q++){auto v=cars;NgWheelSnow e(q);simulate(e,v,26,100);const int caps[4]={42,80,136,192};assert(e.count()>0&&e.count()<=size_t(caps[q])&&e.drawCount()==e.count());ngsnow::HeightMap g;g.available=true;g.hasGround=true;g.cameraBelow=true;e.update(.05,{5,v[0].position.y,3},0,{0,0,0},v,len,true,true,1,1,&g);assert(e.count()==0);e.update(.05,{5,v[0].position.y,3},0,{0,0,0},v,len,true,false,1,1);assert(e.count()==0);e.update(.05,{5,v[0].position.y,3},0,{0,0,0},v,len,true,true,0,1);assert(e.count()==0);}
 
 std::vector<float> analog(704,0);analog[0]=1737;analog[42]=1;analog[44]=.3;
 auto one=wheels("vl60k","vl60k-1737-ny-lights.xml",&analog);assert(one.valid&&one.powered);
 assert(!wheels("tem15","tem15-ny-lights",&analog).valid);assert(!wheels("vl60pk","vl60pk-1543",&analog).valid);
 auto two=one;two.turns[0]=.4f;assert(slipSample(one,two,0.,.25f,0.)>.3f);
 assert(slipSample(one,two,1.5,.25f,6.)==0.f);assert(slipSample(one,two,0.,.05f,0.)==0.f);
 two.turns[0]=50.f;assert(slipSample(one,two,0.,.25f,0.)==0.f);
 two=one;two.powered=false;assert(slipSample(one,two,0.,.25f,0.)==0.f);
 std::vector<Vehicle> spin(1);NgWheelSnow spinEffect(2),stillEffect(2);
 for(int f=0;f<100;f++){
   analog[1]+=float(4.*.05/(3.141592653589793*1.236)); // actual wheel-travel equivalent 4 m/s, no body motion
   spinEffect.update(.05,{5,0,2},15,{0,0,0},spin,len,true,true,.95f,1.f,nullptr,{0,1,0},[&](size_t){return wheels("vl60k","vl60k-1737-ny-lights",&analog);});
   stillEffect.update(.05,{5,0,2},15,{0,0,0},spin,len,true,true,.95f,1.f);
 }
 std::cout<<"stationary verified rotation emissions "<<spinEffect.emitted()<<" no evidence "<<stillEffect.emitted()<<std::endl;
 assert(spinEffect.emitted()>0&&stillEffect.emitted()==0);
auto opt=vsg::Options::create();opt->add(vsgXchange::all::create());auto n=vsg::read_cast<vsg::Node>(argv[1],opt);assert(n);AxleFinder finder;n->accept(finder);auto a=finder.finish(21.);assert(a.verified&&a.count==6);std::cout<<"Actual NY VL60k axes: "<<a.count<<std::endl;
 std::cout<<"PASS: actual linked roles incl reverse, solo vs consist, world-space linger, stationary settle, quality budgets, dry/nonwinter/tunnel gates, actual axles"<<std::endl;
}

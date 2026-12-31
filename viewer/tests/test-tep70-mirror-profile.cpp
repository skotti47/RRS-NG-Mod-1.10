#include "NgMirrorProfiles.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){const auto& all=ngmirror::mirrorProfiles();int checked=0;for(auto id:{"0212","0545","0555"}){const std::string path=std::string("/tep70-")+id+"/tep70-"+id+".gltf";int cabCounts[2]={};for(const auto& p:all){if(p.model!=path)continue;assert(p.cab==0||p.cab==1);++cabCounts[p.cab];assert(p.points.size()==51);assert(std::abs(vsg::length(p.normal)-1.0)<1e-6);vsg::dvec3 center;for(auto x:p.points)center+=x;center=center/double(p.points.size());const vsg::dvec3 eye=p.cab==0?vsg::dvec3(.9,3.3,-9.2):vsg::dvec3(-.9,3.3,9.2);double distance=vsg::dot(eye-center,p.normal);assert(distance>.70&&distance<.90);for(auto pt:p.points)assert(std::abs(vsg::dot(pt-center,p.normal))<1e-5);++checked;}assert(cabCounts[0]==2&&cabCounts[1]==2);}assert(checked==12);std::cout<<"PASS 12 measured TEP70 mirrors; 51 convex hull vertices each, native eye above plane\n";}

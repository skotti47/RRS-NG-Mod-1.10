#include "NgVehicleSnow.h"
#include <cassert>
#include <iostream>
int main(){for(auto n:{"0212","0545","0555"}){auto path=std::string("data/models/tep70-")+n+"/tep70-"+n+".gltf";assert(ngvsnow::geometryProfile(path)=="y|5.00|5.07");}assert(ngvsnow::geometryProfile("unverified/tep70-0545.gltf").empty());assert(ngvsnow::geometryProfile("tep70/tep70.gltf")=="y|4.10|4.32");assert(!ngvsnow::noseFrost("y|5.00|5.07"));std::cout<<"PASS 3 measured roof-only profiles, no unverified basename or old profile reuse\n";}

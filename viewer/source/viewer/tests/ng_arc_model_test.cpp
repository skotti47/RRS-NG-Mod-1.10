#include "NgArcModel.h"
#include <cassert>
#include <iostream>
using ngarc::knownBody;
int main(){
assert(knownBody("/data/models/ny-body/vl60k-1737/vl60k-1737.gltf",true)); assert(!knownBody("/data/models/ny-body/vl60k-1737/vl60k-1737.gltf",false));
assert(knownBody("/data/models/vl60k-1737-ny-lights/vl60k-1737-ny-lights.gltf",true)); assert(!knownBody("/data/models/vl60k-1737-ny-lights/vl60k-1737-ny-lights.gltf",false));
assert(knownBody("/data/models/vl60k-1737-ny-lights/vl60k-1737-ny-lights.gltf",true)); assert(!knownBody("/data/models/vl60k-1737-ny-lights/vl60k-1737-ny-lights.gltf",false));
assert(knownBody("/data/models/vl60k-1737/vl60k-1737.gltf",true)); assert(!knownBody("/data/models/vl60k-1737/vl60k-1737.gltf",false));
assert(knownBody("/data/models/ny-body/vl60pk-1543/vl60pk-1543.gltf",false)); assert(!knownBody("/data/models/ny-body/vl60pk-1543/vl60pk-1543.gltf",true));
assert(knownBody("/data/models/vl60pk-1543/vl60pk-1543-ny-lights.gltf",false)); assert(!knownBody("/data/models/vl60pk-1543/vl60pk-1543-ny-lights.gltf",true));
assert(knownBody("/data/models/vl60pk-1543/vl60pk-1543-ny-lights.gltf",false)); assert(!knownBody("/data/models/vl60pk-1543/vl60pk-1543-ny-lights.gltf",true));
assert(knownBody("/data/models/vl60pk-1543/vl60pk-1543.gltf",false)); assert(!knownBody("/data/models/vl60pk-1543/vl60pk-1543.gltf",true));
assert(!knownBody("/data/models/vl60k-1737-ny-lights/fake.gltf",true)); assert(!knownBody("/data/models/vl60k-1737-ny-lights/fake.gltf",false));
assert(!knownBody("/data/models/vl60k-1737/vl60k-cabview.gltf",true)); assert(!knownBody("/data/models/vl60k-1737/vl60k-cabview.gltf",false));
assert(!knownBody("/data/models/vl60pk-1543/vl60pk-cabview-ny-lights.gltf",true)); assert(!knownBody("/data/models/vl60pk-1543/vl60pk-cabview-ny-lights.gltf",false));
assert(!knownBody("/data/models/vl60k-1737-ny-lights/vl60k-1737-ny-lights.glb",true)); assert(!knownBody("/data/models/vl60k-1737-ny-lights/vl60k-1737-ny-lights.glb",false));
std::cout<<"PASS 24 exact real aliases and rejection checks\n";}

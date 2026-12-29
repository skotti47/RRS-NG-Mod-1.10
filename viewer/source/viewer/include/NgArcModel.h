#pragma once
#include <string>
namespace ngarc {
// Lowercase, slash-normalized path, exact known body file tails only.
inline bool bodySuffix(const std::string& path,const char* suffix){
    const std::string s(suffix);
    return path.size()>=s.size()&&path.compare(path.size()-s.size(),s.size(),s)==0;
}
inline bool knownBody(const std::string& path,bool k){
    return k ?
        bodySuffix(path,"/vl60k-1737/vl60k-1737.gltf") ||
        bodySuffix(path,"/ny-body/vl60k-1737/vl60k-1737.gltf") ||
        bodySuffix(path,"/vl60k-1737-ny-lights/vl60k-1737-ny-lights.gltf") :
        bodySuffix(path,"/vl60pk-1543/vl60pk-1543.gltf") ||
        bodySuffix(path,"/ny-body/vl60pk-1543/vl60pk-1543.gltf") ||
        bodySuffix(path,"/vl60pk-1543/vl60pk-1543-ny-lights.gltf");
}
}

#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
static std::string read(const char* path){std::ifstream in(path,std::ios::binary);assert(in);return {(std::istreambuf_iterator<char>(in)),{}};}
int main(int argc,char** argv){assert(argc==3);auto code=read(argv[1]);auto bias=read(argv[2]);
 assert(code.find("ngFilteredShadowFragment")==std::string::npos);
 assert(code.find("ngshadow::")==std::string::npos);
 assert(code.find("NgShadowFilter.h")==std::string::npos);
 assert(code.find("shadows_hard.glsl")==std::string::npos);
 assert(code.find("read_shader(shaders_dir_path.c_str(), \"standard_pbr.frag\", options)")!=std::string::npos);
 assert(code.find("read_shader(shaders_dir_path.c_str(), \"standard_phong.frag\", options)")!=std::string::npos);
 assert(code.find("view->viewDependentState->lambda=0.25;")!=std::string::npos);
 assert(code.find("normalOffset=")==std::string::npos);
 assert(code.find("shadowMapBias->dirty()")==std::string::npos);
 assert(bias.find("float normalOffset = 0.005f;")!=std::string::npos);
 std::cout<<"PASS stock native shader path, lambda .25, VSG default normalOffset 5mm; no NG override\n";
}

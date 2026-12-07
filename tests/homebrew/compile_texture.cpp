// Original IR fixture: position/UV passthrough and a 2D sample.
// Uses the upstream compiler backend, not the failing experimental Cg frontend.
#include "backend/shader_profiles.hpp"
#include <fstream>
#include <iostream>
#include <string>
using namespace vsc::backend;
int main(int argc,char** argv){
 if(argc!=2)return 1;
 IrCompileResult v,f,m;
 if(!compile_vertex_passthrough_varying({"position",4,0,0,0},{"texcoord",2,4,14,0},IrVaryingSemantic::TexCoord,0,0,v)){
   std::cerr<<v.error<<"\n";return 2;
 }
 if(!compile_fragment_machine_profile(FragmentMachineProfile::Texture2D,{},{{"tex",0,0,false}},0,0,f)){
   std::cerr<<f.error<<"\n";return 3;
 }
 auto save=[&](const char* name,const IrCompileResult& x){std::ofstream out(std::string(argv[1])+"/"+name,std::ios::binary);out.write(reinterpret_cast<const char*>(x.gxp.data()),x.gxp.size());return bool(out)&&!x.gxp.empty();};
 if(!compile_vertex_matrix_path({"position",4,0,0,0},{"texcoord",2,4,14,0},{"transform",0},IrVaryingSemantic::TexCoord,0,0,m)){std::cerr<<m.error<<"\n";return 5;}
 return save("texture.vert.gxp",v)&&save("texture.frag.gxp",f)&&save("matrix.vert.gxp",m)?0:4;
}

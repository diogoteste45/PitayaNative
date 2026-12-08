#include "sample_ir.hpp"
namespace pitaya::gxm {
namespace {
unsigned f(uint64_t w,unsigned shift,unsigned count){return (w>>shift)&((1ull<<count)-1);}
}
std::optional<DependentSample> decode_dependent_sample(const Program& p,uint64_t w){
 if(f(w,59,5)!=28||f(w,56,3)||f(w,53,1)||f(w,42,2)!=1||f(w,37,2)||f(w,35,2)||
    f(w,49,1)||f(w,30,2)!=3||f(w,44,2))return {};
 auto conv=f(w,46,2),lod=f(w,40,2);if((conv!=2&&conv!=3)||(lod!=0&&lod!=3))return {};
 unsigned sa=2*f(w,7,7);auto entry=p.dependentSamplers.find(sa);
 if(entry==p.dependentSamplers.end()||entry->second%4)return {};
 unsigned unit=entry->second/4;if(unit>1)return {};
 for(unsigned j=1;j<4;++j){auto it=p.dependentSamplers.find(sa+j);if(it==p.dependentSamplers.end()||it->second!=entry->second+j)return {};}
 bool declared=false;for(const auto& param:p.parameters)if(param.category==2&&param.resource==unit&&param.arraySize==1)declared=true;
 if(!declared)return {};
 unsigned bank=f(w,34,1),ext=f(w,50,1),coord=f(w,14,7);
 SampleBank cb=ext?(bank?SampleBank::Secondary:SampleBank::Output):(bank?SampleBank::Primary:SampleBank::Temp);
 if(coord>=124)return {};
 unsigned gradient=f(w,0,7),gb=f(w,28,2);
 if(lod==3&&(f(w,48,1)||gradient>=123))return {};
 SampleBank grad=gb==0?SampleBank::Temp:gb==1?SampleBank::Output:gb==2?SampleBank::Primary:SampleBank::Secondary;
 unsigned dst=f(w,21,7);if(dst>124||(!f(w,39,1)&&dst>=124))return {};
 return DependentSample{unit,dst,4,lod,bool(f(w,39,1)),conv==2,{cb,coord*2},{grad,gradient*2}};
}
}

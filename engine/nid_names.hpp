#pragma once
#include <algorithm>
#include <cstdint>
#include <string_view>
namespace pitaya::engine {
struct PublicNid {uint32_t library,nid;const char* libraryName;const char* functionName;};
inline const PublicNid* public_nid(uint32_t library,uint32_t nid){
#if __has_include("../generated/nids/names.inc")
 static constexpr PublicNid names[]={
 #include "../generated/nids/names.inc"
 };
 auto key=(uint64_t(library)<<32)|nid;
 auto it=std::lower_bound(std::begin(names),std::end(names),key,[](const PublicNid& entry,uint64_t k){return ((uint64_t(entry.library)<<32)|entry.nid)<k;});
 return it!=std::end(names)&&it->library==library&&it->nid==nid?it:nullptr;
#else
 (void)library;(void)nid;return nullptr;
#endif
}
}

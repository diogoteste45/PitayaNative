#pragma once
#include "runtime.hpp"
#include "../gxm_vk/draw.hpp"
#include "../gxm_vk/gxp.hpp"
#include "../gxm_vk/secondary_ir.hpp"
#include <map>
#include <set>
#include <array>
#include <optional>
namespace pitaya::hle {
// A deliberately restricted, single-context GXM command capture backend.
// Guest render target memory is not updated; only host presentation is supported.
class Gxm {
 Memory& mem;
 std::mutex mutex;
 uint32_t next=0x10000,context=0,patcher=0,target=0,vs=0,fs=0,stream=0;
 uint32_t width=0,height=0,surface=0,sceneSync=0;
 bool initialized=false,scene=false,ended=false;
 struct InitConfig {uint32_t flags=0,pending=0,callback=0,dataSize=0,parameterBytes=0;};
 InitConfig init;
 bool patcherBusy=false;
 uint32_t patcherUser=0,patcherHostFree=0;
 std::array<uint32_t,6> patcherBuffers{};
 struct Mapping {uint32_t size,attributes,offset;};
 std::array<std::map<uint32_t,Mapping>,3> mappings; // data, vertex USSE, fragment USSE
 std::array<uint32_t,3> nextUsseOffset{0,4096,4096};
 struct ColorSurface {uint32_t address,width,height,stride;};
 std::map<uint32_t,ColorSurface> colorSurfaces;
 struct DepthSurface {uint32_t address,stride,format,layout;float clear=1.f;};
 std::map<uint32_t,DepthSurface> depthSurfaces;
 uint32_t sceneDepth=0,depthCompare=1;bool depthWrite=true;
 std::map<uint32_t,gxm::Program> programs;
 std::map<uint32_t,uint32_t> programAddresses;
 std::map<uint32_t,gxm::Parameter> uniformParameters;
 std::set<uint32_t> matrixPrograms,colorVertices,colorFragments,offsetVertices;
 uint32_t defaultUniform=0,fragmentUniform=0,cullMode=0,stencilRef=0;
 std::array<uint32_t,6> stencil{0x0e000000,0,0,0,255,255};
 struct Ring {uint32_t address=0,size=0,used=0;};
 std::array<Ring,2> uniformRings;
 std::map<uint32_t,uint32_t> uniformSizes;
 uint64_t heartbeatCount=0;
 std::map<uint32_t,std::vector<uint32_t>> vertices,fragments;
 std::map<uint32_t,gxm::Blend> fragmentBlends;
 std::map<uint32_t,gxm::SecondaryUniformPlan> fragmentSecondary;
 std::set<uint32_t> syncs,texturedFragments;
 std::set<uint32_t> dualTextureFragments;
 std::map<uint32_t,uint32_t> strides;
 std::array<uint32_t,4> texture{},texture1{};bool textureBound=false,texture1Bound=false;
 uint32_t word(uint32_t p);
 void put(uint32_t p,uint32_t x);
 uint32_t handle();
public:
 std::function<std::optional<uint32_t>(uint32_t,std::array<uint32_t,4>)> guestCallback;
 std::filesystem::path shaderCache;
 unsigned shaderHits=0,shaderMisses=0;
 gxm::Draw draw;
 std::vector<gxm::Draw> capturedFrames;
 explicit Gxm(Memory& m):mem(m){}
 int32_t invoke(uint32_t nid,std::span<const uint32_t> a);
};
}

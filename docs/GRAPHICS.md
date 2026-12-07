# Graphics milestones

## v0.1.5 — SceDisplay (not GXM)

The original SDK guest writes a 480x272 RGBA framebuffer and calls _sceDisplaySetFrameBuf. Android uploads guest pixels to a Vulkan texture and presents them. [Verified run](https://github.com/diogoteste45/PitayaNative/actions/runs/47789611156).

## v0.1.6 — bounded GXM draw

The SDK assembly calls sceGxmInitialize, CreateContext, CreateRenderTarget, ShaderPatcherCreate/RegisterProgram/CreateVertexProgram/CreateFragmentProgram, ColorSurfaceInit, SyncObjectCreate, SetVertexProgram/SetFragmentProgram/SetVertexStream, BeginScene, Draw, EndScene and DisplayQueueAddEntry. The real AAPCS import bridge captures guest vertex float4 data and uint16 indices, reads constructed original GXP shader containers and decodes the supported VMOV fields/literals to SPIR-V. The Vulkan backend creates vertex/index buffers and shader modules from that draw and calls vkCmdDrawIndexed, submits, presents and waits for the queue. This path does not use the framebuffer texture or the hardcoded diagnostic shader. [First full presentation run](https://github.com/diogoteste45/PitayaNative/actions/runs/47795300460).

Three SDK CTests exercise combined, SceDisplay-only and GXM-only modes. The GXM-only test rejects a SceDisplay call. [CTest evidence](https://github.com/diogoteste45/PitayaNative/actions/runs/47796587628). Android instrumentation separately checks GXM-only presentation and absence of a SceDisplay framebuffer call; all 10 tests passed in [run 47795908566](https://github.com/diogoteste45/PitayaNative/actions/runs/47795908566).

Scope is deliberately one untextured draw, one scene, no callback and no render-target memory writeback. The display queue is a restricted host presentation handoff, not a Vita scheduler. No texture sampling, general ALU/varyings/uniforms, 3D sample, depth/blend/stencil or general GXM lifecycle. Existing persistent Vulkan pipeline cache validates device UUID/header; no persistent translated shader cache yet. The backend uses system Vulkan; not custom Turnip. No ARM64 Android or Adreno device execution proof.

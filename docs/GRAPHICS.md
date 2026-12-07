# Graphics milestone

Android Vulkan triangle diagnostic: Android surface, graphics/present queue, swapchain, render pass, GLSL-to-SPIR-V at build time, graphics pipeline, in-memory pipeline cache and presentation. Success is logged only after submit/present/queue idle. This is not a Vita GXM renderer.

Pending: physical Adreno 610/Turnip test; custom driver loading; resize and continuous render loop; GXP/USSE shader decoding and translation; persistent shader/pipeline cache; actual GXM commands, texture formats, synchronization and framebuffer emulation.

## Engine milestone

The diagnostic uses a real sampled 2x2 RGBA texture, staging buffer, image barriers, descriptor/sampler and GLSL SPIR-V. Pipeline cache data is persisted and header/UUID validated before reuse. The separate GXP parser reads bounded version-1 headers, instruction words and parameter records; it does not decode USSE or translate to SPIR-V. Format offsets were checked against [Vita3K GXM type declarations](https://github.com/Vita3K/Vita3K/blob/master/vita3k/gxm/include/gxm/types.h); implementation is independent. Vulkan diagnostic success is written to the exportable engine log after presentation. It uses system Vulkan, not custom Turnip.

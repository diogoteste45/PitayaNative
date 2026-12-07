.syntax unified
.arm
.fpu neon
.text
.align 2
.global module_start
.type module_start,%function
nop
module_start:
  push {r4-r6,lr}
  sub sp,sp,#8
  mov r5,r0
  cmp r5,#3
  beq sdk_audio_only
  cmp r5,#7
  beq sdk_input_only
  mov r0,#0
  mov r1,#0
  mov r2,#1
  mov r3,#1
  str r0,[sp]
  bl _sceKernelCreateSema
  mov r4,r0
  cmp r0,#0
  blt fail
  mov r1,#1
  mov r2,sp
  bl _sceKernelWaitSema
  cmp r0,#0
  bne fail
  mov r0,r4
  bl sceKernelDeleteSema
  cmp r0,#0
  bne fail
  mov r0,#0
  bl sceKernelDelayThread
  bl sceKernelGetSystemTimeWide
  bl integer_probe
  cmp r0,#0
  bne fail
  bl fp_probe
  cmp r0,#0
  bne fail
  bl thread_probe
  cmp r0,#0
  bne fail
  cmp r5,#1
  beq sdk_display_only
  cmp r5,#4
  beq sdk_quad_only
  cmp r5,#5
  beq sdk_quad_only
  cmp r5,#6
  beq sdk_quad_only
  cmp r5,#8
  beq sdk_quad_only
  cmp r5,#9
  beq sdk_quad_only
  bl gxm_probe
  cmp r0,#0
  bne fail
  cmp r5,#2
  beq sdk_success
sdk_display_only:
  ldr r0,=framebuffer
  ldr r1,=0xffa020f0
  ldr r2,=69632
fill_top:
  str r1,[r0]
  add r0,r0,#4
  subs r2,r2,#1
  bne fill_top
  ldr r1,=0xff50d060
  ldr r2,=69632
fill_bottom:
  str r1,[r0]
  add r0,r0,#4
  subs r2,r2,#1
  bne fill_bottom
  ldr r0,=frame_desc
  mov r1,#1
  mov r2,#0
  bl _sceDisplaySetFrameBuf
  cmp r0,#0
  bne fail
  b sdk_success
sdk_quad_only:
  bl quad_probe
  cmp r0,#0
  bne fail
  b sdk_success
sdk_input_only:
  bl input_probe
  cmp r0,#0
  bne fail
  b sdk_success
sdk_audio_only:
  bl audio_probe
  cmp r0,#0
  bne fail
sdk_success:
  mov r0,#0
  b done
fail:
  mov r0,#99
done:
  add sp,sp,#8
  pop {r4-r6,pc}
.size module_start,.-module_start

 .align 2
integer_probe:
  push {r4-r7,lr}
  sub sp,sp,#20
  movw r1,#0x80fe
  movt r1,#0x1234
  strh r1,[sp]
  ldrsh r2,[sp]
  sxth r3,r1
  cmp r2,r3
  bne int_fail
  ldrsb r2,[sp]
  sxtb r3,r1
  cmp r2,r3
  bne int_fail
  ldrh r2,[sp]
  uxth r3,r1
  cmp r2,r3
  bne int_fail
  rev r2,r1
  rev r2,r2
  cmp r1,r2
  bne int_fail
  rbit r2,r1
  rbit r2,r2
  cmp r1,r2
  bne int_fail
  clz r2,r1
  cmp r2,#3
  bne int_fail
  ubfx r2,r1,#16,#8
  cmp r2,#0x34
  bne int_fail
  mov r2,#0
  bfi r2,r1,#8,#8
  ubfx r3,r2,#8,#8
  cmp r3,#0xfe
  bne int_fail
  bfc r2,#8,#8
  cmp r2,#0
  bne int_fail
  mov r2,#3
  mov r3,#7
  umull r4,r5,r2,r3
  cmp r4,#21
  bne int_fail
  cmp r5,#0
  bne int_fail
  mla r4,r2,r3,r2
  cmp r4,#24
  bne int_fail
  strd r2,r3,[sp,#8]
  ldrd r4,r5,[sp,#8]
  cmp r4,r2
  bne int_fail
  cmp r5,r3
  bne int_fail
  add r6,sp,#16
  stmdb r6!,{r2,r3}
  ldmia r6!,{r4,r5}
  cmp r4,r2
  bne int_fail
  cmp r5,r3
  bne int_fail
  mov r1,#3
  mov r2,#5
  cmp r1,r1
  adcs r3,r1,r2
  cmp r3,#9
  bne int_fail
  cmp r1,r1
  sbcs r3,r2,r1
  cmp r3,#2
  bne int_fail
  and r3,r1,r2
  cmp r3,#1
  bne int_fail
  eor r3,r1,r2
  cmp r3,#6
  bne int_fail
  mov r1,#255
  ssat r3,#8,r1
  cmp r3,#127
  bne int_fail
  usat r3,#4,r1
  cmp r3,#15
  bne int_fail
  mov r1,#5
  rsbs r3,r1,#0
  cmn r3,r1
  bne int_fail
  mov r2,#4
  mov r3,#77
  str r3,[sp,r2]
  ldr r0,[sp,r2]
  cmp r0,#77
  bne int_fail
  mov r2,#1
  ldr r0,[sp,r2,lsl #2]
  cmp r0,#77
  bne int_fail
  bl thumb_branch_probe
  cmp r0,#42
  bne int_fail
  mov r0,#0
  b int_done
int_fail:
  mov r0,#97
int_done:
  add sp,sp,#20
  pop {r4-r7,pc}
 .align 2
.thumb
.thumb_func
thumb_branch_probe:
  movs r0,#0
  cbz r0,1f
  movs r0,#99
  bx lr
1:
  movs r0,#1
  cbnz r0,2f
  movs r0,#99
  bx lr
2:
  movs r0,#42
  bx lr
.arm
 .align 2
fp_probe:
  sub sp,sp,#16
  mov r0,#3
  vmov s0,r0
  vcvt.f32.s32 s0,s0
  mov r0,#4
  vmov s1,r0
  vcvt.f32.s32 s1,s1
  vmul.f32 s2,s0,s1
  vadd.f32 s2,s2,s1
  vsqrt.f32 s2,s2
  vcmp.f32 s2,s1
  vmrs APSR_nzcv,fpscr
  bne fp_fail
  vcvt.s32.f32 s3,s2
  vmov r0,s3
  cmp r0,#4
  bne fp_fail
  vstr s2,[sp]
  vldr s4,[sp]
  vcmp.f32 s4,s1
  vmrs APSR_nzcv,fpscr
  bne fp_fail
  mov r0,#3
  vdup.32 q0,r0
  mov r0,#7
  vdup.32 q1,r0
  vadd.i32 q2,q0,q1
  vmul.i32 q2,q2,q0
  vst1.32 {d4,d5},[sp]
  ldr r0,[sp,#12]
  cmp r0,#30
  bne fp_fail
  vld1.32 {d0,d1},[sp]
  vadd.i32 q1,q0,q0
  vst1.32 {d2,d3},[sp]
  ldr r0,[sp,#8]
  cmp r0,#60
  bne fp_fail
  mov r0,#3
  vdup.8 q0,r0
  mov r0,#7
  vdup.8 q1,r0
  vext.8 q2,q0,q1,#8
  vst1.8 {d4,d5},[sp]
  ldrb r0,[sp,#7]
  cmp r0,#3
  bne fp_fail
  ldrb r0,[sp,#8]
  cmp r0,#7
  bne fp_fail
  vzip.8 q0,q1
  vst1.8 {d0,d1},[sp]
  ldrb r0,[sp,#1]
  cmp r0,#7
  bne fp_fail
  ldrb r0,[sp,#2]
  cmp r0,#3
  bne fp_fail
  mov r0,#0
  b fp_done
fp_fail:
  mov r0,#96
fp_done:
  add sp,sp,#16
  bx lr
 .align 2
thread_probe:
  push {r4,lr}
  sub sp,sp,#16
  ldr r0,=worker_name
  ldr r1,=worker
  mov r2,#64
  mov r3,#16384
  mov r4,#0
  str r4,[sp]
  str r4,[sp,#4]
  str r4,[sp,#8]
  bl sceKernelCreateThread
  cmp r0,#0
  blt th_fail
  mov r4,r0
  mov r1,#0
  mov r2,#0
  bl sceKernelStartThread
  cmp r0,#0
  bne th_fail
  mov r0,r4
  add r1,sp,#12
  mov r2,#0
  bl sceKernelWaitThreadEnd
  cmp r0,#0
  bne th_fail
  ldr r0,[sp,#12]
  cmp r0,#42
  bne th_fail
  mov r0,r4
  bl sceKernelDeleteThread
  cmp r0,#0
  bne th_fail
  mov r0,#0
  b th_done
th_fail:
  mov r0,#95
th_done:
  add sp,sp,#16
  pop {r4,pc}
worker:
  push {r4,lr}
  mov r0,#42
  bl sceKernelExitThread
  mov r0,#99
  pop {r4,pc}

.align 2
gxm_probe:
  push {r4,lr}
  sub sp,sp,#24
  ldr r0,=gxm_init
  bl sceGxmInitialize
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_context_params
  ldr r1,=gxm_context
  bl sceGxmCreateContext
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_rt_params
  ldr r1,=gxm_rt
  bl sceGxmCreateRenderTarget
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_patcher_params
  ldr r1,=gxm_patcher
  bl sceGxmShaderPatcherCreate
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=gxp_vertex
  ldr r2,=gxm_vid
  bl sceGxmShaderPatcherRegisterProgram
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=gxp_fragment
  ldr r2,=gxm_fid
  bl sceGxmShaderPatcherRegisterProgram
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=gxm_vid
  ldr r1,[r1]
  ldr r2,=gxm_attribute
  ldr r3,=1
  ldr r4,=gxm_stream
  str r4,[sp,#0]
  ldr r4,=1
  str r4,[sp,#4]
  ldr r4,=gxm_vp
  str r4,[sp,#8]
  bl sceGxmShaderPatcherCreateVertexProgram
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=gxm_fid
  ldr r1,[r1]
  ldr r2,=1
  ldr r3,=0
  ldr r4,=0
  str r4,[sp,#0]
  ldr r4,=0
  str r4,[sp,#4]
  ldr r4,=gxm_fp
  str r4,[sp,#8]
  bl sceGxmShaderPatcherCreateFragmentProgram
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_surface
  ldr r1,=0
  ldr r2,=0
  ldr r3,=0
  ldr r4,=0
  str r4,[sp,#0]
  ldr r4,=480
  str r4,[sp,#4]
  ldr r4,=272
  str r4,[sp,#8]
  ldr r4,=480
  str r4,[sp,#12]
  ldr r4,=framebuffer
  str r4,[sp,#16]
  bl sceGxmColorSurfaceInit
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_sync_old
  bl sceGxmSyncObjectCreate
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_sync_new
  bl sceGxmSyncObjectCreate
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=gxm_vp
  ldr r1,[r1]
  bl sceGxmSetVertexProgram
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=gxm_fp
  ldr r1,[r1]
  bl sceGxmSetFragmentProgram
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=gxm_vertices
  bl sceGxmSetVertexStream
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=gxm_rt
  ldr r2,[r2]
  ldr r3,=0
  ldr r4,=0
  str r4,[sp,#0]
  ldr r4,=gxm_sync_new
  ldr r4,[r4]
  str r4,[sp,#4]
  ldr r4,=gxm_surface
  str r4,[sp,#8]
  ldr r4,=0
  str r4,[sp,#12]
  bl sceGxmBeginScene
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=0
  ldr r3,=gxm_indices
  ldr r4,=3
  str r4,[sp,#0]
  bl sceGxmDraw
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=0
  bl sceGxmEndScene
  cmp r0,#0
  bne gxm_fail
  ldr r0,=gxm_sync_old
  ldr r0,[r0]
  ldr r1,=gxm_sync_new
  ldr r1,[r1]
  ldr r2,=0
  bl sceGxmDisplayQueueAddEntry
  cmp r0,#0
  bne gxm_fail
  mov r0,#0
  b gxm_done
gxm_fail:
  mov r0,#94
gxm_done:
  add sp,sp,#24
  pop {r4,pc}
.align 2
quad_probe:
  push {r4,r6,r7,lr}
  sub sp,sp,#24
  ldr r0,=gxm_init
  bl sceGxmInitialize
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_context_params
  ldr r1,=gxm_context
  bl sceGxmCreateContext
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_rt_params
  ldr r1,=gxm_rt
  bl sceGxmCreateRenderTarget
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_patcher_params
  ldr r1,=gxm_patcher
  bl sceGxmShaderPatcherCreate
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  cmp r5,#6
  ldreq r1,=matrix_vertex
  ldrne r1,=quad_vertex
  ldr r2,=gxm_vid
  bl sceGxmShaderPatcherRegisterProgram
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=quad_fragment
  ldr r2,=gxm_fid
  bl sceGxmShaderPatcherRegisterProgram
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=gxm_vid
  ldr r1,[r1]
  cmp r5,#6
  ldreq r2,=matrix_attributes
  ldrne r2,=quad_attributes
  ldr r3,=2
  ldr r4,=quad_stream
  str r4,[sp,#0]
  ldr r4,=1
  str r4,[sp,#4]
  ldr r4,=gxm_vp
  str r4,[sp,#8]
  bl sceGxmShaderPatcherCreateVertexProgram
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_patcher
  ldr r0,[r0]
  ldr r1,=gxm_fid
  ldr r1,[r1]
  ldr r2,=1
  ldr r3,=0
  ldr r4,=0
  str r4,[sp,#0]
  ldr r4,=0
  str r4,[sp,#4]
  ldr r4,=gxm_fp
  str r4,[sp,#8]
  bl sceGxmShaderPatcherCreateFragmentProgram
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_surface
  ldr r1,=0
  ldr r2,=0
  ldr r3,=0
  ldr r4,=0
  str r4,[sp,#0]
  ldr r4,=480
  str r4,[sp,#4]
  ldr r4,=272
  str r4,[sp,#8]
  ldr r4,=480
  str r4,[sp,#12]
  ldr r4,=framebuffer
  str r4,[sp,#16]
  bl sceGxmColorSurfaceInit
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_sync_old
  bl sceGxmSyncObjectCreate
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_sync_new
  bl sceGxmSyncObjectCreate
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=gxm_vp
  ldr r1,[r1]
  bl sceGxmSetVertexProgram
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=gxm_fp
  ldr r1,[r1]
  bl sceGxmSetFragmentProgram
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  cmp r5,#5
  ldrge r2,=cube_vertices
  ldrlt r2,=quad_vertices
  bl sceGxmSetVertexStream
  cmp r5,#8
  bge quad_pvrtc
  ldr r0,=quad_texture
  ldr r1,=quad_pixels
  ldr r2,=0x0c000000
  ldr r3,=2
  mov r4,#2
  str r4,[sp,#0]
  mov r4,#1
  str r4,[sp,#4]
  bl sceGxmTextureInitLinear
  b quad_texture_done
quad_pvrtc:
  ldr r0,=quad_texture
  cmp r5,#8
  ldreq r1,=pvrtc2_pixels
  ldrne r1,=pvrtc4_pixels
  ldreq r2,=0x80000000
  ldrne r2,=0x81000000
  moveq r3,#16
  movne r3,#8
  mov r4,#8
  str r4,[sp,#0]
  mov r4,#1
  str r4,[sp,#4]
  bl sceGxmTextureInitSwizzled
quad_texture_done:
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  mov r1,#0
  ldr r2,=quad_texture
  bl sceGxmSetFragmentTexture
  cmp r0,#0
  bne quad_fail
  cmp r5,#5
  blt quad_no_depth
  ldr r0,=cube_depth
  ldr r1,=0x00044000
  mov r2,#0
  ldr r3,=480
  ldr r4,=cube_depth_data
  str r4,[sp]
  mov r4,#0
  str r4,[sp,#4]
  bl sceGxmDepthStencilSurfaceInit
  cmp r0,#0
  bne quad_fail
  ldr r0,=cube_depth
  ldr r1,=0x3f800000
  bl sceGxmDepthStencilSurfaceSetBackgroundDepth
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0x00400000
  bl sceGxmSetFrontDepthFunc
  ldr r0,=gxm_context
  ldr r0,[r0]
  mov r1,#0
  bl sceGxmSetFrontDepthWriteEnable
quad_no_depth:
  mov r6,#0
  ldr r7,=rotation_matrices
  cmp r5,#6
  bne quad_frame
  ldr r0,=matrix_vertex
  ldr r1,=matrix_name
  bl sceGxmProgramFindParameterByName
  cmp r0,#0
  beq quad_fail
  ldr r1,=matrix_parameter
  str r0,[r1]
quad_frame:
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=gxm_rt
  ldr r2,[r2]
  ldr r3,=0
  ldr r4,=0
  str r4,[sp,#0]
  ldr r4,=gxm_sync_new
  ldr r4,[r4]
  str r4,[sp,#4]
  ldr r4,=gxm_surface
  str r4,[sp,#8]
  cmp r5,#5
  ldrge r4,=cube_depth
  movlt r4,#0
  str r4,[sp,#12]
  bl sceGxmBeginScene
  cmp r0,#0
  bne quad_fail
  cmp r5,#6
  bne quad_draw
  ldr r0,=matrix_uniform
  ldr r1,=matrix_parameter
  ldr r1,[r1]
  mov r2,#0
  mov r3,#16
  str r7,[sp]
  bl sceGxmSetUniformDataF
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=matrix_uniform
  bl sceGxmSetVertexDefaultUniformBuffer
  cmp r0,#0
  bne quad_fail
quad_draw:
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=0
  cmp r5,#5
  ldrge r3,=cube_indices
  ldrlt r3,=quad_indices
  movge r4,#36
  movlt r4,#6
  str r4,[sp,#0]
  bl sceGxmDraw
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_context
  ldr r0,[r0]
  ldr r1,=0
  ldr r2,=0
  bl sceGxmEndScene
  cmp r0,#0
  bne quad_fail
  ldr r0,=gxm_sync_old
  ldr r0,[r0]
  ldr r1,=gxm_sync_new
  ldr r1,[r1]
  ldr r2,=0
  bl sceGxmDisplayQueueAddEntry
  cmp r0,#0
  bne quad_fail
  cmp r5,#6
  bne quad_frames_done
  add r7,r7,#64
  add r6,r6,#1
  cmp r6,#12
  blt quad_frame
quad_frames_done:
  mov r0,#0
  b quad_done
quad_fail:
  mov r0,#94
quad_done:
  add sp,sp,#24
  pop {r4,r6,r7,pc}
 .align 2
input_probe:
  push {r4,lr}
  mov r0,#0
  ldr r1,=input_ctrl
  mov r2,#1
  bl sceCtrlPeekBufferPositive
  cmp r0,#1
  bne input_fail
  ldr r0,=input_ctrl
  ldr r0,[r0,#8]
  tst r0,#0x4000
  ldreq r4,=0xff0000ff
  ldrne r4,=0xff00ff00
  mov r0,#0
  mov r1,#1
  bl sceTouchSetSamplingState
  cmp r0,#0
  bne input_fail
  mov r0,#0
  ldr r1,=input_touch
  mov r2,#1
  bl sceTouchPeek
  cmp r0,#1
  bne input_fail
  ldr r0,=input_touch
  ldr r0,[r0,#12]
  cmp r0,#0
  ldrne r4,=0xffff0000
  ldr r0,=framebuffer
  ldr r1,=139264
input_fill:
  str r4,[r0]
  add r0,r0,#4
  subs r1,r1,#1
  bne input_fill
  ldr r0,=frame_desc
  mov r1,#1
  mov r2,#0
  bl _sceDisplaySetFrameBuf
  pop {r4,pc}
input_fail:
  mov r0,#1
  pop {r4,pc}
.align 2
audio_probe:
  push {r4,lr}
  mov r0,#0
  mov r1,#64
  ldr r2,=48000
  mov r3,#1
  bl sceAudioOutOpenPort
  cmp r0,#0
  blt audio_fail
  mov r4,r0
  ldr r1,=audio_pcm
  bl sceAudioOutOutput
  cmp r0,#0
  bne audio_fail
  mov r0,r4
  mov r1,#0
  bl sceAudioOutOutput
  cmp r0,#0
  bne audio_fail
  mov r0,r4
  bl sceAudioOutReleasePort
  pop {r4,pc}
audio_fail:
  mov r0,#1
  pop {r4,pc}
.ltorg
.data
.balign 4
audio_pcm:
  .hword 0,0
  .hword 1960,-1960
  .hword 3902,-3902
  .hword 5806,-5806
  .hword 7654,-7654
  .hword 9428,-9428
  .hword 11111,-11111
  .hword 12688,-12688
  .hword 14142,-14142
  .hword 15460,-15460
  .hword 16629,-16629
  .hword 17638,-17638
  .hword 18478,-18478
  .hword 19139,-19139
  .hword 19616,-19616
  .hword 19904,-19904
  .hword 20000,-20000
  .hword 19904,-19904
  .hword 19616,-19616
  .hword 19139,-19139
  .hword 18478,-18478
  .hword 17638,-17638
  .hword 16629,-16629
  .hword 15460,-15460
  .hword 14142,-14142
  .hword 12688,-12688
  .hword 11111,-11111
  .hword 9428,-9428
  .hword 7654,-7654
  .hword 5806,-5806
  .hword 3902,-3902
  .hword 1960,-1960
  .hword 0,0
  .hword -1960,1960
  .hword -3902,3902
  .hword -5806,5806
  .hword -7654,7654
  .hword -9428,9428
  .hword -11111,11111
  .hword -12688,12688
  .hword -14142,14142
  .hword -15460,15460
  .hword -16629,16629
  .hword -17638,17638
  .hword -18478,18478
  .hword -19139,19139
  .hword -19616,19616
  .hword -19904,19904
  .hword -20000,20000
  .hword -19904,19904
  .hword -19616,19616
  .hword -19139,19139
  .hword -18478,18478
  .hword -17638,17638
  .hword -16629,16629
  .hword -15460,15460
  .hword -14142,14142
  .hword -12688,12688
  .hword -11111,11111
  .hword -9428,9428
  .hword -7654,7654
  .hword -5806,5806
  .hword -3902,3902
  .hword -1960,1960
.balign 4
worker_name: .asciz "pitaya-worker"
.align 2
.align 2
frame_desc:
  .word 24, framebuffer, 512, 0, 480, 272
.bss
.balign 256
framebuffer:
  .space 557056

.data
.balign 4
gxm_init: .word 0,1,0,0,0x40000
gxm_context_params: .word gxm_ring0,2048,gxm_ring1,2048,gxm_ring2,2048,gxm_ring3,2048,gxm_ring4,2048,0
gxm_rt_params: .word 0
  .hword 480,272,1,0
  .word 0,-1
gxm_patcher_params: .word 0,0,0,0,0,gxm_ring5,2048,0,0,gxm_ring6,2048,0,0,0,gxm_ring7,2048,0
gxm_attribute: .hword 0,0
  .byte 9,4
  .hword 0
gxm_stream: .hword 16,0
gxm_vertices: .float -0.75,0.6,0,1, 0.75,0.6,0,1, 0,-0.75,0,1
gxm_indices: .hword 0,1,2
.balign 4
gxp_vertex:
  .byte 71,88,80,0,1,4,0,0,216,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,1,0,0,0,140,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,3,0,0,0
  .byte 92,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,7,68,250,0,0,0,131,33,21,128,56,0,0,32,160
  .byte 0,80,39,251,16,0,0,0,0,4,0,0,1,0,0,0
  .byte 0,0,0,0,112,111,115,105,116,105,111,110,0,0,0,0
  .byte 0,0,0,0,0,0,0,0
.balign 4
gxp_fragment:
  .byte 71,88,80,0,1,4,0,0,188,0,0,0,0,0,0,0
  .byte 0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0
  .byte 92,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 2,0,0,0,56,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
  .byte 0,7,68,250,0,0,0,197,34,4,132,56,0,0,0,0
  .byte 0,60,0,56,1,0,0,0,0,52,0,60
.bss
.balign 256
gxm_context: .space 4
gxm_rt: .space 4
gxm_patcher: .space 4
gxm_vid: .space 4
gxm_fid: .space 4
gxm_vp: .space 4
gxm_fp: .space 4
gxm_sync_old: .space 4
gxm_sync_new: .space 4
gxm_surface: .space 48
.balign 256
gxm_ring0: .space 2048
gxm_ring1: .space 2048
gxm_ring2: .space 2048
gxm_ring3: .space 2048
gxm_ring4: .space 2048
gxm_ring5: .space 2048
gxm_ring6: .space 2048
gxm_ring7: .space 2048

.data
.balign 4
quad_attributes:
  .hword 0,0
  .byte 9,4
  .hword 0
  .hword 0,16
  .byte 9,2
  .hword 4
quad_stream: .hword 24,0
quad_vertices:
  .float -1,-1,0,1,0,0
  .float 1,-1,0,1,1,0
  .float 1,1,0,1,1,1
  .float -1,1,0,1,0,1
quad_indices: .hword 0,1,2,0,2,3
.balign 16
quad_pixels:
  .word 0xff0000ff,0xff00ff00
  .space 24
  .word 0xffff0000,0xffffffff
  .space 24
.balign 4
quad_vertex:
  .incbin "generated/sdk/texture.vert.gxp"
.balign 4
quad_fragment:
  .incbin "generated/sdk/texture.frag.gxp"
.bss
.balign 16
quad_texture: .space 16

.data
.balign 4
# Original PVRTC1 words: A opaque red, B opaque blue. Select B in 2bpp
# and A in 4bpp; the four words are identical, so the exact RGBA oracle is simple.
pvrtc2_pixels:
  .rept 4
  .word 0xffffffff,0x801ffc00
  .endr
pvrtc4_pixels:
  .rept 4
  .word 0x00000000,0x801ffc00
  .endr
.balign 4
cube_vertices:
  .float -0.7264672,-0.4600639,0.3322794,1.0000000,0.2500000,0.2500000
  .float 0.2779307,-0.3447539,0.1549544,1.0000000,0.2500000,0.2500000
  .float 0.2779307,0.7182751,0.2706406,1.0000000,0.2500000,0.2500000
  .float -0.7264672,0.6029651,0.4479656,1.0000000,0.2500000,0.2500000
  .float -0.2779307,-0.7182751,0.7293594,1.0000000,0.7500000,0.2500000
  .float -0.7264672,-0.4600639,0.3322794,1.0000000,0.7500000,0.2500000
  .float -0.7264672,0.6029651,0.4479656,1.0000000,0.7500000,0.2500000
  .float -0.2779307,0.3447539,0.8450456,1.0000000,0.7500000,0.2500000
  .float 0.2779307,-0.3447539,0.1549544,1.0000000,0.7500000,0.7500000
  .float 0.7264672,-0.6029651,0.5520344,1.0000000,0.7500000,0.7500000
  .float 0.7264672,0.4600639,0.6677206,1.0000000,0.7500000,0.7500000
  .float 0.2779307,0.7182751,0.2706406,1.0000000,0.7500000,0.7500000
  .float -0.2779307,-0.7182751,0.7293594,1.0000000,0.7500000,0.2500000
  .float 0.7264672,-0.6029651,0.5520344,1.0000000,0.7500000,0.2500000
  .float 0.2779307,-0.3447539,0.1549544,1.0000000,0.7500000,0.2500000
  .float -0.7264672,-0.4600639,0.3322794,1.0000000,0.7500000,0.2500000
  .float -0.7264672,0.6029651,0.4479656,1.0000000,0.7500000,0.7500000
  .float 0.2779307,0.7182751,0.2706406,1.0000000,0.7500000,0.7500000
  .float 0.7264672,0.4600639,0.6677206,1.0000000,0.7500000,0.7500000
  .float -0.2779307,0.3447539,0.8450456,1.0000000,0.7500000,0.7500000
  .float 0.7264672,-0.6029651,0.5520344,1.0000000,0.2500000,0.7500000
  .float -0.2779307,-0.7182751,0.7293594,1.0000000,0.2500000,0.7500000
  .float -0.2779307,0.3447539,0.8450456,1.0000000,0.2500000,0.7500000
  .float 0.7264672,0.4600639,0.6677206,1.0000000,0.2500000,0.7500000
cube_indices:
  .hword 0,1,2,0,2,3
  .hword 4,5,6,4,6,7
  .hword 8,9,10,8,10,11
  .hword 12,13,14,12,14,15
  .hword 16,17,18,16,18,19
  .hword 20,21,22,20,22,23
.bss
.balign 4
cube_depth: .space 20
.balign 256
cube_depth_data: .space 522240

.data
.balign 4
matrix_attributes:
  .hword 0,0
  .byte 9,3
  .hword 0
  .hword 0,16
  .byte 9,2
  .hword 4
matrix_name: .asciz "transform"
.balign 4
matrix_vertex:
  .incbin "generated/sdk/matrix.vert.gxp"
.balign 4
rotation_matrices:
  .float 1.00000000,0.00000000,0.00000000,0.00000000
  .float 0.00000000,1.00000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float 0.86602540,-0.50000000,0.00000000,0.00000000
  .float 0.50000000,0.86602540,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float 0.50000000,-0.86602540,0.00000000,0.00000000
  .float 0.86602540,0.50000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float 0.00000000,-1.00000000,0.00000000,0.00000000
  .float 1.00000000,0.00000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float -0.50000000,-0.86602540,0.00000000,0.00000000
  .float 0.86602540,-0.50000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float -0.86602540,-0.50000000,0.00000000,0.00000000
  .float 0.50000000,-0.86602540,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float -1.00000000,-0.00000000,0.00000000,0.00000000
  .float 0.00000000,-1.00000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float -0.86602540,0.50000000,0.00000000,0.00000000
  .float -0.50000000,-0.86602540,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float -0.50000000,0.86602540,0.00000000,0.00000000
  .float -0.86602540,-0.50000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float -0.00000000,1.00000000,0.00000000,0.00000000
  .float -1.00000000,-0.00000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float 0.50000000,0.86602540,0.00000000,0.00000000
  .float -0.86602540,0.50000000,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
  .float 0.86602540,0.50000000,0.00000000,0.00000000
  .float -0.50000000,0.86602540,0.00000000,0.00000000
  .float 0.00000000,0.00000000,1.00000000,0.00000000
  .float 0.00000000,0.00000000,0.00000000,1.00000000
.bss
.balign 16
matrix_uniform: .space 64
matrix_parameter: .space 4

.bss
.balign 8
input_ctrl: .space 32
input_touch: .space 144

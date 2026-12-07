.syntax unified
.arm
.text
.align 2
.global module_start
.type module_start,%function
nop
module_start:
  push {r4,lr}
  sub sp,sp,#8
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
  mov r0,#0
  b done
fail:
  mov r0,#99
done:
  add sp,sp,#8
  pop {r4,pc}
.size module_start,.-module_start

.ltorg
.data
.align 2
frame_desc:
  .word 24, framebuffer, 512, 0, 480, 272
.bss
.balign 256
framebuffer:
  .space 557056

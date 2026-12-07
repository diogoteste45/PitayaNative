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
  bl integer_probe
  cmp r0,#0
  bne fail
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
  mov r0,#0
  b int_done
int_fail:
  mov r0,#97
int_done:
  add sp,sp,#20
  pop {r4-r7,pc}
.ltorg
.data
.align 2
frame_desc:
  .word 24, framebuffer, 512, 0, 480, 272
.bss
.balign 256
framebuffer:
  .space 557056

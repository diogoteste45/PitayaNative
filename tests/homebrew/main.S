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
  mov r0,#0
  b done
fail:
  mov r0,#99
done:
  add sp,sp,#8
  pop {r4,pc}
.size module_start,.-module_start

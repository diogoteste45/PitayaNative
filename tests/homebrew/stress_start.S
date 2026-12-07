.syntax unified
.arm
.text
.align 2
nop
.global module_start
.type module_start,%function
module_start:
  b stress_main
.size module_start,.-module_start

.syntax unified
.arm
.text
.align 2
nop
.global module_start
.type module_start,%function
module_start:
  b abi_probe
.size module_start,.-module_start

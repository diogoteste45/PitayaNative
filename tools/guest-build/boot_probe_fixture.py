#!/usr/bin/env python3
"""Produce two original ARM ELF files: a non-faulting prefetch and a real trap."""
import pathlib, struct, sys
root=pathlib.Path(sys.argv[1])
root.mkdir(parents=True)
def emit(name,words):
    b=bytearray(96+4*len(words))
    b[:7]=b"\x7fELF\x01\x01\x01"
    for off,value,width in [(16,2,2),(18,40,2),(20,1,4),(24,0x1000,4),(28,52,4),(40,52,2),(42,32,2),(44,1,2),(52,1,4),(56,96,4),(60,0x1000,4),(68,4*len(words),4),(72,4*len(words),4),(76,5,4)]:
        b[off:off+width]=value.to_bytes(width,"little")
    struct.pack_into("<"+"I"*len(words),b,96,*words)
    (root/name).write_bytes(b)
# MVN r0,#15; PLD [r0]; MOV r0,#42; BX LR
emit("prefetch.elf",[0xe3e0000f,0xf5d0f000,0xe3a0002a,0xe12fff1e])
# BKPT #0
emit("trap.elf",[0xe1200070])

#!/usr/bin/env python3
"""Fixed original A32 fixture; never accepts a dump or arbitrary opcodes."""
import pathlib, struct, sys
b=bytearray(128)
def w(p,v,n=4): b[p:p+n]=v.to_bytes(n,'little')
b[:7]=b'\x7fELF\x01\x01\x01'
for p,v,n in [(16,2,2),(18,40,2),(20,1,4),(24,0x1000,4),(28,52,4),(40,52,2),(42,32,2),(44,1,2),(52,1,4),(56,96,4),(60,0x1000,4),(68,20,4),(72,20,4),(76,5,4)]: w(p,v,n)
# MOV r0,#7; MOV r1,#4; MOV r2,#3; MLS r0,r1,r2,r0; BX LR.
for i,v in enumerate([0xe3a00007,0xe3a01004,0xe3a02003,0xe0600291,0xe12fff1e]): w(96+4*i,v)
pathlib.Path(sys.argv[1]).write_bytes(b)

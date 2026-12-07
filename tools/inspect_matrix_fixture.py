#!/usr/bin/env python3
# Observe original SDK fixture bytes without importing external implementation.
import struct,sys
from pathlib import Path
b=Path(sys.argv[1]).read_bytes()
u=lambda p:struct.unpack_from("<I",b,p)[0]
print("MATRIX GXP",b[:156].hex())
for n,o in [(60,64),(68,72)]:
 p=o+u(o)
 print("MATRIX words",n,[f"{struct.unpack_from('<Q',b,p+i*8)[0]:016x}" for i in range(u(n))])
for i in range(u(36)):
 p=40+u(40)+i*16
 name=p+struct.unpack_from("<i",b,p)[0]
 print("MATRIX parameter",b[name:b.index(0,name)].decode(),b[p:p+16].hex())
if u(44):
 p=44+u(44)
 print("MATRIX interface",b[p:p+32].hex())

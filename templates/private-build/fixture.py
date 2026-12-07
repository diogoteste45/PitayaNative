#!/usr/bin/env python3
"""Create an original tiny ARM executable; never reads an external input."""
import struct, pathlib, sys
b=bytearray(128)
def w(off,val,size=4): b[off:off+size]=val.to_bytes(size,'little')
w(0,0x464c457f); b[4:7]=bytes([1,1,1])
for off,val,size in [(16,2,2),(18,40,2),(20,1,4),(24,0x1000,4),(28,52,4),(40,52,2),(42,32,2),(44,1,2),(52,1,4),(56,96,4),(60,0x1000,4),(68,8,4),(72,8,4),(76,5,4),(96,0xe3a0002a,4),(100,0xe12fff1e,4)]: w(off,val,size)
pathlib.Path(sys.argv[1]).write_bytes(b)

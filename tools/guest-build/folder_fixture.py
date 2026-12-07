#!/usr/bin/env python3
"""Only synthetic folder metadata; never reads an existing asset."""
import pathlib, struct, sys
root=pathlib.Path(sys.argv[1])
for name in ("data","sce_sys","sce_pfs"):
    (root/name).mkdir(parents=True,exist_ok=True)
(root/"data"/"fixture.txt").write_text("original synthetic folder",encoding="ascii")
keys=b"TITLE\0TITLE_ID\0"
values=b"Pitaya\0\0TEST00001\0"
header=struct.pack("<5I",0x46535000,0x101,52,72,2)
table=struct.pack("<HHIII",0,0x204,7,8,0)+struct.pack("<HHIII",6,0x204,10,12,8)
(root/"sce_sys"/"param.sfo").write_bytes(header+table+keys+b"\0"*(20-len(keys))+values)
(root/".pfs-present").write_text("1",encoding="ascii")

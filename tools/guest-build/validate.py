#!/usr/bin/env python3
"""Local input validation; no paths, digest, content or names printed."""
import hashlib, pathlib, sys
def validate(src, receipt):
    path=pathlib.Path(src)
    if not path.is_file() or path.is_symlink() or not 52<=path.stat().st_size<=256*1024*1024:
        raise ValueError("size")
    with path.open("rb") as f:
        h=f.read(128)
        if h[:4] not in (b"SCE\0",b"\x7fELF"):
            raise ValueError("unknown_header")
        if h[:4]==b"SCE\0":
            if len(h)<128 or int.from_bytes(h[4:8],"little")!=3 or int.from_bytes(h[10:12],"little")!=1:
                raise ValueError("SELF")
            offset=int.from_bytes(h[64:72],"little")
            if offset>path.stat().st_size-52: raise ValueError("ELF range")
            f.seek(offset); h=f.read(52)
        if h[:7]!=b"\x7fELF\x01\x01\x01" or len(h)<52 or int.from_bytes(h[18:20],"little")!=40:
            raise ValueError("ELF")
        f.seek(0); digest=hashlib.sha256()
        for block in iter(lambda:f.read(1024*1024),b""): digest.update(block)
    # Local fingerprint only; never publish. Verify the bytes once more from disk.
    value=digest.hexdigest()
    with path.open("rb") as f:
        if hashlib.file_digest(f,"sha256").hexdigest()!=value: raise ValueError("changed input")
    pathlib.Path(receipt).write_text(value+"\n",encoding="ascii")
if __name__=="__main__":
    try: validate(sys.argv[1],sys.argv[2])
    except ValueError as error:
        if str(error)=="unknown_header":
            print("Unrecognized executable header: plaintext ELF/SELF required; encryption undetermined",file=sys.stderr);sys.exit(1)
        print("Input format/size rejected",file=sys.stderr);sys.exit(1)
    except (OSError,IndexError):
        print("Input format/size rejected",file=sys.stderr);sys.exit(1)
    print("Input header and local SHA-256 verified")

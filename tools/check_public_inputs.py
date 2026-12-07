#!/usr/bin/env python3
"""Fail closed on common game/dump artifacts in the tracked public tree.
This is an accidental-upload guard, not a license detector or history scrubber.
Do not print the paths or contents of rejected files.
"""
import pathlib
import subprocess
import sys

# The repository intentionally tracks source text only, plus pinned gitlinks (three build dependencies and one research reference).
TEXT_SUFFIXES={".yml",".yaml",".txt",".md",".cpp",".hpp",".c",".h",".comp",".cmake",".frag",".vert",".kts",".kt",".xml",".properties",".s",".sh",".cg",".py"}
TEXT_NAMES={".gitignore",".gitmodules","CMakeLists.txt"}
GITLINKS={"third_party/capstone","third_party/fmt","third_party/cxxopts","third_party/vita3k-ref"}

DENIED_PARTS = {"game", "games", "dump", "dumps", "savedata", "savedata0", "ux0", "sce_sys", "sce_module", "generated", "private-input", "private-dumps"}
DENIED_NAMES = {"eboot.bin", "param.sfo", "prod.keys", "title.keys", "work.bin"}
DENIED_SUFFIXES = {".apk", ".aab", ".vpk", ".self", ".suprx", ".skprx", ".rif", ".rap", ".pup", ".key", ".keys", ".iso", ".rom", ".elf", ".so", ".o", ".a", ".bin", ".zip", ".7z", ".rar", ".pkg", ".psarc", ".xex"}

def rejected(path, header, size):
    parts = pathlib.PurePosixPath(path.lower()).parts
    return (bool(set(parts) & DENIED_PARTS)
            or parts[-1] in DENIED_NAMES
            or pathlib.PurePosixPath(parts[-1]).suffix in DENIED_SUFFIXES
            or header.startswith((b"\x7fELF", b"SCE\0", b"\0PSF", b"PSAR", b"PK\x03\x04"))
            or size > 8 * 1024 * 1024)

def text_only(path, data):
    name=pathlib.PurePosixPath(path).name
    if name not in TEXT_NAMES and pathlib.PurePosixPath(name).suffix.lower() not in TEXT_SUFFIXES:
        return False
    try: value=data.decode("utf-8")
    except UnicodeDecodeError: return False
    return all(ord(c)>=32 or c in "\t\r\n" for c in value)

def selftest():
    for name, data in [("other/eboot.bin", b""), ("savedata/foo.dat", b""),
                       ("src/renamed.txt", b"SCE\0"), ("generated/guest.cpp", b""),
                       ("foo/secret.rif", b""), ("foo/data.txt", b"\x7fELF")]:
        assert rejected(name, data, len(data))
    assert not rejected("tests/homebrew/main.S", b".syntax unified", 100)
    assert not rejected("docs/PRIVATE_BUILD.md", b"# Private build", 100)
    assert text_only("src/test.cpp",b"int main() {}\n")
    assert not text_only("src/disguised.cpp",b"test\0bytes")
    assert not text_only("unknown.asset",b"ascii")
    print("Tracked source guard self-test passed")

def main():
    selftest()
    if "--self-test" in sys.argv:
        return 0
    entries=subprocess.check_output(["git","ls-files","--stage","-z"]).split(b"\0")
    violations=0
    for raw in entries:
        if not raw: continue
        metadata,path=raw.split(b"\t",1)
        mode,oid,stage=metadata.split()
        name=path.decode("utf-8",errors="surrogateescape")
        if stage!=b"0": violations+=1;continue
        if mode==b"160000":
            violations+=int(name not in GITLINKS)
            continue
        if mode not in (b"100644",b"100755"):
            violations+=1;continue
        # Inspect the INDEX blob, not a potentially different worktree copy.
        size=int(subprocess.check_output(["git","cat-file","-s",oid.decode("ascii")]))
        if size>8*1024*1024: violations+=1;continue
        data=subprocess.check_output(["git","cat-file","blob",oid.decode("ascii")])
        violations+=int(rejected(name,data[:16],size) or not text_only(name,data))
    if violations:
        print(f"ERROR: public input guard rejected {violations} tracked entries; names/content suppressed.", file=sys.stderr)
        return 1
    print("Public tracked-tree input guard passed")
    return 0

if __name__ == "__main__":
    sys.exit(main())

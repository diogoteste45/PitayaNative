#!/usr/bin/env python3
"""Fail closed on common game/dump artifacts in the tracked public tree.
This is an accidental-upload guard, not a license detector or history scrubber.
Do not print the paths or contents of rejected files.
"""
import pathlib
import subprocess
import sys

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

def selftest():
    for name, data in [("other/eboot.bin", b""), ("savedata/foo.dat", b""),
                       ("src/renamed.txt", b"SCE\0"), ("generated/guest.cpp", b""),
                       ("foo/secret.rif", b""), ("foo/data.txt", b"\x7fELF")]:
        assert rejected(name, data, len(data))
    assert not rejected("tests/homebrew/main.S", b".syntax unified", 100)
    assert not rejected("docs/PRIVATE_BUILD.md", b"# Private build", 100)
    print("Public input guard self-test passed")

def main():
    selftest()
    if "--self-test" in sys.argv:
        return 0
    paths = subprocess.check_output(["git", "ls-files", "-z"]).split(b"\0")
    violations = 0
    for raw in paths:
        if not raw:
            continue
        name = raw.decode("utf-8", errors="surrogateescape")
        path = pathlib.Path(name)
        # Gitlinks (submodules) are directories, not tracked payload files.
        if path.is_dir() and not path.is_symlink():
            continue
        if path.is_symlink() or not path.is_file():
            violations += 1
            continue
        with path.open("rb") as f:
            header = f.read(16)
        violations += int(rejected(name, header, path.stat().st_size))
    if violations:
        print(f"ERROR: public input guard rejected {violations} tracked entries; names/content suppressed.", file=sys.stderr)
        return 1
    print("Public tracked-tree input guard passed")
    return 0

if __name__ == "__main__":
    sys.exit(main())

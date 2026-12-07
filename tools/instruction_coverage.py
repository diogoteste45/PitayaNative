#!/usr/bin/env python3
"""Independent static instruction census for original VitaSDK ELF, not runtime/ISA coverage."""
import csv
from collections import Counter
from pathlib import Path
import re
import sys

def census(disassembly):
    expected, stubs, data = {}, 0, 0
    section = None
    for line in disassembly.splitlines():
        label = re.match(r"Disassembly of section (.+):$", line)
        if label:
            section = label.group(1)
            continue
        row = re.match(r"^\s*([0-9a-fA-F]+):\s*([0-9a-fA-F]{4}(?:[0-9a-fA-F]{4})?(?:\s+[0-9a-fA-F]{4})?)\s+([.a-zA-Z][^\s]*)", line)
        if not row or section is None:
            continue
        address, raw, mnemonic = row.groups()
        if section.startswith(".vitalink.fstubs"):
            stubs += 1
            continue
        if mnemonic.startswith("."):
            data += 1
            continue
        if mnemonic in ("undefined", "UNDEFINED"):
            raise ValueError("oracle contains undecoded instruction: " + line)
        key = (int(address, 16), len("".join(raw.split())) // 2)
        if key in expected:
            raise ValueError("duplicate oracle address/width")
        expected[key] = mnemonic
    if not expected:
        raise ValueError("empty independent instruction census")
    return expected, stubs, data

def main():
    expected, stubs, data = census(Path(sys.argv[1]).read_text())
    with open(sys.argv[2], newline="") as f:
        actual = {(int(row["address"], 16), int(row["width"])) for row in csv.DictReader(f, delimiter="\t")}
    matched = expected.keys() & actual
    missing = expected.keys() - actual
    extra = actual - expected.keys()
    print(f"Original SDK ELF instruction census: {len(matched)} / {len(expected)} ({100*len(matched)/len(expected):.2f}%)")
    print(f"Excluded import stub rows: {stubs}; explicit data rows: {data}")
    print(f"Unexpected decoded addresses/widths: {len(extra)}")
    print("Missing instruction frequencies:")
    for name, count in sorted(Counter(expected[k] for k in missing).items(), key=lambda x:(-x[1],x[0])):
        print(f"  {count:6} {name}")
    print("Missing locations:")
    for address, width in sorted(missing):
        print(f"  {address:08x} {width} {expected[address,width]}")
    print("This is static coverage of original fixture instructions, not dynamic execution, all ARM instructions or retail compatibility.")
    if extra:
        print("Unexpected locations (review mapping/data classification):")
        for address, width in sorted(extra):
            print(f"  {address:08x} {width}")
    if len(matched)*100 < len(expected)*95 or extra:
        raise SystemExit("FAIL: original fixture coverage below 95% or unexpected decoded addresses")
if __name__ == "__main__":
    main()

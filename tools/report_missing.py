#!/usr/bin/env python3
"""Frequency report over original fixture logs only; does not infer untested APIs."""
from collections import Counter
from pathlib import Path
import re
import sys

nids, instructions, usse, calls = Counter(), Counter(), Counter(), Counter()
sources = 0
for arg in sys.argv[1:]:
    path = Path(arg)
    if not path.is_file():
        continue
    sources += 1
    for line in path.read_text(errors="replace").splitlines():
        call = re.search(r"\[HLE\] call (\w+)", line)
        if call:
            calls[call.group(1)] += 1
        match = re.search(r"unimplemented NID 0x([0-9a-fA-F]{8})", line)
        if match:
            nids["0x" + match.group(1).upper()] += 1
        match = re.search(r"unsupported at [0-9a-fA-F]+: (\S+)", line)
        if match:
            instructions[match.group(1)] += 1
        match = re.search(r"USSE instruction \d+ opcode class (\d+)", line)
        if match:
            usse["class " + match.group(1)] += 1
print(f"Available original-fixture log files: {sources}")
for label, counts in [("Observed HLE calls (fixture modes, not retail)", calls), ("Observed missing NIDs", nids), ("Observed unsupported instructions", instructions), ("Observed unsupported USSE opcode classes", usse)]:
    print(label + ":")
    for name, count in sorted(counts.items(), key=lambda item: (-item[1], item[0])):
        print(f"  {count:6} {name}")
    if not counts:
        print("  None observed in these logs (not proof of completeness).")
print("0xDEADBEEF is the intentional synthetic import fixture.")

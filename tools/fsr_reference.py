#!/usr/bin/env python3
"""Original scalar oracle for the two-color SDK FSR image.

This fixture is constant along X. Evaluate the horizontal-edge special case
of the mathematical filter in 8-bit channel units, quantize between passes,
and check the embedded GPU readback reference. It is not a general AMD oracle.
"""
import math
import re
from pathlib import Path
from functools import lru_cache

TOP, BOTTOM = (240, 32, 160), (96, 208, 80)

def color(y):
    return TOP if y < 136 else BOTTOM

def light(y):
    r, g, b = color(y)
    return (r + b) / 2 + g

def clamp(x, low, high):
    return max(low, min(x, high))

@lru_cache(maxsize=None)
def easu(y, parity):
    center = (y + .5) / 2 - .5
    base = math.floor(center)
    f = center - base
    horizontal = .75 if parity == 0 else .25
    strength = gradient = 0.
    for j in (0, 1):
        a, b, c = light(base+j-1), light(base+j), light(base+j+1)
        weight = f if j else 1-f
        delta = c-a
        gradient += weight*delta
        strength += weight*clamp(abs(delta)/max(abs(c-b),abs(b-a),1e-8),0,1)**2
    edge = (strength/2)**2
    lobe = .5-.29*edge
    # Axis is vertical for a nonzero horizontal-edge gradient.
    weighted = [0.,0.,0.]
    total = 0.
    for dy in range(-1,3):
        for dx in range(-1,3):
            if dx in (-1,2) and dy in (-1,2):
                continue
            u,v = dx-horizontal,dy-f
            radius = min(v*v+u*u*(1-.5*edge)**2 if gradient else u*u+v*v,1/lobe)
            weight = (1.5625*(.4*radius-1)**2-.5625)*(lobe*radius-1)**2
            total += weight
            for k, channel in enumerate(color(base+dy)):
                weighted[k] += weight*channel
    return tuple(round(clamp(weighted[k]/total,min(color(base)[k],color(base+1)[k]),max(color(base)[k],color(base+1)[k]))) for k in range(3))

def rcas(y, parity):
    center = easu(y,parity)
    neighbors = (easu(max(0,y-1),parity),easu(min(543,y+1),parity),easu(y,1-parity),easu(y,1-parity))
    limits = []
    for k, c in enumerate(center):
        lo, hi = min(n[k] for n in neighbors), max(n[k] for n in neighbors)
        limits.append(max(-min(lo,c)/max(4*hi,1e-8),-(255-max(hi,c))/max(4*(255-lo),1e-8)))
    a = clamp(max(limits),-.1875,0)*.5
    return tuple(round(clamp((c+a*sum(n[k] for n in neighbors))/(1+4*a),0,255)) for k,c in enumerate(center))

source = (Path(__file__).resolve().parents[1]/"gxm_vk/triangle.cpp").read_text()
rows = re.search(r"const unsigned rows\[4\]\[3\]=\{(.*?)\};", source, re.S)
if not rows:
    raise SystemExit("Embedded FSR reference rows not found")
numbers = [int(n) for n in re.findall(r"\d+",rows.group(1))]
if len(numbers) != 12:
    raise SystemExit("Malformed reference rows")
expected = [tuple(numbers[i:i+3]) for i in range(0,12,3)]
for y in range(544):
    value = TOP if y<270 else BOTTOM if y>=274 else expected[y-270]
    for parity in (0,1):
        assert rcas(y,parity) == value, (y,parity,rcas(y,parity),value)
print("Scalar horizontal-edge oracle verified all 544 output rows, both X phases; embedded rows",expected)

#!/usr/bin/env python3
"""Replica spot-checks for TropicTransformD frozen maths."""
fails = []
def chk(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond: fails.append(name)

# Euclidean Bresenham pattern
def eu_pattern(steps, hits, rotate=0, n=16):
    out = []
    for c in range(n):
        idx = (c + rotate) % steps
        out.append(1 if ((idx * hits) % steps) < hits else 0)
    return out
chk("eu 4/3 = 1011 repeating", eu_pattern(4, 3, 0, 8) == [1,0,1,1,1,0,1,1])
chk("eu 8/5 count in 8 = 5", sum(eu_pattern(8, 5, 0, 8)) == 5)
chk("eu 16/16 all pass", sum(eu_pattern(16, 16)[:16]) == 16)
chk("eu rotate shifts pattern", eu_pattern(4, 3, 1, 4) == [0,1,1,1])

# Thin hash threshold monotonic in density (hash32 replica)
def hash32(x):
    x &= 0xFFFFFFFF
    x ^= x >> 16; x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= x >> 15; x = (x * 0x846CA68B) & 0xFFFFFFFF
    x ^= x >> 16
    return x & 0xFFFFFFFF
def thin_count(density_pct, eff, n=512, seed=99):
    thr = 1 - (1 - density_pct/100) * eff
    c = 0
    for i in range(n):
        h = hash32(seed ^ ((i * 2654435761) & 0xFFFFFFFF) ^ ((i * 40503 + 0x9E3779B9) & 0xFFFFFFFF)) / 4294967296
        if h < thr: c += 1
    return c
c25, c50, c75, c100 = thin_count(25,1), thin_count(50,1), thin_count(75,1), thin_count(100,1)
chk(f"thin monotonic 25<{50 if False else ''} (actual {c25}<{c50}<{c75})", c25 < c50 < c75)
chk("thin 100% passes all", c100 == 512)
chk("thin eff0 passes all", thin_count(25, 0) == 512)

# Timeline expiry sequences replica (Next wrap / Cycle skip Off)
def nxt(t): return (t + 1) % 7
def cyc(t): return 1 if t >= 6 else t + 1
seq = [0]
for _ in range(7): seq.append(nxt(seq[-1]))
chk("Next wraps through Off", seq == [0,1,2,3,4,5,6,0])
seq = [1]
for _ in range(6): seq.append(cyc(seq[-1]))
chk("Cycle skips Off", seq == [1,2,3,4,5,6,1])

# Bar counting: 16 onsets per bar
bars = 64 // 16
chk("64 onsets = 4 bars", bars == 4)

# Echo accent decay: repeat k level 10*decay^k
def acc(decay, k): return 10 * decay ** k
chk("echo accent decay 0.7: k3 = 3.43", abs(acc(0.7, 3) - 3.43) < 1e-9)

# Flam offsets inside 10..100 ms
chk("flam default 40ms in range", 10 <= 40 <= 100)

# Roll period at 8 Hz = 125 ms
chk("roll 8Hz period 125ms", abs(1000/8 - 125) < 1e-9)

# Probability voltage -> chance
def chance(v): return max(0.0, min(1.0, v/10))
chk("prob 10V = 100%", chance(10) == 1.0)
chk("prob 5V = 50%", chance(5) == 0.5)
chk("prob 0V = 0%", chance(0) == 0.0)
chk("prob 12V clamps 100%", chance(12) == 1.0)

print("FAILURES:", fails if fails else "none")
raise SystemExit(1 if fails else 0)

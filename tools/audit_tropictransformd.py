#!/usr/bin/env python3
"""Panel audit for TropicTransformD: bounds, overlaps, explicit creation
order, loop expansions (mutes/gate-ins/gate-outs/accent-outs), counts,
tokens, labels, manifest."""
import itertools, json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
cpp = (ROOT / "src" / "TropicTransformD.cpp").read_text()
svg = (ROOT / "res" / "TropicTransformD.svg").read_text()
fail = []
W, H = 720, 380

pat = re.compile(r"add(Param|Input|Output)\(create(?:Param|Input|Output)Centered<[^>]+>\(Vec\((\d+(?:\.\d*)?)f, (\d+(?:\.\d*)?)f\), module, TropicTransformD::(\w+)(?: \+ i)?\)\)")
widgets = []
for kind, xs, ys, ident in pat.findall(cpp):
    x, y = float(xs), float(ys)
    r = 14 if kind == "Param" else 11
    if ident in ("EDITOR_SWITCH_1_PARAM", "BYPASS_SWITCH_PARAM", "PROB_ENABLE_SWITCH_PARAM", "TRANSFORM_TRIGGER_PARAM") or ident.startswith("MUTE_"):
        r = 11
    widgets.append((ident, x, y, r, kind))

explicitKeys = [(y, x) for _l, x, y, _r, _k in widgets]
if explicitKeys != sorted(explicitKeys):
    fail.append("explicit widget creation order is not strict (y,x)")

if "MUTE_1_PARAM + i" in cpp:
    for i in range(8):
        widgets.append((f"MUTE_{i+1}", 35 + i * 40, 168, 11, "Param"))
if "PART1_GATE_INPUT + i" in cpp:
    for i in range(8):
        widgets.append((f"GIN_{i+1}", 30 + i * 40, 205, 11, "Input"))
if "PART1_GATE_OUTPUT + i" in cpp:
    for i in range(8):
        widgets.append((f"GOUT_{i+1}", 30 + i * 34, 285, 11, "Output"))
if "PART1_ACCENT_OUTPUT + i" in cpp:
    for i in range(8):
        widgets.append((f"AOUT_{i+1}", 30 + i * 34, 330, 11, "Output"))

if len(widgets) != 56:
    fail.append(f"widget count {len(widgets)} != 56 (27 params + 12 inputs + 17 outputs)")

for lab, x, y, r, kind in widgets:
    if x - r < 0 or x + r > W or y - r < 0 or y + r > H:
        fail.append(f"OOB {lab} ({x},{y}) r{r}")
for a, b in itertools.combinations(widgets, 2):
    if abs(a[1] - b[1]) < a[3] + b[3] and abs(a[2] - b[2]) < a[3] + b[3]:
        fail.append(f"OVERLAP {a[0]} / {b[0]}")

for tok in ["BYPASS_SWITCH_PARAM", "STATUS_PARAM", "MUTE_8_PARAM", "SYNC_OUTPUT",
            "expiredAdvance", "handleOnset", "dataToJson", "rerollGenerative", "TTD_TRANSSEL"]:
    if tok not in cpp:
        fail.append(f"missing token {tok}")

for lab in ["Tropic Transform D", "Bypass", "Status", "Sync Mode", "Sync Out"]:
    if lab not in svg:
        fail.append(f"SVG label missing {lab}")

man = json.loads((ROOT / "plugin.json").read_text())
if man.get("version") != "2.0.0" or man.get("slug") != "TropicTransformD" or len(man.get("modules", [])) != 1:
    fail.append(f"manifest {man.get('slug')} {man.get('version')}")

if fail:
    print("AUDIT FAIL:")
    for f in fail:
        print(" -", f)
    sys.exit(1)
print(f"AUDIT CLEAN: {len(widgets)} widgets in {W}x{H}, bounds/overlaps/order/counts/tokens/labels OK")

#!/usr/bin/env python3
"""Generate res/TropicTransformD.svg from frozen panel bands (720x380)."""
import pathlib

PX_W, PX_H = 720.0, 380.0
MM_W, MM_H = 243.8, 128.5
FX, FY = MM_W / PX_W, MM_H / PX_H

def text(x_px, y_px, s, size=2.0, anchor="middle", bold=False, fill="#d7dde2"):
    w = ' font-weight="bold"' if bold else ""
    return (f'<text x="{x_px * FX:.2f}" y="{y_px * FY:.2f}" font-family="Arial, sans-serif" '
            f'font-size="{size}" fill="{fill}" text-anchor="{anchor}"{w}>{s}</text>')

parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{MM_W}mm" height="{MM_H}mm" viewBox="0 0 {MM_W} {MM_H}">',
         f'<rect width="{MM_W}" height="{MM_H}" fill="#1f2630"/>',
         f'<rect x="0.3" y="0.3" width="{MM_W - 0.6:.1f}" height="{MM_H - 0.6:.1f}" fill="none" stroke="#4a5560"/>',
         text(PX_W / 2, 14, "Tropic Transform D", size=4, bold=True, fill="#f0f0f0")]

for x, lab in [(40, "Bypass"), (95, "Amount"), (150, "Trigger"), (205, "Prob On"), (260, "Sync Mode"), (330, "Status")]:
    parts.append(text(x, 20, lab, size=1.8))
for x, lab in [(60, "Part"), (140, "Section")]:
    parts.append(text(x, 64, lab, size=1.8))
for i, lab in enumerate(["Sel 1", "Sel 2", "Sel 3", "Sw", "K1", "K2", "K3", "K4", "K5", "K6", "K7"]):
    parts.append(text(55 + i * 53, 107, lab, size=1.8))
for i in range(8):
    parts.append(text(35 + i * 40, 152, f"M{i+1}", size=1.8))
for i in range(8):
    parts.append(text(30 + i * 40, 187, f"G{i+1} In", size=1.6))
for x, lab in [(590, "Amt CV"), (628, "Trig CV"), (666, "Prob CV"), (700, "Sync In")]:
    parts.append(text(x, 187, lab, size=1.5))
for i in range(8):
    parts.append(text(30 + i * 34, 268, f"G{i+1}", size=1.6))
for i in range(8):
    parts.append(text(30 + i * 34, 313, f"A{i+1}", size=1.6))
parts.append(text(680, 313, "Sync Out", size=1.6))

parts.append("</svg>")
out = pathlib.Path(__file__).resolve().parent.parent / "res" / "TropicTransformD.svg"
out.write_text("\n".join(parts) + "\n")
print("wrote", out)

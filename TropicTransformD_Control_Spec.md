# Tropic Transform D — Control Spec (frozen build contract)

Frozen 2026-12-15 from owner-locked design session. Manifest
version 2.0.0 (Rack ABI major gate) at first build. Owner
owner descriptions supplied and approved 2026-12-15 (README.md).
Sibling Tropic Transform M shares every timeline/sync/
probability rule in §7–§8 verbatim.

## Panel format

Focused editor, 720 × 380 (SVG 243.8 × 128.5 mm). Creation
order = strict (y, x). Knobs/selectors r14 (pool snap knobs
r14), switches/buttons/jacks r11. Exact utility-jack x
positions pinned in Implementation Phase 5 under panel audit;
bands below are binding.

## Parameters (27, config order = enum order, append-only forever)

Master/editor:
1. BYPASS_SWITCH (CKSS, "Bypass", Off/On, default Off = live)
2. GLOBAL_AMOUNT_KNOB (0–100%, default 100, unit %)
3. TRANSFORM_TRIGGER (VCVButton momentary, "Transform Trigger")
4. PROB_ENABLE_SWITCH (CKSS, "Transform Probability Enable", default Off)
5. SYNC_MODE_SELECTOR (snap, "Timeline Sync Mode": Off/Lead/Follow, default Off)
6. STATUS (locked quantity, "Transform Status", 0–1, speaks § Status readout)
7. PART_SELECTOR (snap 0–7, "Part", labels Part 1–8)
8. SECTION_SELECTOR (snap, "Section": Transform / Part Settings / Timeline)
Pool (11, dynamic names per §4): EDITOR_SELECT_1..3,
EDITOR_SWITCH_1, EDITOR_KNOB_1..7.
27−11−8 = 8 master above + 8 MUTE_1..8 switches (CKSS,
"Part N Mute", Off/On, panel row).

## Inputs (12) / Outputs (17)

Inputs: PART1..8_GATE_INPUT (8 consecutive), AMOUNT_CV_INPUT,
TRIGGER_CV_INPUT, PROBABILITY_CV_INPUT, SYNC_INPUT.
Outputs: PART1..8_GATE_OUTPUT, PART1..8_ACCENT_OUTPUT,
SYNC_OUTPUT. No lights.

## Panel bands

- Strip y=38: Bypass x40; Global Amount x95; Trigger button
  x150; Probability Enable x205; Sync Mode x260; Status x330.
- Editor row y=82: Part x60; Section x140.
- Pool band y=125: slots x=55+i·53 (Sel1–3, Switch, K1–K7).
- Mute row y=168: Mute 1–8 switches x=35+i·40, labels M1–M8.
- Gate inputs row y=205: Part gates x=30+i·40 (8 jacks);
  utility CV inputs right side y=205: Amount CV, Trigger CV,
  Probability CV, Sync In (x ascending in that order).
- Gate outputs row y=285: x=30+i·34 (8). Accent outputs row
  y=330: x=30+i·34 (8); Sync Out x=680 y=330.

## Editor pool mapping

Section 0 Transform — Sel1 always selects the active
transform (Off/Echo/Thin/Ratchet/Flam/Roll/Euclidean);
remaining fields vary by active transform (unused slots speak
"Not applicable" and are inert). Euclidean: Sel2 Steps,
Sel3 Hits, K1 Rotate, K2 Variation ±hits.
- Off: none.
- Echo: K1 Repeats (0–7), K2 Decay % (0–100, repeat firing
  probability + accent decay), K3 Variation ±repeats (0–3).
- Thin: K1 Density % (10–100).
- Ratchet: K1 Repeats (1–8), K2 Decay % (accent decay).
- Flam: K1 Offset ms (10–100, default 40).
- Roll: K1 Rate Hz (2–20), K2 Decay % (accent decay).
- Euclidean: Sel1 Steps (3–16), Sel2 Hits (1–16 clamped ≤Steps),
  Sel3 Rotate (0–15), K1 Variation ±hits (0–3).
Generative current values (runtime) initialise from base ±
variation at Trigger/expiry/load.

Section 1 Part Settings: K1 Amount % (per part, 0–100,
default 100); Sel1 Choke Group (None/G1/G2/G3); Switch =
Gate Width (Pass/Fixed 10 ms, spoken "Pass"/"Fixed Trigger");
K2 Accent Decay % (0–100, default 70; repeat accent =
main × decay^repeatIndex, Flam grace fixed 5 V).

Section 2 Timeline (identical semantics both modules):
K1 Duration bars (0–64, default 0 = forever); Sel1 On Expiry
(Stay/Next/Random/Cycle/Bypass/Specific — Stay shown when
Duration 0; stored value persists); Sel2 Target Transform
(transform list labels; used only when On Expiry = Specific).

## Engine rules (builder freezes)

- All inputs sanitised (finite-clamped); outputs clamped
  ±10 V. Audio-rate work allocation-free (no per-sample heap).
- Amount effective per part = partAmount × globalAmount
  (0–1). Pitch-free module (gates only): Amount scales
  stochastic transform behaviour (echo repeat probability
  envelope, thin acceptance, euclidean enforcement — §6).
- **Echo:** delay = last measured inter-gate interval ÷ 2
  (fallback 120 ms before first interval). Repeat k fires
  with probability decay^k × effectiveAmountBlend (Amount
  scales firing chance linearly from dry); max Repeats.
  Repeats emit input-width (or Fixed) gates + decaying accent.
- **Thin:** deterministic hash (part seed ⊕ cycle step ⊕
  bar counter) acceptance vs Density %; Amount scales
  acceptance threshold from 100% (dry) down to Density.
  Same drops recur while seed unchanged.
- **Ratchet:** Repeats evenly spaced across the *measured*
  gate duration (or 100 ms if gate already fallen); Width
  mode applies per pulse. Accent decays per repeat.
- **Flam:** on each passing onset, grace pulse now (5 V
  accent), main pulse at +Offset ms (10 V accent).
- **Roll:** while input gate high, retrigger every 1/Rate s;
  accent decays per repeat then holds last level.
- **Euclidean:** incoming gates step the cycle counter.
  On-pattern steps pass; off-pattern steps pass only if
  hash < (1 − effectiveAmount) (dry at Amount 0). Accent
  10 V on-pattern, 6 V off-pattern passes.
- **Choke:** when a part in group g>0 emits a gate onset,
  other parts in g have output gate forced low immediately.
- **Gate Width:** Pass = output mirrors input width (transform
  pulses use nominal 10 ms unless stated); Fixed = every
  output pulse exactly 10 ms. Muted/bypassed parts: Pass.
- **Accent Output:** 0 V unless part gate sounding (main hit
  10 V; repeats decayed per settings; Flam grace 5 V).
  Bypass/Probability-dry: accent follows dry gate at 10 V
  with Pass width (accent mirrors gate).

## Timeline / Sync / Probability (§7–§8 shared rules)

- Bar = 16 counted incoming gates on that part (rolling
  counter; muted parts don't count, §panel mutes). Duration
  expiry checked at step boundaries: when counted bars ≥
  Duration (>0), apply On Expiry at next onset, reset counter,
  re-roll generative variation for the new transform.
  Next/Random/Cycle skip targets sensibly (Cycle skips Off;
  Next wraps incl. Off; Specific=current re-rolls in place).
- Sync Lead: edge emits 10 ms pulse on SYNC_OUTPUT at any
  timed expiry. Sync Follow: rising edge on SYNC_INPUT
  advances every part with Duration>0 per its On Expiry and
  resets counters (Duration 0 immune). Modes stored per module.
- Probability: when enabled, rising edge of PROBABILITY_CV
  rolls vs clamped voltage %; latch = active/dry until next
  edge. Dry latch = pure pass-through (transforms, choke
  accent decay inert; Pass widths). Panel Bypass overrides.
- Transform Trigger (button edge or TRIGGER_CV ≥1 V edge):
  re-roll every part's generative variation + Thin/Euclidean
  seeds; Turing-style state none on D. Does not reset
  timeline counters or transform choices.

## Status readout

STATUS quantity speaks: "Part <sel>: <TransformName>,
amount <eff%>[, Probability dry]" — updated per process()
from editor-selected part. Locked (setDisplayValue no-op).

## JSON persistence

`parts[8]`: {transform, params{...base values}, amount,
chokeGroup, gateWidthFixed, accentDecay, durationBars,
onExpiry, targetTransform, variation{repeats,hits}}.
Runtime (seeds, counters, probability latch, generative
current values) not persisted; generative currents re-rolled
from base±variation on load. Strict sanitise/clamp on load;
unknown keys ignored. Context menu Reset Part / Reset All
Parts (history ModuleChange) restore Control-Spec defaults.

## Defaults

All parts: transform Off, amount 100, choke None, width Pass,
accentDecay 70, duration 0 (forever), expiry Next, target
Echo. Global amount 100. Bypass Off. Probability Off. Sync Off.

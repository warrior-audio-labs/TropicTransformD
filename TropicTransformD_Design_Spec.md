# Tropic Transform D — Design Spec

Owner name/slug: **Tropic Transform D** (`TropicTransformD`).
Owner description: supplied by dictation 2026-12-15, corrected
with owner approval; full text in `README.md`. Locked wording
must not be altered beyond approved corrections. Manifest
description: "Accessible real-time generative drum gate
transformer with eight parts." 

Real-time drum-gate stream processor for RackAccess: eight
independent mono gate lanes (Part 1–8), inserted between a
player/sequencer and drum voices. No pattern storage, no
sequencer, no loop buffer, no Clock input — incoming gates
are the steps. Sibling: Tropic Transform M (melody/bass),
with identical timeline/sync/probability semantics.

## Structure (owner decisions 2026-12-15)

- 8 parts. Each part: Gate Input → Gate Output + Accent
  Output. Parts are named generically ("Part 1" … "Part 8");
  **no instrument names** (kick/snare/hat) anywhere in spoken
  labels or panel print — the user patches assigns voices.
- One active transform per part, stored per part, chosen from
  a predefined named list (suite DSQ/MSQ pattern):
  1. Off (dry pass-through)
  2. Echo (repeats, count + probability/accent decay)
  3. Thin (deterministic hit-density thinning)
  4. Ratchet (repeats within the gate/step)
  5. Flam (grace trigger + main hit ~40 ms later)
  6. Roll (retrigger at Hz rate while gate held)
  7. Euclidean (Hits over Steps with Rotation, stepped by
     incoming gates; Amount morphs enforcement)
- **Generative variation:** transform parameters carry
  variation ranges re-rolled at Transform Trigger and at
  timeline expiry. The input supplies timing; generation
  shapes behaviour. Amount/Bypass remain manual override.
- **Amounts:** per-part Amount (editor, 0–100%, default 100%)
  × global Amount (panel knob + CV input). Effective amount
  preserves per-part balance at every global position.
  A part at 0% stays dry regardless of global Amount.
  **Transform Trigger** (panel button + CV input) re-rolls
  generative variation/random elements in all parts; it never
  touches Amounts, Durations, or transform choices.
- **Timeline (identical on Tropic Transform M):** per part,
  Duration in bars (0 = forever, default) and On Expiry:
  Next / Random / Cycle / Bypass / Specific (+ Target
  Transform selector; Specific to the current transform
  re-rolls it in place). Bars counted as 16 incoming gates;
  expiry applies at the next gate onset, new transform starts
  clean. **Rejected feature (owner):** a same-transform
  repeating Behaviour Loop — explicitly dropped; transforms
  change over time, they do not loop-repeat behaviour.
- **Timeline Sync (optional, both modules):** per-module mode
  Off (default) / Lead / Follow + Sync Output/Input pulse
  jacks. A Lead module pulses Sync Output on timed expiries;
  a Follow module advances all its timed parts on each pulse
  (each per its own On Expiry) and resets their timers.
  Duration 0 parts are immune. Unpatched = inert.
- **Transform Probability (optional, both modules):**
  activation switch (default Off) + CV input (0–10 V = 0–100%
  chance). Each rising edge rolls once and latches transform
  activity (on per settings/Amounts, or fully dry) until the
  next edge. Designed to pair with Session Mod scene gates.
  Panel Bypass always overrides to dry.
- **Panel always-lives:** Bypass switch, global Amount,
  Transform Trigger button, Probability Enable switch,
  Timeline Sync Mode selector, Transform Status readout,
  8 per-part Mute switches. Muted part: no output, transform
  inactive, timeline does not advance.
- **Drum-specific per part:** Gate Width mode (Pass incoming
  width / Fixed 10 ms trigger), Choke Group (None/1/2/3:
  a sounding part cuts same-group parts' gates + poly-free
  releases immediately), Accent Output level (main hit 10 V;
  Echo/Ratchet/Roll repeats decay per part settings).

## Accessible translations

- Focused-editor pattern (720 × 380 panel): always-live
  master strip + Mute row; Part selector + Section selector
  (Transform / Part Settings / Timeline) drive an 11-slot
  shared pool (3 selectors, 1 switch, 7 knobs) with dynamic
  spoken names and real-unit values. Widget creation order =
  panel order; functional groups contiguous in tab order.
- Transform Status speaks the editor-selected part's current
  transform and effective amount, for fast verification.
- No mouse-only actions; context menu limited to Reset Part /
  Reset All Parts (history-wrapped ModuleChange).

## Persistence and presets

- All per-part settings + generative base values persist in
  module JSON (patch-carried, cross-machine). Runtime state
  (RNG streams, timeline counters, probability latch) resets
  on load by design.
- **No factory presets ship** (owner decision). Module powers
  up at defaults (all transforms Off is *not* the default
  preset — defaults per Control Spec); users configure freely.
- No dry outputs (owner decision): Off transform, per-part
  Amount 0%, global Amount 0%, and Bypass provide dry; simultaneous
  dry+wet split from one input is explicitly out of scope.

# Tropic Transform D — MemoryWrites

- DESIGN LOCKED verbally 2026-12-15 (owner session): two-module
  real-time stream-transformer pair (D = this drum module,
  M = melody/bass sibling). Naming journey: Thunder/Lightning
  names proposed then dropped by owner in favour of
  Tropic Transform D / Tropic Transform M (slugs
  `TropicTransformD` / `TropicTransformM`).
- Owner decisions: 8 parts (final; earlier 8D/4M proposal
  superseded by owner "eight parts each"); generic Part 1-8
  names, no instrument names; per-part independent stored
  transforms; per-part Amount (editor, default 100%) x global
  Amount (knob+CV); Transform Trigger (button+CV) re-rolls
  generative variation only; generative parameter movement
  within transforms (owner-approved definition); per-part
  Mute switches; Transform Status readout; choke groups;
  accent outputs with decaying repeats; gate width Pass/Fixed;
  NO dry outputs (Off transform/Amount 0/Bypass cover dry);
  NO factory presets; minimal context menu (Reset Part / Reset
  All Parts); Behaviour Loop feature proposed then REJECTED by
  owner (same-transform repeating loop) — do not resurrect.
- Timeline (identical both modules): per-part Duration bars
  (0=forever default), On Expiry Next/Random/Cycle/Bypass/
  Specific(+Target Transform), bars = 16 incoming gates,
  changes at note onsets. Timeline Sync: per-module mode
  Off/Lead/Follow (default Off), Sync In/Out pulse jacks;
  follower advances all timed parts + resets timers;
  Duration 0 immune. Transform Probability: activation switch
  (default Off), CV voltage = chance %, rising-edge roll
  latched until next edge; panel Bypass always overrides.
- 2026-12-15: design documents written (Design/Control/
  Implementation/Acceptance). Owner descriptions PENDING
  dictation — packaging/publishing blocked until supplied.
  Nothing built yet; build needs separate owner go-ahead.
- OWNER DESCRIPTION DICTATED 2026-12-15 (Tropic Transform D): placed verbatim in README.md pending owner approval of spelling/punctuation corrections (VCV Rack capitalisation, "real time.." double full stop, "one hundred%" -> "100%", "Rack Access Accessibility Solution" -> "RackAccess...", "Open code" -> "OpenCode"). Short manifest one-liner still to be agreed. Do not alter locked wording beyond approved corrections.
- CORRECTIONS APPLIED 2026-12-15 (owner-approved): mechanical spelling/punctuation list + pulses-linking sentence ("can be linked to the Tropic Transform M by pulses for timing purposes, so transformations on both modules can shift together in time"). Optional wording items (drum sequencer->its output; M accessibility sentence) NOT applied pending further word.
- OPTIONAL WORDING APPLIED 2026-12-15 (owner go-ahead): "transform the drum sequencer" -> "transform its output".
- MANIFEST DESCRIPTION APPROVED 2026-12-15 (owner, "for RackAccess" dropped): "Accessible real-time generative drum gate transformer with eight parts."
- BUILD COMPLETE (local) 2026-12-15 (owner go-ahead for local build+install+test-build+live copies; GitHub publish NOT requested): Tropic Transform D v2.0.0. Clean build no warnings; panel audit clean (56 widgets); spotchecks pass; scanner 0 blockers (RS-W03 accepted heuristic + S02/S05 false positives noted). Transform selector found missing pre-compile and added (Sel1 section0). Installed hash-verified; copies to test-build + live-machine (TropicTransformD/). Restart Rack; owner ear tests pending per checklist.

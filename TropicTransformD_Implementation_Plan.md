# Tropic Transform D — Implementation Plan

Phased build with checkpoints between phases (session-resume
from disk: specs + MemoryWrites + git). Build only on owner
go-ahead; packaging blocked until owner descriptions supplied.
Default suite publish rule: install + test-build copy after
sweeps; GitHub publish / live-machine copy only on explicit
owner go-ahead. No factory presets ship.

## Phase 0 — verification of reused semantics
Shared timeline/sync/probability rules are original to this
design (no clone). Verify against frozen Control Spec §7–§8
wording; confirm identical text in Tropic Transform M spec.
Pin exact utility-jack panel coordinates (audit-checked).

## Phase 1 — scaffold, data model, JSON
plugin.json (slug TropicTransformD, version 2.0.0, module
description = owner-approved manifest line quoted in README.md),
Makefile, plugin.cpp/hpp, module skeleton: 27 params /
12 inputs / 17 outputs per Control Spec (append-only enum
discipline from day one), PartSettings[8] + transform params,
generative runtime state, dataToJson/dataFromJson with strict
sanitising, defaults per spec. Checkpoint: clean compile.

## Phase 2 — Editor (focused) + status
Part/Section selectors, 11-slot pool with per-transform/
per-section field mapping and dynamic spoken quantities
(real units), load/store/sync pattern (suite standard),
Transform Status readout, Reset Part/All context actions
(history-wrapped). Panel audit tool drafted. Checkpoint.

## Phase 3 — Engine: gate transforms
Per-part onset detection, interval measurement, Echo/Thin/
Ratchet/Flam/Roll/Euclidean per Control Spec freezes,
gate-width modes, choke groups, accent decay outputs,
per-part × global Amount blending, Glide n/a (gates only).
Standalone replica spot-checks (euclidean distribution,
thin hash determinism, flam offsets, roll rate). Checkpoint.

## Phase 4 — Timeline, sync, probability, trigger
Bar counting (16 gates), Duration/On Expiry incl. Specific
+Target, generative re-roll moments, Transform Trigger
(button + CV), Timeline Sync Lead/Follow pulses,
Transform Probability edge-roll latch, Bypass precedence,
per-part Mutes (panel). Replica checks: expiry sequences
(Next wrap, Cycle skips Off, Specific=current re-roll),
sync advance/reset, probability latch. Checkpoint.

## Phase 5 — Panel, artwork, audit
720×380 SVG from frozen bands (exact coords pinned here),
label-proximity sanity, creation-order = panel order,
bounds/overlap/count audit script (27p/12i/17o = 56 widgets),
spot-check script. Rack Scanner source audit; resolve or
document heuristics as suite precedent. Checkpoint.

## Phase 6 — Sweeps, packaging, install
Mandatory per-build cycle: bug sweep (whole build) + fixes;
behaviour-preserving cleanup + clean rebuild; accessibility/
stability/reliability sweep; safe refinements re-verified.
Manifest ABI-major check (2.x). Package mac-arm64, hash-verified
clean install, plain copy to test-build location. GitHub
publish / live-machine copy ONLY on owner go-ahead. Update
MemoryWrites (project + suite). Owner ear tests per checklist.

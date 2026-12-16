# Tropic Transform D — Acceptance Checklist (owner ear tests)

Restart Rack after install. Test with a steady gate stream
from a sequencer clock divides / step gates feeding Parts,
plus drum voices on outputs.

## Core transforms (per part, editor Section = Transform)
- [ ] Off: gates pass unchanged; Accent Out 10 V while gate.
- [ ] Echo: repeats at half the measured gate interval;
      decay thins repeats + accent level falls per repeat.
- [ ] Thin: at Density 50% the same hits drop every cycle
      (deterministic); Amount 0% restores everything.
- [ ] Ratchet: repeats evenly inside the gate; accent decay.
- [ ] Flam: grace tick then main hit at set offset (40 ms
      default), grace accent lower than main.
- [ ] Roll: held gate retriggers at set Hz; falls silent on
      gate fall.
- [ ] Euclidean: Hits/Steps/Rotate pattern gates steps;
      Amount 0% passes all, 100% strict pattern.

## Part settings
- [ ] Gate Width Fixed: every output pulse 10 ms regardless
      of input gate lengths; Pass mirrors widths.
- [ ] Choke: two hat parts in Group 1 cut each other instantly.
- [ ] Per-part Amount mutes a part's transform character
      (0% = dry) while other parts keep transforming.

## Timeline / Sync / Probability
- [ ] Duration 4 bars + Next: transform advances every
      4 bars (64 counted gates) at a note onset.
- [ ] Specific + Target: expiry jumps to chosen transform;
      Specific=current re-rolls variation in place.
- [ ] Bypass expiry: part goes dry and stays until edited.
- [ ] Sync: D Lead → M Follow (cable sync out→in): expiries
      on D advance timed M parts simultaneously; Duration 0
      parts unaffected.
- [ ] Probability: switch On, CV 5 V pulses → transforms
      latch on/off per edge about half the time; Bypass
      panel switch overrides to dry immediately.

## Performance surface
- [ ] Global Amount morphs all parts dry↔transformed keeping
      per-part balance; Trigger button/CV re-rolls variations
      (audible morph change) without changing amounts/timers.
- [ ] Mute switches silence parts instantly; Transform Status
      speaks selected part's transform + effective amount.
- [ ] Patch save/reload on another machine folder reproduces
      all settings (runtime seeds re-roll by design).

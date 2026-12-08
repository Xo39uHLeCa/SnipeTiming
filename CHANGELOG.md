# Changelog

## 2.0.0 - 2026-12-08

- Reworked from a learned/fixed hold to the game's own live skill data:
  attack time (`20750`), channel end 133% (`20314`), minimum channel 300 ms
  (`17909`) and the perfect window base (`18370`).
- The release is placed in the middle of the perfect window
  (`[attack time ... 133% of attack time]`), so it follows attack-speed changes.
- Added perfect/miss confirmation from the end animation, with counters in
  diagnostics and a PERFECT/MISS status pill.
- Added the keyboard auto-repeat guard for keyboard binds.
- Added the per-frame state probe (`config/probe-*.csv`) for re-mapping stat ids
  after a game patch.
- Settings migrated to version 3; the old learn mode and samples were removed.

## 1.0.0 - 2026-12-08

- First build: press/hold/release with a fixed or learned hold time, key bind,
  status pill and diagnostics.

# Changelog

## 2.3.0 - 2026-12-09

- New **Release in window, %** setting: 0 releases when the perfect window
  opens, 50 in the middle, 100 at the channel end. The default is 40, which
  moves the release ~45 ms earlier than the old middle position (1573 ms
  instead of 1618 ms at a 1389 ms attack time).
- The position is a share of the window, so it stays correct when Window of
  Opportunity or another support changes the window length.
- `releasePct` added to `config/settings.json`.

## 2.2.0 - 2026-12-09

- Supports that shorten the perfect window are honoured: the live window value
  (stat `18979`, 195 ms with Window of Opportunity against the 300 ms base) is
  read every frame and the release moves into the shorter window.
- A quick second shot is no longer dropped: the re-arm window went from 600 ms
  to 150 ms, and a fresh `SnipeChannel` while the bound key is down arms the
  shot even if the press edge fell between two frames.
- The probe flushes every row with an event and every 16 rows, and records the
  live window and its scale.
- New settings: `statIdWindowEffectiveMs` (18979) and `statIdWindowLessPct`
  (18978).

## 2.1.0 - 2026-12-09

- The clock now starts at the first `SnipeChannel` frame instead of the key
  press. A Snipe queued behind another attack or cast is timed from its own
  start, not from the earlier press.
- The live attack time is integrated for the whole channel, so a chill, a curse
  or a buff that changes the attack rate mid-channel moves the release with the
  animation. Toggle: **Follow live attack speed**.
- New **Start at the charge animation** toggle for the anchor behaviour.
- New abort reasons (key released, gates changed, no charge, channel ended,
  stalled, timeout) shown in diagnostics and written to the probe.
- The status pill shows **WAIT** while the key is held but the channel has not
  begun, then the charge countdown.
- The probe records `charge_ms`, `units_permille`, `anchor_attack` and the
  abort reason next to the live values.
- Settings file version 4; v3 files keep working and adopt the new defaults.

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

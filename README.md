# Snipe Timing

Current version: **2.3.0**

Requires POEFixer with **Plugin SDK v6** (current builds; older hosts show a
notice instead of loading it).

A POEFixer plugin for **Path of Exile 2** that releases the **Snipe** channel at
the perfect-timing window. You press and hold the key Snipe is on; the plugin
sends only the release, at the right moment.

No calibration, no learned delays, no inputs of its own besides the release.

## What it does

- **One release per press.** The press, the aim and the movement are yours.
- **Starts on the animation, not the key.** If Snipe is queued behind another
  attack or a cast, the channel begins only after that action finishes. The
  clock starts at the first `SnipeChannel` frame, so the window is never
  measured from the earlier key press.
- **Follows attack speed in real time.** While the channel runs, every frame's
  attack time is integrated into the progress. A chill, a curse or a buff that
  changes the rate mid-channel moves the release with the animation.
- **Honours window-shortening supports.** Window of Opportunity and anything
  else that changes the perfect window is read from the skill's own evaluated
  window (stat `18979`), so the release moves to the shorter window instead of
  being early.
- **A quick second shot is not dropped.** The re-arm window is 150 ms, and a
  fresh `SnipeChannel` while the bound key is down arms the shot even if the
  press itself fell between two frames.
- **Confirms the result.** After the release the game plays
  `SnipeChannelEndPerfect` for a perfect shot or `SnipeChannelEnd` for a miss.
  The in-game pill shows **PERFECT** / **MISS**, and the diagnostics card keeps
  the counts.
- **Fails closed.** It only acts while the game is foreground and the Snipe
  skill is on the player; if the channel never starts, ends early, or the game
  loses focus, nothing is sent.
- **Keyboard auto-repeat guard.** A low-level hook drops the OS repeat of the
  bound key, so the injected release is not read as a new press while you still
  hold the key. Mouse buttons never repeat and ignore this.

## How it works

The client exposes the charge animation (`SnipeChannel`) but no "perfect window
is open" flag: the animation only changes *after* the release. The window is
defined by the skill's own numbers, which the plugin reads live from the
evaluated skill stats:

| What | Stat id | Value at Snipe |
|---|---|---|
| Attack time | `20750` | e.g. 1389 ms |
| Channel end, % of attack time | `20314` | 133 % |
| Minimum channel time | `17909` | 300 ms |
| Perfect timing window, base | `18370` | 300 ms |

The perfect window is the last third of the channel:
`[attack time ... 133% of attack time]`. The plugin places the release inside
it with **Release in window, %**: 0 is the moment the window opens, 50 the
middle, 100 the channel end. The default is 40, just before the middle: with the
1389 ms attack time above, the channel ends at 1847 ms and the release goes out
at 1573 ms **from the first animation frame** (50 would be 1618).

While the channel plays, the plugin keeps the release moment as a fraction of
the channel and advances it with the live attack time. Doubling the attack time
mid-channel (a heavy chill, for example) halves the rate at which that fraction
advances, so the release moves later exactly as far as the animation does. With
**Follow live attack speed** off, the first frame's value is used for the whole
channel.

The stat ids live in `config/settings.json`; if a patch moves them, one probe
run finds the new ones and editing the JSON is enough.

Supports can shrink the window. The game publishes the base window
(`18370` = 300 ms) and the value it actually uses after supports
(`18979`): Window of Opportunity reports 195 ms, a 35% shorter window. The
plugin scales the window it aims at by that live ratio (`195 / 300 = 65%`), so
the release moves from 1618 ms to 1699 ms with the support socketed. The same
value updates if a future support changes the window differently.

A probe run against the 2.0.0 build (15 releases, key-down anchoring) produced
14 confirmed perfect shots, 0 misses and 1 aborted on a focus change.

## Install

1. Download `SnipeTiming.zip` from [Releases](../../releases/latest) (direct link:
   `releases/latest/download/SnipeTiming.zip`).
2. Extract it into the POEFixer folder, so it creates
   `Plugins\SnipeTiming\SnipeTiming.dll`.
3. Restart POEFixer, open the plugin, tick **Enabled**.
4. Open the **Snipe Timing** tab, bind the key or mouse button Snipe is on
   (right mouse is the usual Snipe bind), and play.

The plugin only works in game, with the game window in the foreground.

## Settings

The tab exposes the values you normally touch; everything below is also in
`Plugins\SnipeTiming\config\settings.json` and is text-editable.

| Key | Default | Meaning |
|---|---|---|
| `enabled` | true | Master switch. |
| `bindVk` | 0 | Windows virtual-key code of the Snipe key (`0x02` = right mouse). |
| `anchorCharge` | true | Start the clock at the charge animation, not at the key press. |
| `trackLive` | true | Follow attack-speed changes while the channel runs. |
| `channelPct` | 133 | Channel end as % of attack time. |
| `minChannelMs` | 300 | Minimum channel time. |
| `windowPct` | 33 | Perfect window as % of attack time (`0` = use `windowMs`). |
| `windowMs` | 300 | Flat perfect window when `windowPct` is 0. |
| `fixedHoldMs` | 1700 | Only when the game has not evaluated an attack time. |
| `releasePct` | 40 | Position inside the window: 0 open, 50 middle, 100 channel end. |
| `offsetMs` | 0 | Fine tune: positive = later, negative = earlier. |
| `requireSnipe` | true | Act only while the Snipe skill is on the player. |
| `chargeAnim` | snipe | Case-insensitive text matched against the skill and animation names. |
| `blockRepeat` | true | Drop keyboard auto-repeat for the bound key. |
| `showPill` | true | In-game status pill. |
| `probe` | false | Write the diagnostic CSV. |
| `statIdAps` | 691 | Attacks/s x100 (fallback). |
| `statIdAttackMs` | 20750 | Skill attack time in ms (preferred). |
| `statIdChannelPct` | 20314 | Channel end as % of attack time. |
| `statIdMinChannelMs` | 17909 | Minimum channel time. |
| `statIdWindowMs` | 18370 | Perfect timing window base. |
| `statIdWindowEffectiveMs` | 18979 | Window after supports (Window of Opportunity: 195). |
| `statIdWindowLessPct` | 18978 | Window "less" percentage, used if the effective value is absent. |
| `statIdWindowPct` | 0 | Percentage window, if the game has one. |

### Tuning

- The release sits at 40% of the window by default. Lower **Release in window, %**
  to lift the release earlier (the pill and the diagnostics show the moment);
  if the pill starts showing **MISS**, raise it by 5-10. **Fine tune** shifts it
  by milliseconds and is applied last.
- If Snipe was queued behind another action and the release came too early,
  check that **Start at the charge animation** is on. The pill shows **WAIT**
  while the key is held and the channel has not begun yet.
- If a slow applied mid-channel still misses late, try **Follow live attack
  speed** off: that pins the release to the first frame's attack time, which is
  what the game does if it bakes the channel length at the start.
- The diagnostics card shows the live attack time, the attack time captured at
  the charge start, the integrated progress and the abort reason.
- **Probe** writes `config/probe-YYYYMMDD-HHMMSS-mmm.csv`, one row per frame:
  `rel_ms` (since the press), `charge_ms` (since the charge animation started),
  `units_permille` (progress toward the release), `anchor_attack`, the live
  `attack_ms`, the animation name/id, the action flags and every evaluated skill
  stat as `set:id=value`. Enable it after a game patch to re-map the stat ids.

## Build from source

This repository is the plugin folder from the POEFixer tree
(`Plugins/SnipeTiming/`) together with the host files it compiles against, kept
at the same relative paths:

- `POEFixer/plugin_sdk/` - POEFixer Plugin SDK v6 headers
- `POEFixer/imgui/` - the Dear ImGui sources the DLL compiles against
- `Plugins/SnipeTiming/` - the plugin (sources, project, `lib/nlohmann/json.hpp`)

Requirements: Visual Studio with the **Desktop development with C++** workload
(MSVC v143 or v145, Windows 10/11 SDK).

```bat
build.cmd
```

or open `SnipeTiming.sln`, select **Release | x64** and build. The DLL is written
to `x64\Release\Plugins\SnipeTiming\SnipeTiming.dll`.

To create the release zip:

```powershell
.\package.ps1
```

It builds Release and writes `dist\SnipeTiming.zip` containing
`Plugins\SnipeTiming\SnipeTiming.dll`. The version lives in
`Plugins\SnipeTiming\src\Version.h`.

GitHub Actions builds every push and attaches the zip to a published release
(`.github/workflows/build.yml`).

## Troubleshooting

- **Nothing happens** - the plugin must be enabled, the key bound, the game in
  the foreground, and the Snipe skill on the player. The diagnostics card shows
  each gate and the abort reason.
- **Released early / late** - check the live numbers in diagnostics; adjust
  **Release in window, %** first, then **Fine tune**, or the channel/window
  percentages if the game changed them.
- **The pill stays on WAIT** - the channel animation is not being matched. The
  search text defaults to `snipe`; use **Use current animation** while the
  skill is charging to capture the exact name.
- **A support shortens the window** - nothing to configure: the timing card
  shows `Window live: 195 ms of 300 base (scale 65%)` while it is socketed.
  If a future support changes it and the numbers do not move, enable the probe
  and send one shot; the new stat id goes into `statIdWindowEffectiveMs`.
- **A new charge starts after the release** - keep **Block keyboard auto-repeat**
  on for keyboard binds, or bind Snipe to a mouse button.
- **After a game patch** - enable the probe, make a few shots, and re-map the
  stat ids in `config/settings.json` (see the table above).

## Credits

Uses the POEFixer Plugin SDK and Dear ImGui (MIT). Created by tolik.

Licensed under the GNU General Public License v3.0 - see [LICENSE](LICENSE).

---

## Русский

**Snipe Timing** - плагин для POEFixer (Path of Exile 2), который отпускает
канал **Snipe** в окно идеального тайминга. Ты сам нажимаешь и держишь клавишу;
плагин отправляет только отпускание.

- Без обучения и калибровки: момент считается из живых статов скилла
  (время атаки `20750`, конец канала 133% `20314`, окно `18370`).
- Отсчёт начинается с первого кадра анимации `SnipeChannel`, а не с нажатия
  клавиши. Если Snipe встал в очередь после другой атаки или каста, окно
  считается от его собственного начала.
- Во время канала скорость атаки читается каждый кадр: chill, проклятие или бафф,
  изменившие её посреди канала, сдвигают отпускание вместе с анимацией.
- Окно читается после саппортов (стат `18979`): с Window of Opportunity окно
  195 мс вместо 300, отпускание сдвигается в укороченное окно.
- Быстрое повторное нажатие не теряется: перевзвод 150 мс, а новый
  `SnipeChannel` при зажатой клавише взводит выстрел, даже если фронт нажатия
  не попал в кадр.
- После каждого выстрела игра показывает `SnipeChannelEndPerfect` или
  `SnipeChannelEnd`; плагин выводит **PERFECT** / **MISS** и ведёт счётчики.
- Если канал не начался, оборвался или игра потеряла фокус, ничего не
  отправляется (fail closed).

### Установка

1. Скачай `SnipeTiming.zip` из **Releases**.
2. Распакуй в папку POEFixer, чтобы появился
   `Plugins\SnipeTiming\SnipeTiming.dll`.
3. Перезапусти POEFixer, включи плагин и привяжи клавишу Snipe
   (удобнее правая кнопка мыши).

### Настройки

Основное — на вкладке плагина: клавиша, **Release in window, %** (по умолчанию
40 — чуть раньше середины окна), **Fine tune**, **Start at the charge animation**,
**Follow live attack speed**, фильтры, индикатор, проба.
Всё лежит в `Plugins\SnipeTiming\config\settings.json` и правится текстом.

### Сборка

Нужен Visual Studio с нагрузкой **Desktop development with C++**.
Запусти `build.cmd` или собери `SnipeTiming.sln` в **Release | x64**.
DLL появится в `x64\Release\Plugins\SnipeTiming\SnipeTiming.dll`.
`package.ps1` соберёт `dist\SnipeTiming.zip` для релиза.

Лицензия: GNU GPL v3.0.

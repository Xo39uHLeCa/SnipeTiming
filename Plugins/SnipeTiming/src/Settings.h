// Settings.h - persistent configuration for Snipe Timing.
// File: <plugin folder>/config/settings.json (text-editable, rebuilt on change).
//
// Every environment-specific number lives here (or in the JSON) so retuning
// after a game patch is an edit, not a rebuild. The stat-id fields say which
// live skill stat supplies each number; 0 means "not mapped, use the fallback".
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

namespace SnipeTiming {

inline constexpr int kHoldMinMs = 100;
inline constexpr int kHoldMaxMs = 5000;
inline constexpr int kOffsetMinMs = -500;
inline constexpr int kOffsetMaxMs = 500;

struct Settings {
    bool enabled = true;
    int  bindVk = 0;                  // Windows virtual-key code, 0 = not bound

    // ---- Channel model (live attack time -> release moment) ----------------
    // channel length = max(minChannelMs, attackMs * channelPct / 100)
    // perfect window = windowPct > 0 ? attackMs * windowPct / 100 : windowMs
    // release        = channel - window / 2 + offsetMs
    int channelPct = 133;             // channel end as % of attack time (Snipe data: 133)
    int minChannelMs = 300;           // base minimum channel time (Snipe data: 300)
    int windowPct = 33;               // window as % of attack time (channel end - attack)
    int windowMs = 300;               // flat window when windowPct is 0 (Snipe data: 300)
    int fixedHoldMs = 1700;           // used only when no live attack time exists
    int releasePct = 40;              // where inside the window the release goes (0 = open, 50 = middle, 100 = end)
    int offsetMs = 0;                 // fine tune, applied last

    // ---- Live tracking -----------------------------------------------------
    bool anchorCharge = true;         // start the clock at the charge animation, not the key
    bool trackLive = true;            // follow attack-speed changes during the channel

    // ---- Filters ----------------------------------------------------------
    bool requireSnipe = true;         // only act when the Snipe skill is on the player
    std::string chargeAnim = "snipe"; // charge animation search text (case-insensitive)
    bool blockRepeat = true;          // swallow keyboard auto-repeat for the bound key
    bool showPill = true;             // in-game status pill

    // ---- Probe ------------------------------------------------------------
    bool probe = false;               // log live state to config/probe-*.csv

    // ---- Game stat ids (0 = not mapped; set after a probe run) ------------
    int statIdAps = 691;              // attacks/s * 100 (fallback)
    int statIdAttackMs = 20750;       // skill attack time in ms (preferred)
    int statIdChannelPct = 20314;     // channel_end_duration_as_%_of_attack_time
    int statIdMinChannelMs = 17909;   // base_minimum_channel_time_ms
    int statIdWindowMs = 18370;       // perfect_strike_timing_window_base_ms
    int statIdWindowEffectiveMs = 18979; // live window after supports (Window of Opportunity)
    int statIdWindowLessPct = 18978;  // window "less" percentage the game applies, if present
    int statIdWindowPct = 0;          // window as % of attack time, if present

    bool Load(const std::filesystem::path& pluginDir);
    bool Save(const std::filesystem::path& pluginDir) const;

    static std::filesystem::path FilePath(const std::filesystem::path& pluginDir) {
        return pluginDir / "config" / "settings.json";
    }
};

}  // namespace SnipeTiming

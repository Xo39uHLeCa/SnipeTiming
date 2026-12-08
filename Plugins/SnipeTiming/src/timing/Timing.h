// Timing.h - turns live skill data into the one number the timer needs:
// milliseconds from key-down to key-up. Everything is derived from the game's
// own evaluated values, so attack-speed changes move the release with them.
#pragma once

#include "../Settings.h"

namespace SnipeTiming {

struct SkillTiming {
    int  attackMs = 0;      // live attack time, 0 = the game did not evaluate it
    int  channelMs = 0;     // channel end (attack time scaled by channelPct)
    int  windowMs = 0;      // perfect-timing window length
    int  releaseMs = 0;     // channel end minus half the window, plus the offset
    bool fromSkill = false; // attackMs came from a live skill stat
};

// input values already resolved by Game::Read (stat or configured fallback):
//   attackMs      live attack time (0 when missing)
//   channelPct    live or configured "channel end as % of attack time"
//   minChannelMs  live or configured minimum channel time
//   windowPct     live or configured window as % of attack time (0 = flat)
//   windowMs      live or configured flat window length
SkillTiming ComputeTiming(const Settings& settings, int attackMs, int channelPct,
                          int minChannelMs, int windowPct, int windowMs);

}  // namespace SnipeTiming

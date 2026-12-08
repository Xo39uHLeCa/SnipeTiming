// Timing.h - turns live skill data into the numbers the timer needs.
// Everything is derived from the game's own evaluated values, so attack-speed
// changes move the release with them.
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

// Channel end for one attack time: attackMs * channelPct / 100, never below
// minChannelMs, clamped to the plugin's sane range. 0 when attackMs is unknown.
int ChannelMsFor(int attackMs, int channelPct, int minChannelMs);

// Perfect-window length: attackMs * windowPct / 100 when windowPct > 0,
// otherwise the flat windowMs. 0 is allowed (release exactly at the channel end).
int WindowMsFor(int attackMs, int windowPct, int windowMs);

// Release moment inside the window. releasePct places it: 0 = the moment the
// window opens, 50 = the middle, 100 = the channel end. The user offset is
// applied last. 50 keeps the validated mid-window behaviour.
int ReleaseMsFor(int channelMs, int windowMs, int offsetMs, int releasePct = 50);

// input values already resolved by Game::Read (stat or configured fallback).
// windowScalePermille scales the window for supports that shorten it
// (Window of Opportunity: 650 = 35% shorter); 1000 leaves it alone.
SkillTiming ComputeTiming(const Settings& settings, int attackMs, int channelPct,
                          int minChannelMs, int windowPct, int windowMs,
                          int windowScalePermille = 1000, int releasePct = -1);

}  // namespace SnipeTiming

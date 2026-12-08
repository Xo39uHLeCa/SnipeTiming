#include "Timing.h"

#include <algorithm>

namespace SnipeTiming {

namespace {

int ClampInt(int value, int lo, int hi) {
    return (std::max)(lo, (std::min)(hi, value));
}

}  // namespace

SkillTiming ComputeTiming(const Settings& settings, int attackMs, int channelPct,
                          int minChannelMs, int windowPct, int windowMs) {
    SkillTiming out;

    if (attackMs <= 0) {
        // No live attack rate: the fixed hold is the only honest answer.
        out.releaseMs = ClampInt(settings.fixedHoldMs + settings.offsetMs, kHoldMinMs, kHoldMaxMs);
        return out;
    }

    out.attackMs = attackMs;
    out.fromSkill = true;

    const int pct = channelPct > 0 ? channelPct : settings.channelPct;
    const int floorMs = minChannelMs >= 0 ? minChannelMs : settings.minChannelMs;
    const long long scaled = static_cast<long long>(attackMs) * pct / 100;
    out.channelMs = static_cast<int>((std::max)(scaled, static_cast<long long>(floorMs)));
    out.channelMs = ClampInt(out.channelMs, kHoldMinMs, kHoldMaxMs);

    const int wpct = windowPct > 0 ? windowPct : settings.windowPct;
    const int flat = windowMs > 0 ? windowMs : settings.windowMs;
    out.windowMs = wpct > 0 ? static_cast<int>(static_cast<long long>(attackMs) * wpct / 100) : flat;
    out.windowMs = ClampInt(out.windowMs, 0, out.channelMs);

    // Mid-window is the safest point: it survives a frame of timing jitter on
    // either edge. The offset then shifts it for measured input latency.
    const int release = out.channelMs - out.windowMs / 2 + settings.offsetMs;
    out.releaseMs = ClampInt(release, kHoldMinMs, kHoldMaxMs);
    return out;
}

}  // namespace SnipeTiming

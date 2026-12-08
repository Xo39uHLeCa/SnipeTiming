#include "Timing.h"

#include <algorithm>

namespace SnipeTiming {

namespace {

int ClampInt(int value, int lo, int hi) {
    return (std::max)(lo, (std::min)(hi, value));
}

}  // namespace

int ChannelMsFor(int attackMs, int channelPct, int minChannelMs) {
    if (attackMs <= 0) return 0;
    const int pct = channelPct > 0 ? channelPct : 133;
    const int floorMs = minChannelMs >= 0 ? minChannelMs : 300;
    const long long scaled = static_cast<long long>(attackMs) * pct / 100;
    const int channel = static_cast<int>((std::max)(scaled, static_cast<long long>(floorMs)));
    return ClampInt(channel, kHoldMinMs, kHoldMaxMs);
}

int WindowMsFor(int attackMs, int windowPct, int windowMs) {
    if (windowPct > 0 && attackMs > 0)
        return ClampInt(static_cast<int>(static_cast<long long>(attackMs) * windowPct / 100), 0, 3000);
    return ClampInt(windowMs, 0, 3000);
}

int ReleaseMsFor(int channelMs, int windowMs, int offsetMs, int releasePct) {
    const int pct = ClampInt(releasePct, 0, 100);
    // 50 reproduces the old "channel minus half the window" exactly; lower
    // values move the release toward the moment the window opens.
    const long long shift = static_cast<long long>(pct - 50) * windowMs / 100;
    const int release = channelMs - windowMs / 2 + static_cast<int>(shift) + offsetMs;
    return ClampInt(release, kHoldMinMs, kHoldMaxMs);
}

SkillTiming ComputeTiming(const Settings& settings, int attackMs, int channelPct,
                          int minChannelMs, int windowPct, int windowMs,
                          int windowScalePermille, int releasePct) {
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
    out.channelMs = ChannelMsFor(attackMs, pct, floorMs);

    const int wpct = windowPct > 0 ? windowPct : settings.windowPct;
    const int flat = windowMs > 0 ? windowMs : settings.windowMs;
    out.windowMs = ClampInt(WindowMsFor(attackMs, wpct, flat), 0, out.channelMs);
    if (windowScalePermille > 0 && windowScalePermille != 1000) {
        const long long scaled = static_cast<long long>(out.windowMs) * windowScalePermille / 1000;
        out.windowMs = ClampInt(static_cast<int>(scaled), 0, out.channelMs);
    }

    const int positionPct = releasePct >= 0 ? releasePct : settings.releasePct;
    out.releaseMs = ReleaseMsFor(out.channelMs, out.windowMs, settings.offsetMs, positionPct);
    return out;
}

}  // namespace SnipeTiming

#include "ReleaseTimer.h"

#include "Timing.h"

#include <algorithm>

namespace SnipeTiming {

namespace {

constexpr uint64_t kStableUpMs = 60;        // ignore key repeat after an injected release
constexpr uint64_t kRearmCooldownMs = 150;  // a fresh press may follow the shot quickly
constexpr uint64_t kAutoArmGapMs = 120;     // a new channel arms even if its press was missed
constexpr uint64_t kGateGraceMs = 120;      // a frame of state lag at the start of a press
constexpr uint64_t kArmGraceMs = 250;       // the game may be a frame behind when arming
constexpr uint64_t kWaitForChargeMs = 2500; // a queued Snipe starts after the previous action
constexpr uint64_t kChargeLostMs = 90;      // tolerate a frame of a changed animation name
constexpr uint64_t kStallMs = 250;          // below this the clock is still trustworthy
constexpr uint64_t kHardTimeoutMs = 8000;

}  // namespace

void ReleaseTimer::Reset() {
    m_phase = Phase::Idle;
    m_abort = AbortReason::None;
    m_primed = false;
    m_prevDown = false;
    m_waitUp = false;
    m_pressGate = false;
    m_chargeSeen = false;
    m_skipIntegrate = false;
    m_injectPending = false;
    m_prevCharge = false;
    m_pressAt = 0;
    m_chargeAt = 0;
    m_lastTickAt = 0;
    m_upSince = 0;
    m_cooldownUntil = 0;
    m_lastChargeSeenAt = 0;
    m_releaseAt = 0;
    m_anchorAttack = 0;
    m_anchorChannel = 0;
    m_anchorRelease = 0;
    m_liveAttack = 0;
    m_fixedTarget = 0;
    m_lastHold = 0;
    m_lastCharge = 0;
    m_units = 0.0;
    m_requiredUnits = 0.0;
    m_rate = 0.0;
}

void ReleaseTimer::BeginCharge(uint64_t now, const TickInput& in, bool alreadyCharging, uint64_t detectDt) {
    (void)alreadyCharging;  // the anchor clamp below covers both cases
    m_phase = Phase::Charging;
    m_abort = AbortReason::None;
    m_chargeSeen = true;
    m_skipIntegrate = true;
    m_lastChargeSeenAt = now;

    // The animation appears somewhere between the previous tick and this one.
    // Half of that interval is the unbiased estimate of its first frame, and the
    // next tick integrates forward from there. (The key press is estimated the
    // same way, so the two never end up out of order.)
    if (in.anchorCharge) {
        m_chargeAt = now - detectDt / 2;
        if (m_chargeAt < m_pressAt) m_chargeAt = m_pressAt;
    } else {
        m_chargeAt = m_pressAt;
    }

    m_fixedTarget = (std::max)(kHoldMinMs, (std::min)(kHoldMaxMs, in.fixedHoldMs + in.offsetMs));
    m_units = 0.0;
    m_requiredUnits = 0.0;
    m_rate = 0.0;
    m_anchorAttack = 0;
    m_anchorChannel = 0;
    m_anchorRelease = 0;

    if (in.attackMs > 0) {
        m_anchorAttack = in.attackMs;
        m_anchorChannel = ChannelMsFor(in.attackMs, in.channelPct, in.minChannelMs);
        int window = (std::min)(WindowMsFor(in.attackMs, in.windowPct, in.windowMs), m_anchorChannel);
        if (in.windowScalePermille > 0 && in.windowScalePermille != 1000)
            window = (std::min)(window * in.windowScalePermille / 1000, m_anchorChannel);
        m_anchorRelease = ReleaseMsFor(m_anchorChannel, window, in.offsetMs, in.releasePct);
        m_requiredUnits = static_cast<double>(m_anchorRelease) / static_cast<double>(m_anchorAttack);
        m_rate = 1.0 / static_cast<double>(m_anchorAttack);
        m_units = static_cast<double>(now - m_chargeAt) * m_rate;
    }
}

void ReleaseTimer::Release(uint64_t now) {
    m_lastHold = static_cast<int>(now - m_pressAt);
    m_lastCharge = static_cast<int>(now - m_chargeAt);
    m_phase = Phase::Released;
    m_waitUp = true;
    m_injectPending = true;
    m_releaseAt = now;
    m_cooldownUntil = now + kRearmCooldownMs;
    if (m_requiredUnits > 0.0) m_units = m_requiredUnits;
}

void ReleaseTimer::Abort(AbortReason why) {
    m_phase = Phase::Aborted;
    m_abort = why;
}

void ReleaseTimer::StartHold(uint64_t now, uint64_t dt, const TickInput& in) {
    m_phase = Phase::Waiting;
    m_abort = AbortReason::None;
    // The press happened between the previous tick and this one: take the
    // middle of that interval, which is the unbiased estimate.
    m_pressAt = dt > 0 ? now - dt / 2 : now;
    m_chargeAt = 0;
    m_pressGate = in.armable;
    m_chargeSeen = false;
    m_skipIntegrate = false;
    m_lastChargeSeenAt = 0;
    m_anchorAttack = 0;
    m_anchorChannel = 0;
    m_anchorRelease = 0;
    m_fixedTarget = 0;
    m_units = 0.0;
    m_requiredUnits = 0.0;
    m_rate = 0.0;
}

TickResult ReleaseTimer::Tick(const TickInput& in) {
    TickResult out;
    const uint64_t now = in.nowMs;
    // m_primed tells us a previous tick exists; the clock itself may legitimately
    // be 0 on the first one.
    const uint64_t dt = (m_primed && now > m_lastTickAt) ? now - m_lastTickAt : 0;
    m_lastTickAt = now;

    // A key that is already held when the plugin is enabled (or when the binding
    // changes) must not start a release: only a fresh press is a press.
    if (!m_primed) {
        m_primed = true;
        m_prevDown = in.keyDown;
        m_prevCharge = in.chargeStart;
        return out;
    }

    if (in.attackMs > 0) m_liveAttack = in.attackMs;

    if (!in.keyDown) {
        if (m_upSince == 0) m_upSince = now;
    } else {
        m_upSince = 0;
    }
    if (m_waitUp && m_upSince != 0 && now - m_upSince >= kStableUpMs) m_waitUp = false;

    const bool ready = !m_waitUp && now >= m_cooldownUntil;
    const bool pressed = in.keyDown && !m_prevDown && ready;

    if (pressed) {
        StartHold(now, dt, in);
        if (in.chargeStart) {
            BeginCharge(now, in, true, dt);
            out.chargeStarted = true;
        }
    }

    // The game can begin the channel from a press the timer never accepted: a
    // press inside the re-arm window, or a hold whose down edge fell between two
    // ticks. A fresh SnipeChannel while the bound key is down is a press, so the
    // hold starts from the animation instead of being dropped.
    const bool chargeEdge = in.chargeStart && !m_prevCharge;
    if (!pressed && chargeEdge && in.keyDown && in.autoRelease && in.canFire &&
        (m_phase == Phase::Idle || m_phase == Phase::Released) &&
        (m_releaseAt == 0 || now - m_releaseAt >= kAutoArmGapMs)) {
        StartHold(now, dt, in);
        m_pressGate = true;
        BeginCharge(now, in, true, dt);
        out.chargeStarted = true;
    }

    if (m_phase == Phase::Waiting) {
        if (!in.keyDown) {
            Abort(AbortReason::KeyUp);
        } else if (!in.autoRelease) {
            Abort(AbortReason::Disabled);
        } else {
            if (in.armable) m_pressGate = true;
            if (!m_pressGate && now - m_pressAt > kArmGraceMs) {
                Abort(AbortReason::GatesLost);
            } else if (in.chargeStart) {
                BeginCharge(now, in, false, dt);
                out.chargeStarted = true;
            } else if (now - m_pressAt > kWaitForChargeMs) {
                // The key is held but Snipe never began charging: fail closed
                // instead of injecting a release into some other action later.
                Abort(AbortReason::NoCharge);
            }
        }
    }

    if (m_phase == Phase::Charging) {
        const uint64_t elapsed = now - m_chargeAt;

        if (!in.keyDown) {
            Abort(AbortReason::KeyUp);
        } else if (!in.canFire && elapsed > kGateGraceMs) {
            // The game lost focus or paused: do not fire late into another window.
            Abort(AbortReason::GatesLost);
        } else if (dt > kStallMs) {
            // The host stalled between two ticks; the integrated clock is no
            // longer trustworthy, so fail closed instead of releasing late.
            Abort(AbortReason::Stalled);
        } else {
            if (in.chargeActive) m_lastChargeSeenAt = now;
            if (!in.chargeStart && m_lastChargeSeenAt != 0 && now - m_lastChargeSeenAt > kChargeLostMs) {
                Abort(AbortReason::ChargeEnded);
            }
        }

        if (m_phase == Phase::Charging) {
            // A skill that had not evaluated its attack time when the charge
            // began may evaluate it a frame later; adopt it and scale the
            // already elapsed part of the channel.
            if (m_anchorAttack <= 0 && in.attackMs > 0) {
                m_anchorAttack = in.attackMs;
                m_anchorChannel = ChannelMsFor(in.attackMs, in.channelPct, in.minChannelMs);
                int window = (std::min)(WindowMsFor(in.attackMs, in.windowPct, in.windowMs), m_anchorChannel);
                if (in.windowScalePermille > 0 && in.windowScalePermille != 1000)
                    window = (std::min)(window * in.windowScalePermille / 1000, m_anchorChannel);
                m_anchorRelease = ReleaseMsFor(m_anchorChannel, window, in.offsetMs, in.releasePct);
                m_requiredUnits = static_cast<double>(m_anchorRelease) / static_cast<double>(m_anchorAttack);
                m_rate = 1.0 / static_cast<double>(m_anchorAttack);
                m_units = static_cast<double>(elapsed) * m_rate;
                m_skipIntegrate = true;
            }

            if (m_anchorAttack > 0) {
                const double rate = (in.trackLive && in.attackMs > 0)
                    ? 1.0 / static_cast<double>(in.attackMs)
                    : 1.0 / static_cast<double>(m_anchorAttack);
                m_rate = rate;

                if (m_skipIntegrate) {
                    m_skipIntegrate = false;
                } else {
                    m_units += static_cast<double>(dt) * rate;
                }

                // Half a frame of lead: the release is checked on frame
                // boundaries, so aim at the middle of the interval.
                const double lead = 0.5 * static_cast<double>(dt) * rate;
                if (m_units + lead >= m_requiredUnits) Release(now);
            } else if (static_cast<int>(elapsed) >= m_fixedTarget) {
                Release(now);
            }

            if (m_phase == Phase::Charging && elapsed >= kHardTimeoutMs) Abort(AbortReason::Timeout);
        }
    }

    if (!in.keyDown && m_prevDown && m_phase != Phase::Idle) {
        m_phase = Phase::Idle;
        m_pressAt = 0;
        m_chargeAt = 0;
        m_pressGate = false;
        m_chargeSeen = false;
    }

    m_prevDown = in.keyDown;
    m_prevCharge = in.chargeStart;

    if (m_injectPending) {
        m_injectPending = false;
        out.injectRelease = true;
    }
    return out;
}

int ReleaseTimer::ChargeElapsedMs(uint64_t nowMs) const {
    if (m_chargeAt == 0 || nowMs < m_chargeAt) return 0;
    return static_cast<int>(nowMs - m_chargeAt);
}

int ReleaseTimer::RemainingMs(uint64_t nowMs) const {
    if (m_phase != Phase::Charging) return -1;
    if (m_anchorAttack > 0 && m_requiredUnits > 0.0) {
        if (m_rate <= 0.0) return -1;
        const double extra = (nowMs > m_lastTickAt) ? static_cast<double>(nowMs - m_lastTickAt) * m_rate : 0.0;
        const double remain = m_requiredUnits - (m_units + extra);
        if (remain <= 0.0) return 0;
        return static_cast<int>((std::min)(remain / m_rate, 60000.0));
    }
    if (m_fixedTarget > 0 && m_chargeAt != 0) {
        const int elapsed = ChargeElapsedMs(nowMs);
        return (std::max)(0, m_fixedTarget - elapsed);
    }
    return -1;
}

int ReleaseTimer::ProgressPermille(uint64_t nowMs) const {
    if (m_phase == Phase::Released || m_phase == Phase::Aborted) return 1000;
    if (m_phase != Phase::Charging) return -1;
    if (m_anchorAttack > 0 && m_requiredUnits > 0.0) {
        const double extra = (nowMs > m_lastTickAt) ? static_cast<double>(nowMs - m_lastTickAt) * m_rate : 0.0;
        const double fraction = (m_units + extra) / m_requiredUnits;
        return static_cast<int>((std::max)(0.0, (std::min)(1.0, fraction)) * 1000.0);
    }
    if (m_fixedTarget > 0 && m_chargeAt != 0) {
        const uint64_t elapsed = static_cast<uint64_t>(ChargeElapsedMs(nowMs));
        const uint64_t permille = elapsed * 1000u / static_cast<uint64_t>(m_fixedTarget);
        return static_cast<int>((std::min)(permille, static_cast<uint64_t>(1000)));
    }
    return -1;
}

}  // namespace SnipeTiming

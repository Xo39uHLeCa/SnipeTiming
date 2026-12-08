#include "ReleaseTimer.h"

#include <algorithm>

namespace SnipeTiming {

namespace {

constexpr uint64_t kStableUpMs = 220;    // ignore key repeat after an injected release
constexpr uint64_t kRearmCooldownMs = 600;
constexpr uint64_t kGateGraceMs = 100;   // a frame of state lag at the start of a press
constexpr uint64_t kChargeConfirmMs = 700;
constexpr uint64_t kHardTimeoutMs = 6000;

}  // namespace

void ReleaseTimer::Reset() {
    m_phase = Phase::Idle;
    m_primed = false;
    m_prevDown = false;
    m_waitUp = false;
    m_pressGate = false;
    m_chargeSeen = false;
    m_pressAt = 0;
    m_upSince = 0;
    m_cooldownUntil = 0;
    m_targetMs = 0;
    m_lastHold = 0;
}

TickResult ReleaseTimer::Tick(const TickInput& in) {
    TickResult out;
    const uint64_t now = in.nowMs;

    // A key that is already held when the plugin is enabled (or when the binding
    // changes) must not start a release: only a fresh press is a press.
    if (!m_primed) {
        m_primed = true;
        m_prevDown = in.keyDown;
        return out;
    }

    if (!in.keyDown) {
        if (m_upSince == 0) m_upSince = now;
    } else {
        m_upSince = 0;
    }
    if (m_waitUp && m_upSince != 0 && now - m_upSince >= kStableUpMs) m_waitUp = false;

    const bool ready = !m_waitUp && now >= m_cooldownUntil;
    const bool pressed = in.keyDown && !m_prevDown && ready;

    if (pressed) {
        m_pressAt = now;
        m_targetMs = (std::max)(1, in.targetMs);
        m_pressGate = in.armable;
        m_chargeSeen = false;
        m_phase = Phase::Holding;
    }

    if (m_phase == Phase::Holding && in.keyDown) {
        if (in.armable) m_pressGate = true;
        if (in.chargeActive) m_chargeSeen = true;

        const uint64_t elapsed = now - m_pressAt;

        if (in.autoRelease && m_pressGate) {
            if (!in.canFire && elapsed > kGateGraceMs) {
                // The game lost focus or paused: do not fire late into another window.
                m_phase = Phase::Aborted;
            } else if (in.canFire && elapsed >= static_cast<uint64_t>(m_targetMs)) {
                m_lastHold = static_cast<int>(elapsed);
                m_phase = Phase::Released;
                m_waitUp = true;
                m_cooldownUntil = now + kRearmCooldownMs;
                out.injectRelease = true;
            } else if (!m_chargeSeen && elapsed > kChargeConfirmMs) {
                // The bound key is held but Snipe never started charging: fail
                // closed instead of injecting a release into some other action.
                m_phase = Phase::Aborted;
            } else if (elapsed >= kHardTimeoutMs) {
                m_phase = Phase::Aborted;
            }
        }
    }

    if (!in.keyDown && m_prevDown) {
        if (m_phase != Phase::Idle) m_phase = Phase::Idle;
        m_pressAt = 0;
        m_pressGate = false;
        m_chargeSeen = false;
    }

    m_prevDown = in.keyDown;
    return out;
}

int ReleaseTimer::ProgressPermille(uint64_t nowMs) const {
    if (m_phase == Phase::Released || m_phase == Phase::Aborted) return 1000;
    if (m_phase != Phase::Holding || m_pressAt == 0 || m_targetMs <= 0) return -1;
    const uint64_t held = nowMs > m_pressAt ? nowMs - m_pressAt : 0;
    const uint64_t permille = held * 1000u / static_cast<uint64_t>(m_targetMs);
    return static_cast<int>((std::min)(permille, uint64_t{1000}));
}

}  // namespace SnipeTiming

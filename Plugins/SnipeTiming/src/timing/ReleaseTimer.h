// ReleaseTimer.h - the press/hold/release state machine, independent of Win32
// and ImGui. The plugin feeds it one sample per host frame and performs the
// release it asks for.
#pragma once

#include "../Settings.h"

#include <cstdint>

namespace SnipeTiming {

enum class Phase { Idle, Holding, Released, Aborted };

struct TickInput {
    uint64_t nowMs = 0;
    bool keyDown = false;
    bool armable = false;       // stable game gates and the Snipe skill condition
    bool autoRelease = false;   // master switch + bound key
    bool canFire = false;       // every gate that must hold at the release instant
    bool chargeActive = false;  // the skill's charge animation is on
    int  targetMs = 1700;       // computed release moment
};

struct TickResult {
    bool injectRelease = false;
};

class ReleaseTimer {
public:
    TickResult Tick(const TickInput& input);
    void Reset();

    Phase GetPhase() const { return m_phase; }
    uint64_t PressedAtMs() const { return m_pressAt; }
    int LastHoldMs() const { return m_lastHold; }
    int ProgressPermille(uint64_t nowMs) const;
    bool ChargeSeen() const { return m_chargeSeen; }

private:
    Phase m_phase = Phase::Idle;
    bool m_primed = false;      // first tick only records the current key state
    bool m_prevDown = false;
    bool m_waitUp = false;
    bool m_pressGate = false;
    bool m_chargeSeen = false;

    uint64_t m_pressAt = 0;
    uint64_t m_upSince = 0;
    uint64_t m_cooldownUntil = 0;

    int m_targetMs = 0;
    int m_lastHold = 0;
};

}  // namespace SnipeTiming

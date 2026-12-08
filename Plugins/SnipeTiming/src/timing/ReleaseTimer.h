// ReleaseTimer.h - the press / hold / release state machine, independent of
// Win32 and ImGui. The plugin feeds it one sample per host frame and performs
// the release it asks for.
//
// Two things make the timing follow the game instead of the keyboard:
//
//  * The clock starts when the SnipeChannel animation appears, not when the key
//    goes down. A Snipe queued behind another attack therefore starts its
//    window from its own first frame, not from the earlier key press.
//  * While the channel runs, the elapsed time is integrated against the live
//    attack time read every frame. If a chill, a curse or a buff changes the
//    attack rate mid-channel, each real millisecond is worth more or less of
//    the animation and the release moment moves with it.
#pragma once

#include "../Settings.h"

#include <cstdint>

namespace SnipeTiming {

enum class Phase { Idle, Waiting, Charging, Released, Aborted };

enum class AbortReason {
    None,
    KeyUp,        // the player let go before the release
    GatesLost,    // foreground / menu / host automation changed mid-hold
    Disabled,     // the master switch or the binding went away mid-hold
    NoCharge,     // the key was held but Snipe never started charging
    ChargeEnded,  // the channel animation ended before the release
    Stalled,      // the host did not tick for too long to time anything
    Timeout,      // the hold outlived every sane channel
};

struct TickInput {
    uint64_t nowMs = 0;
    bool keyDown = false;
    bool armable = false;       // stable game gates and the Snipe skill condition
    bool autoRelease = false;   // master switch + bound key
    bool canFire = false;       // every gate that must hold at the release instant
    bool chargeStart = false;   // the SnipeChannel animation itself is playing
    bool chargeActive = false;  // an ability animation is still running
    bool anchorCharge = true;   // start the clock at the charge animation
    bool trackLive = true;      // integrate the live attack time while charging
    int  attackMs = 0;          // live skill attack time
    int  channelPct = 133;      // channel end as % of attack time
    int  minChannelMs = 300;    // lower bound for the channel
    int  windowPct = 33;        // window as % of attack time (0 = flat)
    int  windowMs = 300;        // flat window length
    int  offsetMs = 0;          // fine tune, applied last
    int  fixedHoldMs = 1700;    // used only when the game has no attack time
    int  windowScalePermille = 1000; // supports that shorten the window (650 = -35%)
    int  releasePct = 50;       // position inside the window: 0 open, 50 middle, 100 end
};

struct TickResult {
    bool injectRelease = false;
    bool chargeStarted = false; // the charge was found on this tick
};

class ReleaseTimer {
public:
    TickResult Tick(const TickInput& input);
    void Reset();

    Phase GetPhase() const { return m_phase; }
    AbortReason GetAbortReason() const { return m_abort; }
    uint64_t PressedAtMs() const { return m_pressAt; }
    uint64_t ChargeStartedAtMs() const { return m_chargeAt; }
    int LastHoldMs() const { return m_lastHold; }     // key-down to release
    int LastChargeMs() const { return m_lastCharge; } // charge start to release
    int TargetMs() const { return m_anchorRelease; }  // charge-relative release
    int AnchorAttackMs() const { return m_anchorAttack; }
    int LiveAttackMs() const { return m_liveAttack; }
    bool ChargeSeen() const { return m_chargeSeen; }

    int ChargeElapsedMs(uint64_t nowMs) const;
    int RemainingMs(uint64_t nowMs) const;      // -1 when not charging
    int ProgressPermille(uint64_t nowMs) const; // -1 when not charging

private:
    void StartHold(uint64_t nowMs, uint64_t detectDt, const TickInput& in);
    void BeginCharge(uint64_t nowMs, const TickInput& in, bool alreadyCharging, uint64_t detectDt);
    void Release(uint64_t nowMs);
    void Abort(AbortReason why);

    Phase m_phase = Phase::Idle;
    AbortReason m_abort = AbortReason::None;
    bool m_primed = false;      // first tick only records the current key state
    bool m_prevDown = false;
    bool m_waitUp = false;
    bool m_pressGate = false;
    bool m_chargeSeen = false;
    bool m_skipIntegrate = false;
    bool m_injectPending = false;
    bool m_prevCharge = false;

    uint64_t m_pressAt = 0;
    uint64_t m_chargeAt = 0;
    uint64_t m_lastTickAt = 0;
    uint64_t m_upSince = 0;
    uint64_t m_cooldownUntil = 0;
    uint64_t m_lastChargeSeenAt = 0;
    uint64_t m_releaseAt = 0;

    int m_anchorAttack = 0;
    int m_anchorChannel = 0;
    int m_anchorRelease = 0;
    int m_liveAttack = 0;
    int m_fixedTarget = 0;
    int m_lastHold = 0;
    int m_lastCharge = 0;

    double m_units = 0.0;          // integrated animation time, attack-normalised
    double m_requiredUnits = 0.0;  // where the release sits on the same scale
    double m_rate = 0.0;           // current units per millisecond
};

}  // namespace SnipeTiming

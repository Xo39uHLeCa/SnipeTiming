// SnipeTiming.cpp - lifecycle and the per-frame state read.
//
// The player presses and holds the key Snipe is bound to. Every host frame the
// plugin reads the live state, waits for the SnipeChannel animation to actually
// start (a queued Snipe begins only after the previous action finishes), then
// integrates the live attack time for the length of the channel and sends the
// release in the middle of the game's perfect window. It never synthesises a
// press.
#include "SnipeTimingPlugin.h"

#include "Clock.h"
#include "Text.h"
#include "Version.h"
#include "input/Win32Input.h"

#include "../../../POEFixer/imgui/imgui.h"
#include "../../../POEFixer/imgui/imgui_internal.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace SnipeTiming {

namespace {

std::string FormatMs(int ms) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d ms", ms);
    return buffer;
}

const char* AbortText(AbortReason reason) {
    switch (reason) {
        case AbortReason::None:        return "none";
        case AbortReason::KeyUp:       return "key_up";
        case AbortReason::GatesLost:   return "gates_lost";
        case AbortReason::Disabled:    return "disabled";
        case AbortReason::NoCharge:    return "no_charge";
        case AbortReason::ChargeEnded: return "charge_ended";
        case AbortReason::Stalled:     return "stalled";
        case AbortReason::Timeout:     return "timeout";
    }
    return "unknown";
}

const char* PhaseTag(Phase phase) {
    switch (phase) {
        case Phase::Idle:     return "idle";
        case Phase::Waiting:  return "waiting";
        case Phase::Charging: return "charging";
        case Phase::Released: return "released";
        case Phase::Aborted:  return "aborted";
    }
    return "idle";
}

}  // namespace

const char* SnipeTimingPlugin::GetName() const {
    return "Snipe Timing";
}

void SnipeTimingPlugin::BindImGui() {
    if (ctx()->ImGuiContext) ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
    // This DLL has its own ImGui copy; its word-wrap tables are filled by the
    // font atlas build in this module (the macro below also does it at load).
    ImTextInitClassifiers();
}

void SnipeTimingPlugin::UpdateLanguage() {
    Text::SetLanguage(ctx()->Lang.UiLanguage());
}

void SnipeTimingPlugin::MarkDirty() {
    m_dirty = true;
}

void SnipeTimingPlugin::OnEnable(bool isGameAttached) {
    if (!HostCompatible()) {
        ctx()->Log.Error("Snipe Timing: this POEFixer version is too old for the plugin (SDK v6 required)");
        return;
    }
    BindImGui();
    UpdateLanguage();

    const std::filesystem::path dir = DirectoryPath();
    bool loaded = false;
    if (!dir.empty()) loaded = m_settings.Load(dir);
    if (!dir.empty() && !loaded) {
        std::error_code ec;
        if (std::filesystem::exists(Settings::FilePath(dir), ec))
            ctx()->Log.Warn("Snipe Timing: config/settings.json could not be parsed - using defaults");
    }

    m_loaded = true;
    m_dirty = false;
    m_timer.Reset();
    m_prevPhase = Phase::Idle;
    m_snipe = {};
    m_timing = {};
    m_snipeAt = 0;
    m_releaseFlashUntil = 0;
    m_pendingReleaseAt = 0;
    m_releaseAnim.clear();
    m_lastResult = ReleaseResult::Unknown;
    m_resultFlashUntil = 0;
    m_perfectCount = 0;
    m_missCount = 0;
    m_lastError.clear();
    m_errorAt = 0;
    m_bindWaiting = false;
    m_bindAllUp = false;
    m_prevKeyDown = false;
    m_probePressAt = 0;
    m_probeTailUntil = 0;
    m_probeError.clear();
    m_guardVk = 0;
    for (bool& down : m_bindPrev) down = false;

    ApplyInputBinding();

    auto& events = const_cast<PluginSDK::EventsService&>(ctx()->Events);
    m_frameTok = events.OnFrame([this] {
        try {
            OnFrame();
        } catch (...) {
            m_timer.Reset();
            ctx()->Log.Error("Snipe Timing: frame tick threw; timer reset");
        }
    });

    const std::string bound = m_settings.bindVk ? std::string("bound") : std::string("not bound");
    ctx()->Log.Info(("Snipe Timing enabled (key " + bound + ")").c_str());
    (void)isGameAttached;
}

void SnipeTimingPlugin::OnDisable() {
    auto& events = const_cast<PluginSDK::EventsService&>(ctx()->Events);
    if (m_frameTok.Valid()) events.Unsubscribe(m_frameTok);
    m_frameTok = {};
    if (m_loaded) SaveSettings();
    m_bindWaiting = false;
    m_timer.Reset();
    m_snipe = {};
    m_timing = {};
    m_probe.Stop();
    m_keyGuard.Uninstall();
    m_guardVk = 0;
    m_loaded = false;
    ctx()->Log.Info("Snipe Timing disabled");
}

void SnipeTimingPlugin::SaveSettings() {
    if (!m_loaded || !m_dirty) return;
    const std::filesystem::path dir = DirectoryPath();
    if (dir.empty()) return;
    if (m_settings.Save(dir)) {
        m_dirty = false;
    } else {
        const uint64_t now = NowMs();
        if (m_errorAt == 0 || now - m_errorAt > 5000) {
            m_errorAt = now;
            ctx()->Log.Error("Snipe Timing: could not write config/settings.json");
        }
    }
}

void SnipeTimingPlugin::ApplyInputBinding() {
    const bool wantHook = m_settings.blockRepeat && Input::IsKeyboardVk(m_settings.bindVk);
    if (m_settings.bindVk != m_guardVk) {
        m_keyGuard.SetKey(m_settings.bindVk);
        m_guardVk = m_settings.bindVk;
    }
    if (wantHook && !m_keyGuard.Installed()) {
        if (!m_keyGuard.Install())
            ctx()->Log.Warn("Snipe Timing: keyboard auto-repeat guard could not be installed");
    } else if (!wantHook && m_keyGuard.Installed()) {
        m_keyGuard.Uninstall();
    }
}

bool SnipeTimingPlugin::StableGates() const {
    if (!HostCompatible()) return false;
    if (!ctx()->Game.IsInGame()) return false;
    if (ctx()->Game.IsMenuVisible()) return false;
    if (ctx()->Game.GetState() != PluginSDK::GameState::InGame) return false;
    if (!Input::ForegroundIsGame(ctx()->Game.GetGameWindow())) return false;
    if (ctx()->Game.IsHostAutomationActive()) return false;
    return true;
}

bool SnipeTimingPlugin::CanFireNow() const {
    return m_settings.bindVk != 0 && StableGates();
}

int SnipeTimingPlugin::CurrentTargetMs() const {
    const int anchored = m_timer.TargetMs();
    return anchored > 0 ? anchored : m_timing.releaseMs;
}

void SnipeTimingPlugin::OnFrame() {
    if (!m_loaded) return;

    const uint64_t now = NowMs();
    const bool keyDown = m_settings.bindVk > 0 && Input::IsDown(m_settings.bindVk);
    const bool probeOn = m_settings.probe && m_loaded;
    const bool tail = now < m_probeTailUntil;

    // Per-frame reads while a channel can be running; the idle rate only feeds
    // the diagnostics card.
    const bool fast = keyDown || tail;
    const uint64_t readInterval = fast ? 0 : 300;
    if (fast || now - m_snipeAt >= readInterval) {
        m_snipe = Game::Read(ctx(), m_settings);
        m_snipeAt = now;
    }

    m_timing = ComputeTiming(m_settings, m_snipe.attackMs, m_snipe.channelPct,
                             m_snipe.minChannelMs, m_snipe.windowPct, m_snipe.windowMs,
                             m_snipe.windowScalePermille);

    const bool stable = StableGates();
    const bool snipeOk = !m_settings.requireSnipe || m_snipe.found;
    const bool armable = stable && snipeOk;
    const bool autoRelease = m_settings.enabled && m_settings.bindVk != 0;

    ApplyInputBinding();
    m_keyGuard.SetArmed(stable && m_settings.enabled);

    // A lingering SnipeChannelEnd/EndPerfect from the previous shot must not
    // count as this press's charge: only SnipeChannel itself confirms it. The
    // start of the clock is the name match; the generic "using ability" flag
    // only keeps the hold alive once the channel is already known.
    const bool chargeStart = m_settings.chargeAnim.empty()
        ? m_snipe.usingAbility
        : (m_snipe.chargeAnim && !Game::ContainsNoCase(m_snipe.animation, "end"));
    const bool chargeActive = chargeStart || m_snipe.usingAbility;

    TickInput input;
    input.nowMs = now;
    input.keyDown = keyDown;
    input.armable = armable;
    input.autoRelease = autoRelease;
    input.canFire = CanFireNow();
    input.chargeStart = chargeStart;
    input.chargeActive = chargeActive;
    input.anchorCharge = m_settings.anchorCharge;
    input.trackLive = m_settings.trackLive;
    input.attackMs = m_snipe.attackMs;
    input.channelPct = m_snipe.channelPct;
    input.minChannelMs = m_snipe.minChannelMs;
    input.windowPct = m_snipe.windowPct;
    input.windowMs = m_snipe.windowMs;
    input.offsetMs = m_settings.offsetMs;
    input.fixedHoldMs = m_settings.fixedHoldMs;
    input.windowScalePermille = m_snipe.windowScalePermille;
    input.releasePct = m_settings.releasePct;

    const TickResult result = m_timer.Tick(input);
    const Phase phase = m_timer.GetPhase();
    const bool abortedNow = phase == Phase::Aborted && m_prevPhase != Phase::Aborted;

    if (result.chargeStarted) {
        ctx()->Log.Debug(("Snipe Timing: charge started, target " +
                          FormatMs(m_timer.TargetMs()) + " at attack " +
                          FormatMs(m_timer.AnchorAttackMs())).c_str());
    }
    if (abortedNow) {
        ctx()->Log.Debug(("Snipe Timing: aborted (" +
                          std::string(AbortText(m_timer.GetAbortReason())) + ")").c_str());
    }
    m_prevPhase = phase;

    // Probe: one row per frame while held and during the tail. Opened on the
    // first press and kept open for the whole plugin session.
    if (probeOn) {
        if (keyDown && !m_prevKeyDown) {
            if (!m_probe.Active()) {
                const std::filesystem::path dir = DirectoryPath();
                if (!dir.empty() && !m_probe.Start(dir))
                    m_probeError = m_probe.Error();
            }
            m_probePressAt = now;
            m_probeTailUntil = now + 600;
        }
        if (m_probe.Active() && (keyDown || now < m_probeTailUntil)) {
            const uint64_t rel = m_probePressAt ? now - m_probePressAt : 0;
            const char* event = "";
            if (keyDown && !m_prevKeyDown) event = "press";
            else if (result.chargeStarted) event = "charge_start";
            else if (result.injectRelease) event = "release_injected";
            else if (abortedNow) event = "abort";
            else if (!keyDown && m_prevKeyDown) event = "key_up";
            m_probe.Row(now, rel, m_snipe, CurrentTargetMs(), keyDown,
                        PhaseTag(phase), event, m_timer.ChargeElapsedMs(now),
                        m_timer.ProgressPermille(now), m_timer.AnchorAttackMs(),
                        AbortText(m_timer.GetAbortReason()));
        }
    }
    m_prevKeyDown = keyDown;

    if (result.injectRelease) {
        std::string error;
        if (Input::Release(m_settings.bindVk, error)) {
            m_keyGuard.NotifyInjectedRelease();
            m_releaseFlashUntil = now + 700;
            m_lastError.clear();
            m_probeTailUntil = now + 600;
            m_pendingReleaseAt = now;
            m_releaseAnim = m_snipe.animation;
            m_lastResult = ReleaseResult::Unknown;
            ctx()->Log.Debug(("Snipe Timing: released after " + FormatMs(m_timer.LastHoldMs()) +
                              " (charge " + FormatMs(m_timer.LastChargeMs()) + ")").c_str());
        } else {
            m_lastError = error;
            m_errorAt = now;
            ctx()->Log.Error(("Snipe Timing: release failed: " + error).c_str());
        }
    }

    // The game answers a perfect release with SnipeChannelEndPerfect; a non-perfect
    // one plays SnipeChannelEnd. That is a live pass/fail signal, not a timer guess.
    if (m_pendingReleaseAt != 0) {
        const std::string& animation = m_snipe.animation;
        if (m_lastResult == ReleaseResult::Unknown && !animation.empty() &&
            animation != m_releaseAnim) {
            if (Game::ContainsNoCase(animation, "perfect")) {
                m_lastResult = ReleaseResult::Perfect;
                ++m_perfectCount;
                m_resultFlashUntil = now + 900;
                ctx()->Log.Debug("Snipe Timing: release confirmed perfect");
            } else if (Game::ContainsNoCase(animation, "SnipeChannelEnd")) {
                m_lastResult = ReleaseResult::Miss;
                ++m_missCount;
                m_resultFlashUntil = now + 900;
                ctx()->Log.Debug("Snipe Timing: release was not perfect");
            }
        }
        if (now - m_pendingReleaseAt > 1200) m_pendingReleaseAt = 0;
    }

    if (!m_lastError.empty() && now - m_errorAt > 8000) m_lastError.clear();
}

}  // namespace SnipeTiming

using SnipeTiming::SnipeTimingPlugin;

extern "C" PLUGIN_API PluginSDK::Plugin* CreatePlugin() { return new SnipeTimingPlugin(); }
extern "C" PLUGIN_API void DestroyPlugin(PluginSDK::Plugin* plugin) { delete plugin; }

POEFIXER_PLUGIN_INFO(
    "SnipeTiming",
    "Snipe Timing",
    SNIPE_TIMING_VERSION,
    "tolik",
    "Releases the Snipe charge from live game state at the perfect-timing window.")

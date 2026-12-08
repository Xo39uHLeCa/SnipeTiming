// SnipeTimingPlugin.h - plugin class: lifecycle, the per-frame state read and
// the state the settings panel and the pill display.
#pragma once

#include "../../../POEFixer/plugin_sdk/PluginSDK.h"

#include "Settings.h"
#include "game/SnipeProbe.h"
#include "game/SnipeReader.h"
#include "input/KeyGuard.h"
#include "timing/ReleaseTimer.h"
#include "timing/Timing.h"

#include <cstdint>
#include <string>

namespace SnipeTiming {

enum class ReleaseResult { Unknown, Perfect, Miss };

class SnipeTimingPlugin : public PluginSDK::Plugin {
public:
    const char* GetName() const override;
    void OnEnable(bool isGameAttached) override;
    void OnDisable() override;
    void DrawSettings() override;
    void DrawUI() override;
    bool WantsOverlay() const override;
    void SaveSettings() override;

private:
    void OnFrame();
    void BindImGui();
    void UpdateLanguage();
    void ApplyInputBinding();

    bool StableGates() const;
    bool CanFireNow() const;
    int  CurrentTargetMs() const;

    void StartBind();
    void CancelBind();
    void PollBindCapture(uint64_t nowMs);
    void DrawBindRow();
    void DrawMainCard();
    void DrawTimingCard();
    void DrawFiltersCard();
    void DrawProbeCard();
    void DrawDiagnosticsCard();

    void MarkDirty();

    Settings m_settings;
    bool m_loaded = false;
    bool m_dirty = false;

    ReleaseTimer m_timer;
    Phase m_prevPhase = Phase::Idle;
    Game::SnipeSnapshot m_snipe;
    SkillTiming m_timing;
    uint64_t m_snipeAt = 0;

    Game::SnipeProbe m_probe;
    std::string m_probeError;
    uint64_t m_probePressAt = 0;
    uint64_t m_probeTailUntil = 0;
    bool m_prevKeyDown = false;

    Input::KeyGuard m_keyGuard;
    int m_guardVk = 0;

    PluginSDK::EventsService::Token m_frameTok{};

    // Key binding: the click that starts the capture must be released first.
    bool m_bindWaiting = false;
    bool m_bindAllUp = false;
    bool m_bindPrev[256] = {};
    uint64_t m_bindStarted = 0;

    uint64_t m_releaseFlashUntil = 0;

    // Post-release confirmation from the game's own end animation: the perfect
    // end clip plays when the release landed inside the window.
    uint64_t m_pendingReleaseAt = 0;
    std::string m_releaseAnim;
    ReleaseResult m_lastResult = ReleaseResult::Unknown;
    uint64_t m_resultFlashUntil = 0;
    int m_perfectCount = 0;
    int m_missCount = 0;

    std::string m_lastError;
    uint64_t m_errorAt = 0;
};

}  // namespace SnipeTiming

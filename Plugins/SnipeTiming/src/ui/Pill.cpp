// Pill.cpp - the in-game status pill: charge progress, the release and the
// game's own perfect/miss confirmation. Display only; it never captures input.
#include "../SnipeTimingPlugin.h"

#include "../Clock.h"
#include "../Text.h"

#include <imgui/imgui.h>

#include <algorithm>
#include <cstdio>

namespace SnipeTiming {

namespace {

const char* T(const char* en, const char* ru) { return Text::T(en, ru); }

ImU32 WithAlpha(ImU32 color, float alpha) {
    const ImU32 a = static_cast<ImU32>((color >> IM_COL32_A_SHIFT) & 0xFF);
    const ImU32 faded = static_cast<ImU32>(static_cast<float>(a) * std::clamp(alpha, 0.0f, 1.0f));
    return (color & ~IM_COL32_A_MASK) | (faded << IM_COL32_A_SHIFT);
}

}  // namespace

bool SnipeTimingPlugin::WantsOverlay() const { return true; }

void SnipeTimingPlugin::DrawUI() {
    BindImGui();
    UpdateLanguage();
    if (!m_loaded || !m_settings.showPill) return;
    if (!ctx()->Game.IsInGame() || !ctx()->Game.IsForeground()) return;
    if (ctx()->Game.IsMenuVisible()) return;

    const uint64_t now = NowMs();
    const Phase phase = m_timer.GetPhase();
    const bool holding = phase == Phase::Holding;
    const bool resultFlash = now < m_resultFlashUntil;
    const bool released = (phase == Phase::Released || phase == Phase::Idle) &&
                          (now < m_releaseFlashUntil || resultFlash);
    if (!holding && !released) return;

    PluginSDK::ScreenSize screen = ctx()->Game.GetScreenSize();
    float width = screen.Width;
    float height = screen.Height;
    if (width < 32.0f || height < 32.0f) {
        const ImGuiIO& io = ImGui::GetIO();
        width = io.DisplaySize.x;
        height = io.DisplaySize.y;
    }
    if (width < 32.0f || height < 32.0f) return;

    const float panelW = 296.0f;
    const float panelH = 42.0f;
    const ImVec2 p0((width - panelW) * 0.5f, 28.0f);
    const ImVec2 p1(p0.x + panelW, p0.y + panelH);

    ImU32 accent = IM_COL32(255, 170, 60, 255);
    const char* title = T("SNIPE", "СНАЙП");
    char value[96];
    float progress = 0.0f;

    if (holding) {
        const int permille = m_timer.ProgressPermille(now);
        progress = permille < 0 ? 0.0f : static_cast<float>(permille) / 1000.0f;
        const int target = (std::max)(m_timing.releaseMs, 1);
        const int remaining = (std::max)(0, target - static_cast<int>(now - m_timer.PressedAtMs()));
        std::snprintf(value, sizeof(value), "%d ms", remaining);
    } else if (resultFlash) {
        const bool perfect = m_lastResult == ReleaseResult::Perfect;
        accent = perfect ? IM_COL32(80, 220, 120, 255) : IM_COL32(235, 90, 90, 255);
        progress = 1.0f;
        std::snprintf(value, sizeof(value), "%s",
                      perfect ? T("PERFECT", "ИДЕАЛЬНО") : T("MISS", "МИМО"));
    } else {
        accent = IM_COL32(90, 170, 255, 255);
        progress = 1.0f;
        std::snprintf(value, sizeof(value), "%s  %d ms", T("RELEASED", "ОТПУЩЕНО"),
                      m_timer.LastHoldMs());
    }

    float alpha = 1.0f;
    if (!holding) {
        const uint64_t until = resultFlash ? m_resultFlashUntil : m_releaseFlashUntil;
        const uint64_t span = resultFlash ? 900 : 700;
        if (until > now && until - now < span)
            alpha = static_cast<float>(until - now) / static_cast<float>(span);
    }

    ImDrawList* draw = ImGui::GetBackgroundDrawList();
    if (!draw) return;
    const ImU32 background = WithAlpha(IM_COL32(10, 10, 12, 200), alpha);
    const ImU32 border = WithAlpha(accent, alpha);
    draw->AddRectFilled(p0, p1, background, 7.0f);
    draw->AddRect(p0, p1, border, 7.0f, 0, 1.5f);

    const float barH = 5.0f;
    const ImVec2 bar0(p0.x + 7.0f, p1.y - barH - 6.0f);
    const ImVec2 bar1(p1.x - 7.0f, p1.y - 6.0f);
    draw->AddRectFilled(bar0, bar1, WithAlpha(IM_COL32(255, 255, 255, 38), alpha), 2.0f);
    if (progress > 0.0f) {
        ImVec2 fill = bar1;
        fill.x = bar0.x + (bar1.x - bar0.x) * std::clamp(progress, 0.0f, 1.0f);
        draw->AddRectFilled(bar0, fill, WithAlpha(accent, alpha), 2.0f);
    }

    ImFont* font = ImGui::GetFont();
    const float fontSize = ImGui::GetFontSize();
    if (font) {
        char line[128];
        std::snprintf(line, sizeof(line), "%s   %s", title, value);
        const ImVec2 textSize = font->CalcTextSizeA(fontSize, 10000.0f, 0.0f, line);
        const ImVec2 textPos(p0.x + (panelW - textSize.x) * 0.5f, p0.y + 8.0f);
        draw->AddText(font, fontSize, textPos, WithAlpha(IM_COL32(245, 245, 245, 255), alpha), line);
    }
}

}  // namespace SnipeTiming

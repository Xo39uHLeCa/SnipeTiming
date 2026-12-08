// SettingsPanel.cpp - the plugin's tab. Every visible label here follows the
// host's program language (Text.h); diagnostics show raw game identifiers.
#include "../SnipeTimingPlugin.h"

#include "../Clock.h"
#include "../Text.h"
#include "../input/Win32Input.h"

#include <imgui/imgui.h>
#include <imgui/IconsFontAwesome6.h>
#include <plugin_sdk/PluginUi.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>

namespace SnipeTiming {

namespace {

inline const char* T(const char* en, const char* ru) { return Text::T(en, ru); }

const char* PhaseText(Phase phase) {
    switch (phase) {
        case Phase::Idle:     return T("idle", "ожидание");
        case Phase::Waiting:  return T("waiting for the charge", "ждём анимацию заряда");
        case Phase::Charging: return T("charging", "заряд");
        case Phase::Released: return T("released", "отпущено");
        case Phase::Aborted:  return T("aborted", "отменено");
    }
    return T("idle", "ожидание");
}

const char* AbortTextUi(AbortReason reason) {
    switch (reason) {
        case AbortReason::None:        return T("none", "нет");
        case AbortReason::KeyUp:       return T("key released", "клавиша отпущена");
        case AbortReason::GatesLost:   return T("game gates changed", "условия игры изменились");
        case AbortReason::Disabled:    return T("disabled", "выключено");
        case AbortReason::NoCharge:    return T("the charge never started", "заряд не начался");
        case AbortReason::ChargeEnded: return T("the channel ended", "канал закончился");
        case AbortReason::Stalled:     return T("timer stalled", "таймер завис");
        case AbortReason::Timeout:     return T("timeout", "таймаут");
    }
    return T("none", "нет");
}

std::string FormatMs(int ms) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d ms", ms);
    return buffer;
}

}  // namespace

void SnipeTimingPlugin::StartBind() {
    m_bindWaiting = true;
    m_bindAllUp = false;
    m_bindStarted = NowMs();
    for (int vk = 0; vk < 256; ++vk) m_bindPrev[vk] = Input::IsDown(vk);
}

void SnipeTimingPlugin::CancelBind() {
    m_bindWaiting = false;
    m_bindAllUp = false;
}

void SnipeTimingPlugin::PollBindCapture(uint64_t nowMs) {
    if (!m_bindWaiting) return;
    if (nowMs - m_bindStarted > 8000) {
        CancelBind();
        return;
    }

    bool anyDown = false;
    int captured = 0;
    for (int vk = 0; vk < 256; ++vk) {
        if (vk == 0) continue;
        const bool down = Input::IsDown(vk);
        anyDown = anyDown || down;
        if (m_bindAllUp && down && !m_bindPrev[vk]) captured = vk;
        m_bindPrev[vk] = down;
    }
    // The click that opened the capture is still down on the next frame: wait for
    // every button and key to be released before accepting a new edge.
    if (!anyDown) m_bindAllUp = true;

    if (captured != 0) {
        if (captured == VK_ESCAPE) {
            CancelBind();
            return;
        }
        m_settings.bindVk = captured;
        m_timer.Reset();
        m_keyGuard.ResetState();
        ApplyInputBinding();
        MarkDirty();
        CancelBind();
    }
}

void SnipeTimingPlugin::DrawBindRow() {
    const char* label = T("Snipe key", "Клавиша снайпа");
    const PluginUi::LabelColumn col({label});
    col.Row(label);

    if (m_bindWaiting) {
        if (PluginUi::SubtleButton(T("Press a key or mouse button... (Esc)",
                                   "Нажми клавишу или кнопку мыши... (Esc)"))) {
            CancelBind();
        }
        PluginUi::Tip(T("The next key or mouse button you press is bound. Esc cancels. Left, right,\n"
                        "middle and the two side buttons are all accepted.",
                        "Следующая нажатая клавиша или кнопка мыши будет привязана. Esc отменяет.\n"
                        "Принимаются левая, правая, средняя и две боковые кнопки."));
        PollBindCapture(NowMs());
    } else {
        char button[192];
        std::snprintf(button, sizeof(button), "%s###bindKey", PluginUi::KeyName(m_settings.bindVk));
        if (ImGui::Button(button)) StartBind();
        ImGui::SameLine();
        if (PluginUi::SubtleButton(T("Clear", "Сброс"))) {
            m_settings.bindVk = 0;
            m_timer.Reset();
            m_keyGuard.ResetState();
            ApplyInputBinding();
            MarkDirty();
        }
        PluginUi::Tip(T("Click, then press the key or mouse button Snipe is on. The plugin sends only\n"
                        "the release; the press is always yours. A mouse button (right is the usual\n"
                        "Snipe bind) avoids keyboard auto-repeat entirely.",
                        "Нажми, затем нажми ту клавишу или кнопку мыши, на которой стоит Snipe.\n"
                        "Плагин отправляет только отпускание; нажатие всегда твоё. Кнопка мыши\n"
                        "(обычно правая) полностью избавляет от автоповтора клавиатуры."));
    }
}

void SnipeTimingPlugin::DrawMainCard() {
    PluginUi::BeginCard("##main");
    PluginUi::Heading(ICON_FA_CROSSHAIRS, T("Auto-release", "Автоотпускание"),
                      T("Press and hold the bound key yourself; the plugin only sends the release.",
                        "Нажимай и держи привязанную клавишу сам; плагин отправляет только отпускание."));
    if (PluginUi::Check(T("Enable auto-release", "Включить автоотпускание"), "enabled",
                        &m_settings.enabled,
                        T("The master switch. Off leaves every setting and the probe in place.",
                          "Главный выключатель. Выключение сохраняет настройки и пробу."))) {
        MarkDirty();
    }
    DrawBindRow();
    PluginUi::Hint(T("The game must be the foreground window. The plugin stays out of the way\n"
                     "while POEFixer automation is driving the game.",
                     "Игра должна быть активным окном. Плагин не вмешивается, пока автоматизация\n"
                     "POEFixer управляет игрой."));
    PluginUi::EndCard();
}

void SnipeTimingPlugin::DrawTimingCard() {
    PluginUi::BeginCard("##timing");
    PluginUi::Heading(ICON_FA_STOPWATCH, T("Channel model", "Модель канала"),
                      T("The clock starts at the charge animation and follows the skill's live\n"
                        "attack time for the whole channel. Snipe's data: channel ends at 133% of\n"
                        "attack time, the perfect window is the last 33%.",
                        "Отсчёт идёт от анимации заряда и следует за живой скоростью атаки скилла\n"
                        "весь канал. Данные Snipe: канал заканчивается на 133% времени атаки,\n"
                        "окно идеального тайминга — последние 33%."));

    if (m_snipe.found) {
        char line[256];
        std::snprintf(line, sizeof(line),
                      T("Live: attack %d ms, channel %d ms, window %d ms, release %d ms",
                        "Сейчас: атака %d мс, канал %d мс, окно %d мс, отпускание %d мс"),
                      m_timing.attackMs, m_timing.channelMs, m_timing.windowMs, m_timing.releaseMs);
        ImGui::TextUnformatted(line);
        if (m_snipe.windowScalePermille != 1000) {
            char windowLine[256];
            std::snprintf(windowLine, sizeof(windowLine),
                          T("Supports shorten the window: %d ms live (%d of %d base, %d%%)",
                            "Саппорты сокращают окно: %d мс сейчас (%d из %d базы, %d%%)"),
                          m_timing.windowMs, m_snipe.windowEffectiveMs, m_snipe.windowMs,
                          m_snipe.windowScalePermille / 10);
            ImGui::TextUnformatted(windowLine);
        }
        if (!m_timing.fromSkill)
            PluginUi::Hint(T("The game did not evaluate an attack time: the fixed hold is used.",
                             "Игра не рассчитала время атаки: используется фиксированное удержание."));
    } else {
        PluginUi::Hint(T("Snipe not found yet: bind the key while the skill is socketed.",
                         "Snipe пока не найден: привяжи клавишу, когда скилл вставлен."));
    }

    if (PluginUi::Check(T("Start at the charge animation", "Старт от анимации заряда"), "anchorCharge",
                        &m_settings.anchorCharge,
                        T("Start the clock when SnipeChannel appears, not when the key goes down.\n"
                          "A Snipe queued behind another attack then starts its window from its own\n"
                          "first frame instead of from the earlier press. Off uses the press time.",
                          "Считать время от появления SnipeChannel, а не от нажатия клавиши. Snipe,\n"
                          "поставленный в очередь после другой атаки, тогда считается от своего первого\n"
                          "кадра, а не от раннего нажатия. Выключено — отсчёт от нажатия."))) {
        MarkDirty();
    }
    if (PluginUi::Check(T("Follow live attack speed", "Следить за живой скоростью атаки"), "trackLive",
                        &m_settings.trackLive,
                        T("Keep reading the attack time while the channel runs. A chill, a curse or a\n"
                          "buff that changes it mid-channel moves the release with the animation\n"
                          "instead of leaving it at the value from the first frame.",
                          "Продолжать читать время атаки во время канала. Chill, проклятие или бафф,\n"
                          "изменившие его посреди канала, сдвигают отпускание вместе с анимацией,\n"
                          "а не оставляют его на значении первого кадра."))) {
        MarkDirty();
    }

    const char* channelLabel = T("Channel end, % of attack", "Конец канала, % атаки");
    const char* minLabel = T("Minimum channel", "Минимальный канал");
    const char* windowPctLabel = T("Window, % of attack (0 = flat)", "Окно, % атаки (0 = фикс.)");
    const char* windowLabel = T("Flat window length", "Фикс. длина окна");
    const char* positionLabel = T("Release in window, %", "Точка в окне, %");
    const char* offsetLabel = T("Fine tune", "Поправка");
    const char* fixedLabel = T("Fixed fallback", "Фикс. запасное");
    const PluginUi::LabelColumn col({channelLabel, minLabel, windowPctLabel, windowLabel,
                                     positionLabel, offsetLabel, fixedLabel});

    if (PluginUi::SliderIntRow(col, channelLabel, "##channelPct", &m_settings.channelPct, 50, 400, "%d %%",
                               T("Channel length as a percentage of the skill's attack time.\n"
                                 "133 is Snipe's own channel_end_duration value.",
                                 "Длина канала в процентах от времени атаки скилла.\n"
                                 "133 — собственное значение Snipe channel_end_duration."))) {
        MarkDirty();
    }
    if (PluginUi::SliderIntRow(col, minLabel, "##minChannel", &m_settings.minChannelMs, 0, 3000, "%d ms",
                               T("Lower bound for the channel; Snipe's base_minimum_channel_time is 300 ms.",
                                 "Нижняя граница канала; base_minimum_channel_time у Snipe — 300 мс."))) {
        MarkDirty();
    }
    if (PluginUi::SliderIntRow(col, windowPctLabel, "##windowPct", &m_settings.windowPct, 0, 100, "%d %%",
                               T("The perfect window as a share of attack time. 33 means the window is the\n"
                                 "last third of the channel (from attack time to channel end).",
                                 "Окно идеального тайминга как доля времени атаки. 33 — окно занимает\n"
                                 "последнюю треть канала (от времени атаки до конца канала)."))) {
        MarkDirty();
    }
    if (PluginUi::SliderIntRow(col, windowLabel, "##windowMs", &m_settings.windowMs, 0, 2000, "%d ms",
                               T("Used only when the window percentage above is 0. Snipe's\n"
                                 "perfect_timing_window_base is 300 ms.",
                                 "Используется только когда процент окна выше равен 0. У Snipe\n"
                                 "perfect_timing_window_base — 300 мс."))) {
        MarkDirty();
    }
    if (PluginUi::SliderIntRow(col, positionLabel, "##releasePct", &m_settings.releasePct, 0, 100, "%d %%",
                               T("Where inside the perfect window the release goes: 0 is the moment the\n"
                                 "window opens, 50 the middle, 100 the channel end. Lower values feel\n"
                                 "earlier; if the pill starts showing MISS, raise it by 5-10.",
                                 "Где внутри идеального окна происходит отпускание: 0 — момент открытия\n"
                                 "окна, 50 — середина, 100 — конец канала. Меньше — раньше; если индикатор\n"
                                 "начал показывать MISS, подними на 5-10."))) {
        MarkDirty();
    }
    if (PluginUi::SliderIntRow(col, offsetLabel, "##offset", &m_settings.offsetMs,
                               kOffsetMinMs, kOffsetMaxMs, "%+d ms",
                               T("Moves the release later (positive) or earlier (negative). Use it to\n"
                                 "compensate for input and animation latency.",
                                 "Сдвигает отпускание позже (плюс) или раньше (минус). Компенсирует\n"
                                 "задержку ввода и анимации."))) {
        MarkDirty();
    }
    if (PluginUi::SliderIntRow(col, fixedLabel, "##fixed", &m_settings.fixedHoldMs,
                               kHoldMinMs, kHoldMaxMs, "%d ms",
                               T("Used only when the game has not evaluated an attack time for the skill.",
                                 "Используется только если игра не рассчитала время атаки скилла."))) {
        MarkDirty();
    }
    PluginUi::EndCard();
}

void SnipeTimingPlugin::DrawFiltersCard() {
    PluginUi::BeginCard("##filters");
    PluginUi::Heading(ICON_FA_SHIELD_HALVED, T("Filters", "Фильтры"),
                      T("Extra checks before a release is sent.",
                        "Дополнительные проверки перед отправкой отпускания."));

    if (PluginUi::Check(T("Require the Snipe skill", "Требовать скилл Snipe"), "requireSnipe",
                        &m_settings.requireSnipe,
                        T("Only act while an active skill whose name contains the search text is on the\n"
                          "player. Stops a release on other skills that share the same key.",
                          "Работать только когда у игрока есть активный скилл, имя которого содержит\n"
                          "поисковый текст. Не даёт отпускать чужие скиллы на той же клавише."))) {
        MarkDirty();
    }

    const char* findLabel = T("Search text", "Поисковый текст");
    const PluginUi::LabelColumn col({findLabel});
    col.Row(findLabel);
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%s", m_settings.chargeAnim.c_str());
    if (ImGui::InputText("##animFind", buffer, sizeof(buffer))) {
        m_settings.chargeAnim = buffer;
        MarkDirty();
    }
    PluginUi::Tip(T("Matched case-insensitively against the internal skill name and the current\n"
                    "animation name. The default is snipe.",
                    "Сравнивается без учёта регистра с внутренним именем скилла и текущим именем\n"
                    "анимации. По умолчанию: snipe."));
    if (!m_snipe.animation.empty()) {
        if (PluginUi::SubtleButton(T("Use current animation", "Взять текущую анимацию"))) {
            m_settings.chargeAnim = m_snipe.animation;
            if (m_settings.chargeAnim.size() > 48) m_settings.chargeAnim.resize(48);
            MarkDirty();
        }
    }

    if (PluginUi::Check(T("Block keyboard auto-repeat", "Блокировать автоповтор клавиатуры"), "blockRepeat",
                        &m_settings.blockRepeat,
                        T("A low-level keyboard hook drops the OS auto-repeat of the bound key, so an\n"
                          "injected release is not read as a new press while you still hold the key.\n"
                          "Mouse buttons never repeat and ignore this.",
                          "Низкоуровневый хук клавиатуры отбрасывает автоповтор привязанной клавиши,\n"
                          "чтобы после инжектированного отпускания игра не начала заряд заново.\n"
                          "Кнопки мыши не повторяются, для них это не нужно."))) {
        MarkDirty();
    }
    if (PluginUi::Check(T("Show the status pill", "Показывать индикатор"), "showPill",
                        &m_settings.showPill,
                        T("A small charge bar at the top of the game while the key is held.",
                          "Небольшая полоса заряда вверху экрана, пока клавиша удерживается."))) {
        MarkDirty();
    }
    PluginUi::EndCard();
}

void SnipeTimingPlugin::DrawProbeCard() {
    PluginUi::BeginCard("##probe");
    PluginUi::Heading(ICON_FA_FLASK, T("State probe", "Проба состояния"),
                      T("Write one CSV row per frame while the bound key is held.\n"
                        "config/probe-*.csv in the plugin folder.",
                        "Пишет строку CSV на каждый кадр, пока клавиша удерживается.\n"
                        "config/probe-*.csv в папке плагина."));

    if (PluginUi::Check(T("Enable the probe", "Включить пробу"), "probe", &m_settings.probe,
                        T("Diagnostic only: nothing is sent. Use it to re-map the game stat ids after a\n"
                          "patch: the CSV records every skill stat and the animation at each frame.",
                          "Только диагностика: ничего не отправляется. Нужна, чтобы заново сопоставить\n"
                          "id статов после патча: CSV пишет все статы скилла и анимацию по кадрам."))) {
        MarkDirty();
        if (!m_settings.probe) m_probe.Stop();
    }
    if (m_probe.Active()) {
        ImGui::Text(T("File: %s", "Файл: %s"), m_probe.Path().filename().u8string().c_str());
        ImGui::Text(T("Rows: %llu", "Строк: %llu"), static_cast<unsigned long long>(m_probe.Rows()));
    } else {
        PluginUi::Hint(T("The file is created on the next press.",
                         "Файл создастся при следующем нажатии."));
    }
    if (!m_probeError.empty())
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", m_probeError.c_str());
    PluginUi::EndCard();
}

void SnipeTimingPlugin::DrawDiagnosticsCard() {
    const bool open = PluginUi::BeginDiagnostics(
        T("What the plugin currently reads from the game and the timer.",
          "Что плагин сейчас читает из игры и таймера."), "snipeDiag");
    if (!open) return;

    ImGui::Text(T("Snipe skill: %s", "Скилл Snipe: %s"),
                m_snipe.found ? T("found", "найден") : T("not found", "не найден"));
    if (m_snipe.found) {
        ImGui::Text(T("Name: %s", "Имя: %s"), m_snipe.name.c_str());
        ImGui::Text(T("Bar slot: %d    usable: %s", "Слот панели: %d    доступен: %s"),
                    m_snipe.slot, m_snipe.usable ? T("yes", "да") : T("no", "нет"));
        ImGui::Text(T("Stage: %d    size: %d    uses: %d    cooldown: %d ms",
                      "Стадия: %d    размер: %d    использований: %d    кулдаун: %d мс"),
                    m_snipe.useStage, m_snipe.currentSize, m_snipe.totalUses, m_snipe.cooldownMs);
        ImGui::Text(T("Attack: %d ms    attacks/s x100: %d    channel: %d ms    window: %d ms",
                      "Атака: %d мс    атак/с x100: %d    канал: %d мс    окно: %d мс"),
                    m_snipe.attackMs, m_snipe.apsX100, m_timing.channelMs, m_timing.windowMs);
        ImGui::Text(T("Window live: %d ms of %d base (scale %d%%)",
                      "Окно live: %d мс из %d базы (множитель %d%%)"),
                    m_snipe.windowEffectiveMs, m_snipe.windowMs, m_snipe.windowScalePermille / 10);
    }
    ImGui::Text(T("Using ability: %s    charge animation: %s",
                  "Использует способность: %s    анимация заряда: %s"),
                m_snipe.usingAbility ? T("yes", "да") : T("no", "нет"),
                m_snipe.chargeAnim ? T("yes", "да") : T("no", "нет"));
    ImGui::Text(T("Animation: %s (id %d, flags 0x%X)",
                  "Анимация: %s (id %d, флаги 0x%X)"),
                m_snipe.animation.empty() ? T("(empty)", "(пусто)") : m_snipe.animation.c_str(),
                m_snipe.animationId, m_snipe.actionFlags);
    ImGui::Text(T("Timer: %s    target: %d ms    last hold: %d ms (charge %d ms)",
                  "Таймер: %s    цель: %d мс    последнее удержание: %d мс (заряд %d мс)"),
                PhaseText(m_timer.GetPhase()),
                m_timer.TargetMs() > 0 ? m_timer.TargetMs() : m_timing.releaseMs,
                m_timer.LastHoldMs(), m_timer.LastChargeMs());
    if (m_timer.GetPhase() == Phase::Charging) {
        const uint64_t now = NowMs();
        ImGui::Text(T("Charge: %d ms in, %d ms left    attack: %d ms at start, %d ms now    progress %d%%",
                      "Заряд: %d мс прошло, %d мс осталось    атака: %d мс на старте, %d мс сейчас    прогресс %d%%"),
                    m_timer.ChargeElapsedMs(now), m_timer.RemainingMs(now),
                    m_timer.AnchorAttackMs(), m_timer.LiveAttackMs(),
                    m_timer.ProgressPermille(now) / 10);
    }
    if (m_timer.GetPhase() == Phase::Aborted)
        ImGui::Text(T("Abort reason: %s", "Причина отмены: %s"),
                    AbortTextUi(m_timer.GetAbortReason()));
    ImGui::Text(T("Last release: %s    perfect %d / miss %d",
                  "Последнее отпускание: %s    идеально %d / мимо %d"),
                m_lastResult == ReleaseResult::Perfect ? T("perfect", "идеально")
                    : m_lastResult == ReleaseResult::Miss ? T("miss", "мимо")
                                                          : T("pending", "ожидание"),
                m_perfectCount, m_missCount);
    ImGui::Text(T("Gates: foreground %s    menu %s    host automation %s",
                  "Проверки: окно игры %s    меню %s    автоматизация хоста %s"),
                Input::ForegroundIsGame(ctx()->Game.GetGameWindow()) ? T("yes", "да") : T("no", "нет"),
                ctx()->Game.IsMenuVisible() ? T("yes", "да") : T("no", "нет"),
                ctx()->Game.IsHostAutomationActive() ? T("yes", "да") : T("no", "нет"));
    ImGui::Text(T("Auto-repeat guard: %s", "Защита от автоповтора: %s"),
                m_keyGuard.Installed() ? T("installed", "установлена") : T("off", "выключена"));
    if (!m_lastError.empty()) ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", m_lastError.c_str());

    if (!m_snipe.stats.empty() && ImGui::TreeNode(T("Skill stats (set:id=value)", "Статы скилла (set:id=value)"))) {
        std::string text;
        for (const auto& s : m_snipe.stats) {
            char part[32];
            std::snprintf(part, sizeof(part), "%s%d:%d=%d", text.empty() ? "" : "  ", s.set, s.id, s.value);
            text += part;
        }
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::TreePop();
    }

    PluginUi::EndDiagnostics();
}

void SnipeTimingPlugin::DrawSettings() {
    BindImGui();
    UpdateLanguage();
    if (!HostCompatible()) {
        PluginUi::Hint(T("This POEFixer version is too old for the plugin (SDK v6 required).",
                         "Эта версия POEFixer слишком старая для плагина (нужен SDK v6)."));
        return;
    }

    ImGui::PushID("SnipeTiming");
    ImGui::Spacing();

    DrawMainCard();
    ImGui::Spacing();
    DrawTimingCard();
    ImGui::Spacing();
    DrawFiltersCard();
    ImGui::Spacing();
    DrawProbeCard();
    ImGui::Spacing();
    DrawDiagnosticsCard();

    ImGui::PopID();
}

}  // namespace SnipeTiming

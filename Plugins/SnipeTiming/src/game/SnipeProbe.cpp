#include "SnipeProbe.h"

#include <chrono>
#include <ctime>
#include <sstream>
#include <cstdio>
#include <cstring>

namespace SnipeTiming::Game {

namespace {

std::string Timestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
    localtime_s(&local, &tt);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    char buffer[40];
    std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", &local);
    std::snprintf(buffer + std::strlen(buffer), sizeof(buffer) - std::strlen(buffer), "-%03d",
                  static_cast<int>(ms.count()));
    return buffer;
}

std::string Sanitize(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c == ',' || c == ';' || c == '\n' || c == '\r' || c == '"') c = ' ';
    }
    return out;
}

}  // namespace

bool SnipeProbe::Start(const std::filesystem::path& pluginDir) {
    Stop();
    std::error_code ec;
    const std::filesystem::path dir = pluginDir / "config";
    std::filesystem::create_directories(dir, ec);
    m_path = dir / ("probe-" + Timestamp() + ".csv");
    m_out.open(m_path, std::ios::binary | std::ios::trunc);
    if (!m_out.is_open()) {
        m_error = "could not open the probe file";
        return false;
    }
    m_rows = 0;
    m_error.clear();
    m_out << "now_ms,rel_ms,phase,event,keydown,found,canuse,stage,size,uses,slot,"
             "attack_ms,release_ms,channel_pct,min_channel_ms,window_pct,window_ms,"
             "anim,anim_id,anim_match,flags,using_ability,"
             "charge_ms,units_permille,anchor_attack,abort,"
             "window_eff_ms,window_scale,"
             "stats\n";
    m_out.flush();
    return true;
}

void SnipeProbe::Stop() {
    if (m_out.is_open()) {
        m_out.flush();
        m_out.close();
    }
}

void SnipeProbe::Row(uint64_t nowMs, uint64_t relMs, const SnipeSnapshot& s,
                     int releaseMs, bool keyDown, const char* phase, const char* event,
                     int chargeMs, int unitsPermille, int anchorAttack, const char* abort) {
    if (!m_out.is_open()) return;

    std::ostringstream stats;
    bool first = true;
    for (const auto& st : s.stats) {
        if (!first) stats << ';';
        first = false;
        stats << st.set << ':' << st.id << '=' << st.value;
    }

    m_out << nowMs << ',' << relMs << ',' << (phase ? phase : "") << ','
          << (event ? event : "") << ',' << (keyDown ? 1 : 0) << ','
          << (s.found ? 1 : 0) << ',' << (s.usable ? 1 : 0) << ','
          << s.useStage << ',' << s.currentSize << ',' << s.totalUses << ','
          << s.slot << ',' << s.attackMs << ',' << releaseMs << ',' << s.channelPct << ','
          << s.minChannelMs << ',' << s.windowPct << ',' << s.windowMs << ','
          << Sanitize(s.animation) << ',' << s.animationId << ','
          << (s.chargeAnim ? 1 : 0) << ',' << s.actionFlags << ','
          << (s.usingAbility ? 1 : 0) << ',' << chargeMs << ',' << unitsPermille << ','
          << anchorAttack << ',' << (abort ? abort : "") << ','
          << s.windowEffectiveMs << ',' << s.windowScalePermille << ','
          << stats.str() << '\n';

    ++m_rows;
    if (m_rows % 16 == 0 || (event && *event) || (abort && *abort)) m_out.flush();
}

}  // namespace SnipeTiming::Game

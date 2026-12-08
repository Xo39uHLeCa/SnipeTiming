#include "Settings.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <system_error>

namespace SnipeTiming {

namespace {

int ClampInt(int value, int lo, int hi) {
    return (std::max)(lo, (std::min)(hi, value));
}

}  // namespace

bool Settings::Load(const std::filesystem::path& pluginDir) {
    const std::filesystem::path file = FilePath(pluginDir);
    std::error_code ec;
    if (!std::filesystem::exists(file, ec) || ec) return false;
    try {
        std::ifstream in(file, std::ios::binary);
        if (!in.is_open()) return false;
        nlohmann::json j;
        in >> j;
        if (!j.is_object()) return false;

        const int fileVersion = j.value("version", 1);

        enabled = j.value("enabled", enabled);
        bindVk = ClampInt(j.value("bindVk", bindVk), 0, 254);

        channelPct = ClampInt(j.value("channelPct", channelPct), 50, 400);
        minChannelMs = ClampInt(j.value("minChannelMs", minChannelMs), 0, 3000);
        windowPct = ClampInt(j.value("windowPct", windowPct), 0, 100);
        windowMs = ClampInt(j.value("windowMs", windowMs), 0, 2000);
        fixedHoldMs = ClampInt(j.value("fixedHoldMs", fixedHoldMs), kHoldMinMs, kHoldMaxMs);
        releasePct = ClampInt(j.value("releasePct", releasePct), 0, 100);
        offsetMs = ClampInt(j.value("offsetMs", offsetMs), kOffsetMinMs, kOffsetMaxMs);

        anchorCharge = j.value("anchorCharge", anchorCharge);
        trackLive = j.value("trackLive", trackLive);

        requireSnipe = j.value("requireSnipe", requireSnipe);
        chargeAnim = j.value("chargeAnim", chargeAnim);
        if (chargeAnim.size() > 48) chargeAnim.resize(48);
        blockRepeat = j.value("blockRepeat", blockRepeat);
        showPill = j.value("showPill", showPill);

        probe = j.value("probe", probe);

        statIdAps = ClampInt(j.value("statIdAps", statIdAps), 0, 100000);
        statIdAttackMs = ClampInt(j.value("statIdAttackMs", statIdAttackMs), 0, 100000);
        statIdChannelPct = ClampInt(j.value("statIdChannelPct", statIdChannelPct), 0, 100000);
        statIdMinChannelMs = ClampInt(j.value("statIdMinChannelMs", statIdMinChannelMs), 0, 100000);
        statIdWindowMs = ClampInt(j.value("statIdWindowMs", statIdWindowMs), 0, 100000);
        statIdWindowEffectiveMs = ClampInt(j.value("statIdWindowEffectiveMs", statIdWindowEffectiveMs), 0, 100000);
        statIdWindowLessPct = ClampInt(j.value("statIdWindowLessPct", statIdWindowLessPct), 0, 100000);
        statIdWindowPct = ClampInt(j.value("statIdWindowPct", statIdWindowPct), 0, 100000);

        // v4: the clock now starts at the charge animation and follows the live
        // attack time. Both are on by default; a v3 file simply had no say.
        // v3: the probe mapped the live stat ids and the window turned out to
        // scale with attack time. Old files carry 0/short values; adopt the new
        // defaults for fields the user never touched.
        if (fileVersion < 3) {
            if (windowPct == 0) windowPct = 33;
            if (statIdAttackMs == 0) statIdAttackMs = 20750;
            if (statIdChannelPct == 0) statIdChannelPct = 20314;
            if (statIdMinChannelMs == 0) statIdMinChannelMs = 17909;
            if (statIdWindowMs == 0) statIdWindowMs = 18370;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool Settings::Save(const std::filesystem::path& pluginDir) const {
    const std::filesystem::path file = FilePath(pluginDir);
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) return false;

    nlohmann::json j;
    j["version"] = 4;
    j["enabled"] = enabled;
    j["bindVk"] = bindVk;
    j["channelPct"] = channelPct;
    j["minChannelMs"] = minChannelMs;
    j["windowPct"] = windowPct;
    j["windowMs"] = windowMs;
    j["fixedHoldMs"] = fixedHoldMs;
    j["releasePct"] = releasePct;
    j["offsetMs"] = offsetMs;
    j["anchorCharge"] = anchorCharge;
    j["trackLive"] = trackLive;
    j["requireSnipe"] = requireSnipe;
    j["chargeAnim"] = chargeAnim;
    j["blockRepeat"] = blockRepeat;
    j["showPill"] = showPill;
    j["probe"] = probe;
    j["statIdAps"] = statIdAps;
    j["statIdAttackMs"] = statIdAttackMs;
    j["statIdChannelPct"] = statIdChannelPct;
    j["statIdMinChannelMs"] = statIdMinChannelMs;
    j["statIdWindowMs"] = statIdWindowMs;
    j["statIdWindowEffectiveMs"] = statIdWindowEffectiveMs;
    j["statIdWindowLessPct"] = statIdWindowLessPct;
    j["statIdWindowPct"] = statIdWindowPct;

    const std::filesystem::path tmp = file.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        out << j.dump(2) << "\n";
        out.flush();
        if (!out.good()) return false;
    }
    std::filesystem::remove(file, ec);
    ec.clear();
    std::filesystem::rename(tmp, file, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

}  // namespace SnipeTiming

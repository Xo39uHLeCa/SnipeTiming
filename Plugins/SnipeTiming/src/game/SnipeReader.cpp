#include "SnipeReader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace SnipeTiming::Game {

namespace {

constexpr int kStatBaseCast = 694;

std::string LowerAscii(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x80) c = static_cast<char>(std::tolower(u));
    }
    return out;
}

std::string Trim(const std::string& text) {
    size_t first = 0;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) ++first;
    size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) --last;
    return text.substr(first, last - first);
}

int SkillScore(const PluginSDK::ActiveSkill& skill) {
    int score = 0;
    if (skill.IsOnSkillBar) score += 4;
    if (skill.SkillSlotIndex >= 0) score += 2;
    if (!skill.SkillDetailsAddr) score -= 8;
    return score;
}

}  // namespace

bool ContainsNoCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return false;
    return LowerAscii(haystack).find(LowerAscii(needle)) != std::string::npos;
}

int SnipeSnapshot::StatValue(int statId) const {
    if (statId <= 0) return 0;
    for (const auto& s : stats) {
        if (s.id == statId && s.set == 0) return s.value;
    }
    for (const auto& s : stats) {
        if (s.id == statId) return s.value;
    }
    return 0;
}

SnipeSnapshot Read(const PluginSDK::Context* ctx, const Settings& settings) {
    SnipeSnapshot out;
    out.channelPct = settings.channelPct;
    out.minChannelMs = settings.minChannelMs;
    out.windowPct = settings.windowPct;
    out.windowMs = settings.windowMs;
    if (!ctx) return out;

    const PluginSDK::Entity player = ctx->Entities.GetPlayer();
    out.playerValid = player.IsValid;
    if (!player.IsValid || !player.Components.HasActor()) return out;

    const uintptr_t actor = player.Components.Actor;
    const PluginSDK::Actor animation = ctx->Components.ReadActor(actor);
    out.animation = animation.Valid ? animation.AnimationName : std::string();
    out.animationId = animation.Valid ? animation.AnimationId : 0;

    const PluginSDK::ActorAction action = ctx->Components.ReadActorAction(actor);
    out.actionValid = action.Valid;
    out.actionFlags = action.Flags;
    out.usingAbility = action.Valid && action.IsUsingAbility();

    const std::string needle = Trim(settings.chargeAnim);
    out.chargeAnim = ContainsNoCase(out.animation, needle);

    const std::vector<PluginSDK::ActiveSkill> skills = ctx->Components.EnumerateActiveSkills(actor);
    int bestScore = -1000;
    const PluginSDK::ActiveSkill* best = nullptr;
    for (const auto& skill : skills) {
        if (!needle.empty() && !ContainsNoCase(skill.Name, needle)) continue;
        const int score = SkillScore(skill);
        if (score > bestScore) {
            bestScore = score;
            best = &skill;
        }
    }
    if (!best) return out;

    out.found = true;
    out.name = best->Name;
    out.onBar = best->IsOnSkillBar && best->SkillSlotIndex >= 0;
    out.usable = best->CanBeUsed;
    out.slot = best->SkillSlotIndex;
    out.useStage = best->UseStage;
    out.currentSize = best->CurrentSize;
    out.totalUses = best->TotalUses;
    out.cooldownMs = best->TotalCooldownMs;
    out.castType = best->CastType;

    if (best->SkillDetailsAddr) {
        out.stats.reserve(64);
        for (const auto& stat : ctx->Components.EnumerateSkillStats(best->SkillDetailsAddr)) {
            out.stats.push_back({ stat.SetIndex, stat.StatId, stat.Value });
            if (stat.StatId == settings.statIdAps && stat.SetIndex == 0) out.apsX100 = stat.Value;
        }
    }
    if (out.apsX100 <= 0 && settings.statIdAps != kStatBaseCast) {
        for (const auto& s : out.stats) {
            if (s.id == settings.statIdAps && s.value > 0) {
                out.apsX100 = s.value;
                break;
            }
        }
    }

    // The game evaluates the skill's attack time directly; it is the exact
    // "time until a perfect strike" anchor. The aps stat is only a fallback.
    const int liveAttackMs = out.StatValue(settings.statIdAttackMs);
    if (liveAttackMs >= kHoldMinMs && liveAttackMs <= kHoldMaxMs) out.attackMs = liveAttackMs;

    if (out.attackMs <= 0 && out.apsX100 > 0) {
        const double ms = 100000.0 / static_cast<double>(out.apsX100);
        if (ms >= 100.0 && ms <= 5000.0) out.attackMs = static_cast<int>(std::lround(ms));
    }
    if (out.attackMs <= 0) {
        const int baseCast = out.StatValue(kStatBaseCast);
        if (baseCast >= kHoldMinMs && baseCast <= kHoldMaxMs) out.attackMs = baseCast;
    }

    const int liveChannelPct = out.StatValue(settings.statIdChannelPct);
    if (liveChannelPct > 0) out.channelPct = liveChannelPct;
    const int liveMinChannel = out.StatValue(settings.statIdMinChannelMs);
    if (liveMinChannel > 0) out.minChannelMs = liveMinChannel;
    const int liveWindowPct = out.StatValue(settings.statIdWindowPct);
    if (liveWindowPct > 0) out.windowPct = liveWindowPct;
    const int liveWindowMs = out.StatValue(settings.statIdWindowMs);
    if (liveWindowMs > 0) out.windowMs = liveWindowMs;

    // Supports such as Window of Opportunity shorten the perfect window. The
    // game publishes both the base and the value it actually uses, so the
    // window the plugin aims at is scaled by the live ratio. If only the "less"
    // percentage is present, that is used instead.
    const int effectiveWindow = out.StatValue(settings.statIdWindowEffectiveMs);
    out.windowEffectiveMs = effectiveWindow;
    if (effectiveWindow > 0 && liveWindowMs > 0) {
        const long long scale = static_cast<long long>(effectiveWindow) * 1000 / liveWindowMs;
        out.windowScalePermille = static_cast<int>((std::max)(200LL, (std::min)(4000LL, scale)));
    } else {
        const int lessPct = out.StatValue(settings.statIdWindowLessPct);
        if (lessPct != 0) {
            const long long scale = 1000 + static_cast<long long>(lessPct) * 10;
            out.windowScalePermille = static_cast<int>((std::max)(200LL, (std::min)(4000LL, scale)));
        }
    }

    return out;
}

}  // namespace SnipeTiming::Game

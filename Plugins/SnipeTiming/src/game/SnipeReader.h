// SnipeReader.h - one frame's view of the player's Snipe skill and its live
// state. The reader never renders or sends input; it copies the host's game
// state into a self-contained struct so the timer can be tested without a game.
//
// The skill stat list is kept whole (set, stat id, value): the game moves stat
// row numbers between patches, so the ids used for timing live in Settings and
// the probe logs every id/value pair for re-mapping.
#pragma once

#include "../../../../POEFixer/plugin_sdk/PluginSDK.h"
#include "../Settings.h"

#include <string>
#include <vector>

namespace SnipeTiming::Game {

struct SkillStat {
    int set = 0;
    int id = 0;
    int value = 0;
};

struct SnipeSnapshot {
    bool playerValid = false;
    bool found = false;        // an active skill whose name contains the search text
    bool onBar = false;
    bool usable = false;       // ActiveSkill::CanBeUsed
    bool usingAbility = false; // ActorAction flag 0x400
    bool actionValid = false;
    bool chargeAnim = false;   // animation name contains the search text

    std::string name;          // internal skill name
    std::string animation;     // current animation name
    int animationId = 0;
    int actionFlags = 0;
    int slot = -1;             // 0-based skill-bar slot, -1 when not on the bar
    int useStage = 0;
    int currentSize = 0;
    int totalUses = 0;
    int cooldownMs = 0;
    int castType = 0;
    int apsX100 = 0;           // stat statIdAps (default 691), attacks/s * 100

    std::vector<SkillStat> stats;

    // Resolved by Read() from the stat table, falling back to the settings.
    int attackMs = 0;
    int channelPct = 133;
    int minChannelMs = 300;
    int windowPct = 0;
    int windowMs = 300;
    int windowEffectiveMs = 0;    // live window after supports (stat statIdWindowEffectiveMs)
    int windowScalePermille = 1000; // effective / base; 650 = the window is 35% shorter

    // First value for a stat id (set 0 preferred), 0 when absent.
    int StatValue(int statId) const;
};

// Reads the player's Snipe skill. case-insensitively matches the internal skill
// name against settings.chargeAnim; an empty needle matches every skill.
SnipeSnapshot Read(const PluginSDK::Context* ctx, const Settings& settings);

// Case-insensitive ASCII substring test (internal game identifiers are ASCII).
bool ContainsNoCase(const std::string& haystack, const std::string& needle);

}  // namespace SnipeTiming::Game

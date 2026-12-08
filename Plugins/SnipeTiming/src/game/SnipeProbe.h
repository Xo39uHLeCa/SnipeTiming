// SnipeProbe.h - CSV capture of the live Snipe state.
//
// One row per host frame while the bound key is held (plus a short tail after
// the release), so the frame where the game opens the perfect-timing window is
// visible in the data. This is a diagnostic, not an input path: it only writes
// what Game::Read returned and what the timer decided.
#pragma once

#include "SnipeReader.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

namespace SnipeTiming::Game {

class SnipeProbe {
public:
    bool Start(const std::filesystem::path& pluginDir);
    void Stop();
    bool Active() const { return m_out.is_open(); }

    void Row(uint64_t nowMs, uint64_t relMs, const SnipeSnapshot& snapshot,
             int releaseMs, bool keyDown, const char* phase, const char* event,
             int chargeMs, int unitsPermille, int anchorAttack, const char* abort);

    const std::filesystem::path& Path() const { return m_path; }
    uint64_t Rows() const { return m_rows; }
    const std::string& Error() const { return m_error; }

private:
    std::ofstream m_out;
    std::filesystem::path m_path;
    uint64_t m_rows = 0;
    std::string m_error;
};

}  // namespace SnipeTiming::Game

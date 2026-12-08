// Text.h - the plugin's own labels in the program language (Russian or English).
// The host's program language is read once per DrawUI/DrawSettings; game text is
// never compared against these strings.
#pragma once

#include <string>

namespace SnipeTiming::Text {

inline bool& Russian() {
    static bool value = false;
    return value;
}

inline void SetLanguage(const std::string& code) {
    Russian() = code.rfind("ru", 0) == 0;
}

// English first, Russian second. Both are UTF-8 string literals.
inline const char* T(const char* en, const char* ru) {
    return Russian() ? ru : en;
}

}  // namespace SnipeTiming::Text

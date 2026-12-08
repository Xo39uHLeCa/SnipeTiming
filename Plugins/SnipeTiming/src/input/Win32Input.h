// Win32Input.h - key-state polling and the one synthetic event this plugin sends:
// the release of the key or mouse button the Snipe skill is bound to.
#pragma once

#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <Windows.h>

#include <string>

namespace SnipeTiming::Input {

inline bool IsDown(int vk) {
    if (vk <= 0 || vk > 0xFE) return false;
    return (::GetAsyncKeyState(vk) & 0x8000) != 0;
}

inline bool IsMouseVk(int vk) {
    return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON ||
           vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
}

inline bool IsKeyboardVk(int vk) {
    return vk > 0 && vk < 0x100 && !IsMouseVk(vk);
}

inline bool IsExtendedKey(int vk) {
    switch (vk) {
        case VK_RMENU:
        case VK_RCONTROL:
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
        case VK_NUMLOCK:
        case VK_DIVIDE:
        case VK_RWIN:
        case VK_APPS:
            return true;
        default:
            return false;
    }
}

inline std::string FormatWin32Error(DWORD code) {
    if (code == 0) return std::string();
    wchar_t* buffer = nullptr;
    const DWORD n = ::FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                         FORMAT_MESSAGE_IGNORE_INSERTS,
                                     nullptr, code, 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
    if (n == 0 || !buffer) return std::string();
    const int needed = ::WideCharToMultiByte(CP_UTF8, 0, buffer, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
    std::string out(needed > 0 ? static_cast<size_t>(needed) : 0, '\0');
    if (needed > 0)
        ::WideCharToMultiByte(CP_UTF8, 0, buffer, static_cast<int>(n), out.data(), needed, nullptr, nullptr);
    ::LocalFree(buffer);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
    return out;
}

// Sends only the UP event: the player still physically holds the key. The game
// sees a normal release; the plugin ignores further down edges until the
// physical key has been up for a moment.
inline bool Release(int vk, std::string& error) {
    if (vk <= 0 || vk > 0xFE) {
        error = "no key bound";
        return false;
    }
    INPUT input{};
    if (IsMouseVk(vk)) {
        input.type = INPUT_MOUSE;
        switch (vk) {
            case VK_LBUTTON:  input.mi.dwFlags = MOUSEEVENTF_LEFTUP; break;
            case VK_RBUTTON:  input.mi.dwFlags = MOUSEEVENTF_RIGHTUP; break;
            case VK_MBUTTON:  input.mi.dwFlags = MOUSEEVENTF_MIDDLEUP; break;
            case VK_XBUTTON1: input.mi.dwFlags = MOUSEEVENTF_XUP; input.mi.mouseData = XBUTTON1; break;
            case VK_XBUTTON2: input.mi.dwFlags = MOUSEEVENTF_XUP; input.mi.mouseData = XBUTTON2; break;
            default: error = "unsupported mouse button"; return false;
        }
    } else {
        input.type = INPUT_KEYBOARD;
        input.ki.wVk = static_cast<WORD>(vk);
        input.ki.wScan = static_cast<WORD>(::MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
        input.ki.dwFlags = KEYEVENTF_KEYUP;
        if (IsExtendedKey(vk)) input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    }
    ::SetLastError(ERROR_SUCCESS);
    const UINT sent = ::SendInput(1, &input, sizeof(INPUT));
    if (sent != 1) {
        const DWORD code = ::GetLastError();
        error = FormatWin32Error(code);
        if (error.empty()) error = "SendInput refused the event";
        return false;
    }
    error.clear();
    return true;
}

inline bool ForegroundIsGame(HWND game) {
    if (!game) return false;
    const HWND foreground = ::GetForegroundWindow();
    return foreground != nullptr && foreground == game;
}

}  // namespace SnipeTiming::Input

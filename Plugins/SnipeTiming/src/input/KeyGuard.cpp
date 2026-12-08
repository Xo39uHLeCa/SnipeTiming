#include "KeyGuard.h"

namespace SnipeTiming::Input {

namespace {

KeyGuard* g_instance = nullptr;

bool IsKeyboardMessage(WPARAM wparam) {
    return wparam == WM_KEYDOWN || wparam == WM_KEYUP ||
           wparam == WM_SYSKEYDOWN || wparam == WM_SYSKEYUP;
}

bool IsDownMessage(WPARAM wparam) {
    return wparam == WM_KEYDOWN || wparam == WM_SYSKEYDOWN;
}

HMODULE SelfModule() {
    HMODULE module = nullptr;
    ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                             GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         reinterpret_cast<LPCWSTR>(&KeyGuard::Proc), &module);
    return module;
}

}  // namespace

bool KeyGuard::Install() {
    if (m_hook) return true;
    g_instance = this;
    m_thread = ::GetCurrentThreadId();
    m_hook = ::SetWindowsHookExW(WH_KEYBOARD_LL, &KeyGuard::Proc, SelfModule(), 0);
    if (!m_hook) g_instance = nullptr;
    return m_hook != nullptr;
}

void KeyGuard::Uninstall() {
    if (m_hook) {
        ::UnhookWindowsHookEx(m_hook);
        m_hook = nullptr;
    }
    if (g_instance == this) g_instance = nullptr;
    ResetState();
}

void KeyGuard::SetKey(int vk) {
    if (vk == m_vk) return;
    m_vk = vk;
    ResetState();
}

LRESULT CALLBACK KeyGuard::Proc(int code, WPARAM wparam, LPARAM lparam) {
    KeyGuard* self = g_instance;
    if (!self) return ::CallNextHookEx(nullptr, code, wparam, lparam);
    return self->Handle(code, wparam, lparam);
}

LRESULT KeyGuard::Handle(int code, WPARAM wparam, LPARAM lparam) {
    if (code >= 0 && m_hook && m_vk > 0 && IsKeyboardMessage(wparam)) {
        const auto* key = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lparam);
        if (key && key->vkCode == static_cast<DWORD>(m_vk) &&
            (key->flags & LLKHF_INJECTED) == 0) {
            if (IsDownMessage(wparam)) {
                const bool suppress = m_passUntilUp || (m_armed && m_down);
                m_down = true;
                if (suppress) return 1;
            } else {
                m_down = false;
                if (m_passUntilUp) {
                    m_passUntilUp = false;
                    return 1;
                }
            }
        }
    }
    return ::CallNextHookEx(m_hook, code, wparam, lparam);
}

}  // namespace SnipeTiming::Input

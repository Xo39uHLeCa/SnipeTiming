// KeyGuard.h - swallows keyboard auto-repeat for the one bound key.
//
// Windows repeats WM_KEYDOWN while a key is held. The plugin releases the key
// while the player still physically holds it, and those repeats would be read as
// new presses and start the channel again. A low-level keyboard hook drops the
// repeats (and the rest of the same physical hold after an injected release);
// the first press and every fresh press still reach the game.
//
// Mouse buttons never auto-repeat, so the hook is only installed for keyboard
// bindings. Injection from other tools (LLKHF_INJECTED) is never touched.
#pragma once

#include <Windows.h>

namespace SnipeTiming::Input {

class KeyGuard {
public:
    bool Install();
    void Uninstall();
    bool Installed() const { return m_hook != nullptr; }

    void SetKey(int vk);
    void SetArmed(bool armed) { m_armed = armed; }
    void NotifyInjectedRelease() { m_passUntilUp = true; }
    void ResetState() { m_down = false; m_passUntilUp = false; }

    static LRESULT CALLBACK Proc(int code, WPARAM wparam, LPARAM lparam);

private:
    LRESULT Handle(int code, WPARAM wparam, LPARAM lparam);

    HHOOK m_hook = nullptr;
    DWORD m_thread = 0;
    int   m_vk = 0;
    bool  m_armed = false;
    bool  m_down = false;
    bool  m_passUntilUp = false;
};

}  // namespace SnipeTiming::Input

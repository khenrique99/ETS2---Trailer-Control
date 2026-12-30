#include "hotkeys.h"

#include "log.h"
#include "shared/hotkey_combo.h"

#include <windows.h>

#include <chrono>

namespace tc {

namespace {

bool down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

bool gameHasFocus() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

} // namespace

bool HotkeyListener::add(const std::string &action, const std::string &combo) {
    hotkey::Combo parsed;
    if (!hotkey::parse(combo, parsed)) {
        log::warn("Atalho invalido para '%s': %s", action.c_str(), combo.c_str());
        return false;
    }
    Binding b;
    b.action = action;
    b.ctrl = parsed.ctrl;
    b.shift = parsed.shift;
    b.alt = parsed.alt;
    b.vk = parsed.vk;
    bindings_.push_back(b);
    // "-" vale tanto no teclado principal quanto no numerico.
    if (b.vk == VK_OEM_MINUS) {
        b.vk = VK_SUBTRACT;
        bindings_.push_back(b);
    }
    return true;
}

void HotkeyListener::clear() {
    stop();
    bindings_.clear();
}

void HotkeyListener::start(Callback cb) {
    if (running_ || bindings_.empty()) return;
    cb_ = std::move(cb);
    running_ = true;
    thread_ = std::thread(&HotkeyListener::run, this);
}

void HotkeyListener::stop() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
}

void HotkeyListener::run() {
    using namespace std::chrono_literals;
    while (running_) {
        const bool focus = gameHasFocus();
        const bool ctrl = down(VK_CONTROL), shift = down(VK_SHIFT), alt = down(VK_MENU);
        for (auto &b : bindings_) {
            const bool isDown = focus && down(b.vk) && ctrl == b.ctrl && shift == b.shift && alt == b.alt;
            if (isDown && !b.wasDown && cb_) cb_(b.action);
            b.wasDown = isDown;
        }
        std::this_thread::sleep_for(15ms);
    }
}

} // namespace tc

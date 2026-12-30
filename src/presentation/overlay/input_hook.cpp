#include "presentation/overlay/input_hook.h"

#include "log.h"

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>

#include <MinHook.h>
#include <dinput.h>

#include <atomic>
#include <cstring>
#include <mutex>

namespace tc::inputhook {

namespace {

// Posicoes na vtable de IDirectInputDevice8 (IUnknown 0-2, depois GetCapabilities...).
constexpr int kSlotGetDeviceState = 9;
constexpr int kSlotGetDeviceData = 10;

using StateFn = HRESULT(STDMETHODCALLTYPE *)(IDirectInputDevice8W *, DWORD, LPVOID);
using DataFn = HRESULT(STDMETHODCALLTYPE *)(IDirectInputDevice8W *, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD,
                                            DWORD);

// Uma cadeia para as interfaces Unicode [0] e outra para as ANSI [1].
StateFn g_state[2] = {};
DataFn g_data[2] = {};
bool (*g_blocking)() = nullptr;
bool (*g_guarding)() = nullptr;
// Tecla do atalho e teclas presas (thread do jogo filtra; teclado e janela escrevem).
std::mutex g_keyMutex;
input::KeyGuard g_keys;
constexpr DWORD kKeyboardStateSize = 256;
std::atomic<bool> g_logged{false};

// Mouse acumulado para o painel (thread do jogo escreve, thread de render le).
std::mutex g_mouseMutex;
input::MouseMotion g_motion;
bool g_held = false;
IDirectInputDevice8W *g_mouse =
    nullptr;             // um aparelho so: outro leitor do mouse contaria o movimento em dobro
bool g_buffered = false; // ele e lido por eventos (GetDeviceData), nao por estado

std::uint32_t mainButton() {
    return input::kFirstMouseButton + (GetSystemMetrics(SM_SWAPBUTTON) != 0 ? 1u : 0u);
}

bool active(const input::MouseMotion &motion) {
    return motion.dx != 0 || motion.dy != 0 || motion.wheel != 0 || !motion.clicks.empty();
}

void add(const input::MouseMotion &motion) {
    g_motion.dx += motion.dx;
    g_motion.dy += motion.dy;
    g_motion.wheel += motion.wheel;
    g_motion.clicks.insert(g_motion.clicks.end(), motion.clicks.begin(), motion.clicks.end());
}

void readEvents(IDirectInputDevice8W *device, const void *events, DWORD stride, DWORD count) {
    std::lock_guard<std::mutex> lk(g_mouseMutex);
    if (g_buffered && g_mouse != device) return;
    input::MouseMotion motion;
    bool held = g_held;
    input::track(motion, held, events, stride, count, mainButton());
    if (!g_buffered && !active(motion)) return;
    g_mouse = device;
    g_buffered = true;
    g_held = held;
    add(motion);
}

void readState(IDirectInputDevice8W *device, const void *state, DWORD size) {
    if (size != sizeof(DIMOUSESTATE) && size != sizeof(DIMOUSESTATE2))
        return; // formato proprio: nao adivinha
    const auto *mouse = static_cast<const DIMOUSESTATE *>(state);
    std::lock_guard<std::mutex> lk(g_mouseMutex);
    if (g_buffered || (g_mouse && g_mouse != device)) return;
    input::MouseMotion motion;
    bool held = g_held;
    motion.dx = mouse->lX;
    motion.dy = mouse->lY;
    motion.wheel = mouse->lZ;
    input::press(motion, held, (mouse->rgbButtons[mainButton() - input::kFirstMouseButton] & 0x80) != 0);
    if (!g_mouse && !active(motion)) return;
    g_mouse = device;
    g_held = held;
    add(motion);
}

// DI8DEVTYPE_MOUSE ou DI8DEVTYPE_KEYBOARD; 0 = outro aparelho (volante, pedais...), que sempre passa.
BYTE deviceKind(IDirectInputDevice8W *device) {
    DIDEVCAPS caps{};
    caps.dwSize = sizeof(caps);
    if (FAILED(device->GetCapabilities(&caps))) return 0;
    const BYTE type = GET_DIDEVICE_TYPE(caps.dwDevType);
    return type == DI8DEVTYPE_MOUSE || type == DI8DEVTYPE_KEYBOARD ? type : 0;
}

// Tipo do aparelho se a leitura dele deve ser escondida do jogo agora; 0 = passa.
BYTE blockedKind(IDirectInputDevice8W *device) {
    if (!g_blocking()) return 0;
    const BYTE type = deviceKind(device);
    if (type && !g_logged.exchange(true))
        log::info("Painel no jogo: mouse/teclado do jogo bloqueados com o painel aberto.");
    return type;
}

input::Modifiers modifiersNow() {
    constexpr int keys[] = {VK_LCONTROL, VK_RCONTROL, VK_LSHIFT,
                            VK_RSHIFT,   VK_LMENU,    VK_RMENU}; // kModifierKeys
    input::Modifiers now{};
    for (std::size_t i = 0; i < now.size(); ++i)
        now[i] = (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
    return now;
}

template <int I> HRESULT STDMETHODCALLTYPE stateHook(IDirectInputDevice8W *device, DWORD size, LPVOID state) {
    const HRESULT hr = g_state[I](device, size, state);
    if (SUCCEEDED(hr) && state) {
        if (size == kKeyboardStateSize && g_guarding() && deviceKind(device) == DI8DEVTYPE_KEYBOARD) {
            std::lock_guard<std::mutex> lk(g_keyMutex);
            g_keys.filterState(static_cast<unsigned char *>(state));
        }
        if (const BYTE type = blockedKind(device)) {
            if (type == DI8DEVTYPE_MOUSE) readState(device, state, size);
            std::memset(state, 0, size);
        }
    }
    return hr;
}

template <int I>
HRESULT STDMETHODCALLTYPE dataHook(IDirectInputDevice8W *device, DWORD stride, LPDIDEVICEOBJECTDATA events,
                                   LPDWORD count, DWORD flags) {
    const HRESULT hr = g_data[I](device, stride, events, count, flags);
    if (SUCCEEDED(hr) && events && count) {
        if (*count > 0 && g_guarding() && deviceKind(device) == DI8DEVTYPE_KEYBOARD) {
            std::lock_guard<std::mutex> lk(g_keyMutex);
            *count = static_cast<DWORD>(
                g_keys.filterEvents(events, stride, *count, modifiersNow(), (flags & DIGDD_PEEK) == 0));
        }
        if (const BYTE type = blockedKind(device)) {
            if (type == DI8DEVTYPE_MOUSE && (flags & DIGDD_PEEK) == 0)
                readEvents(device, events, stride, *count);
            *count =
                static_cast<DWORD>(input::keepReleases(events, stride, *count, type == DI8DEVTYPE_MOUSE));
        }
    }
    return hr;
}

bool hook(void *target, void *detour, void **original) {
    const MH_STATUS created = MH_CreateHook(target, detour, original);
    if (created == MH_ERROR_ALREADY_CREATED) return true; // Unicode e ANSI com a mesma funcao
    return created == MH_OK && MH_EnableHook(target) == MH_OK;
}

// Cria um mouse descartavel so para ler os enderecos das funcoes no dinput8.dll.
template <int I> bool hookInterface(REFIID iid) {
    void *created = nullptr;
    if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, iid, &created, nullptr)))
        return false;
    // IDirectInput8A e W tem a mesma vtable; CreateDevice serve para os dois.
    auto *directInput = static_cast<IDirectInput8W *>(created);
    IDirectInputDevice8W *device = nullptr;
    bool done = false;
    if (SUCCEEDED(directInput->CreateDevice(GUID_SysMouse, &device, nullptr)) && device) {
        void **vtable = *reinterpret_cast<void ***>(device);
        const bool state = hook(vtable[kSlotGetDeviceState], reinterpret_cast<void *>(&stateHook<I>),
                                reinterpret_cast<void **>(&g_state[I]));
        const bool data = hook(vtable[kSlotGetDeviceData], reinterpret_cast<void *>(&dataHook<I>),
                               reinterpret_cast<void **>(&g_data[I]));
        done = state && data;
        device->Release();
    }
    directInput->Release();
    return done;
}

} // namespace

bool install(bool (*blocking)(), bool (*guarding)()) {
    g_blocking = blocking;
    g_guarding = guarding;
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) return false;
    const bool unicode = hookInterface<0>(IID_IDirectInput8W);
    const bool ansi = hookInterface<1>(IID_IDirectInput8A);
    return unicode && ansi;
}

void setCombo(const input::GuardedCombo &combo) {
    std::lock_guard<std::mutex> lk(g_keyMutex);
    g_keys.setCombo(combo);
}

void hold(std::uint8_t key) {
    std::lock_guard<std::mutex> lk(g_keyMutex);
    g_keys.hold(key);
}

bool takeMouse(input::MouseMotion &out) {
    std::lock_guard<std::mutex> lk(g_mouseMutex);
    if (!g_mouse) return false;
    out = std::move(g_motion);
    g_motion = {};
    return true;
}

void resetMouse() {
    std::lock_guard<std::mutex> lk(g_mouseMutex);
    g_motion = {};
    g_held = false;
    g_mouse = nullptr;
    g_buffered = false;
}

} // namespace tc::inputhook

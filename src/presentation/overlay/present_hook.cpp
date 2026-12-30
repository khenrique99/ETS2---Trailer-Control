#include "presentation/overlay/present_hook.h"

#include "log.h"
#include "presentation/overlay/jump_decode.h"

#include <MinHook.h>
#include <d3d11.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace tc::presenthook {

namespace {

// Posicoes na vtable de IDXGISwapChain / IDXGISwapChain1 (IUnknown 0-2, IDXGIObject 3-6,
// IDXGIDeviceSubObject 7, IDXGISwapChain 8..17, IDXGISwapChain1 18..).
constexpr int kSlotPresent = 8;
constexpr int kSlotPresent1 = 22;

struct Targets {
    void *present = nullptr;
    void *present1 = nullptr;
};

// Cria uma swap chain descartavel (janela escondida) so para ler os enderecos das funcoes no dxgi.dll.
Targets findTargets() {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"TrailerControlDummyDx";
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 16, 16, nullptr, nullptr,
                                wc.hInstance, nullptr);
    Targets targets;
    if (hwnd) {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 1;
        sd.BufferDesc.Width = 16;
        sd.BufferDesc.Height = 16;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        IDXGISwapChain *sc = nullptr;
        ID3D11Device *dev = nullptr;
        ID3D11DeviceContext *ctx = nullptr;
        D3D_FEATURE_LEVEL level{};
        const D3D_DRIVER_TYPE types[] = {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP};
        for (D3D_DRIVER_TYPE t : types) {
            if (SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr, t, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                                        &sd, &sc, &dev, &level, &ctx))) {
                break;
            }
        }
        if (sc) {
            void **vtable = *reinterpret_cast<void ***>(sc);
            targets.present = vtable[kSlotPresent];
            targets.present1 = vtable[kSlotPresent1];
            sc->Release();
        }
        if (ctx) ctx->Release();
        if (dev) dev->Release();
        DestroyWindow(hwnd);
    }
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return targets;
}

bool pinThisModule() {
    HMODULE self = nullptr;
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                              reinterpret_cast<LPCWSTR>(&pinThisModule), &self) != FALSE;
}

bool hook(void *target, void *detour, void **original) {
    return target && MH_CreateHook(target, detour, original) == MH_OK && MH_EnableHook(target) == MH_OK;
}

Targets g_targets; // escrito na instalacao, antes de qualquer gancho valer

constexpr int kCodeBytes = 16;
constexpr int kMaxHops = 6;

bool readMemory(const void *at, void *out, std::size_t size) {
    __try {
        std::memcpy(out, at, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Caminho do modulo que contem o endereco; vazio = memoria solta (o "relay" dos ganchos).
std::string moduleOf(const void *address) {
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCWSTR>(address), &module))
        return {};
    wchar_t wide[MAX_PATH] = {};
    GetModuleFileNameW(module, wide, MAX_PATH);
    char utf8[MAX_PATH * 3] = {};
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
    return utf8;
}

// Segue os saltos ate sair do modulo da propria funcao.
std::string jumpDescription(const unsigned char *function) {
    const std::string home = moduleOf(function);
    const unsigned char *at = function;
    bool jumped = false;
    for (int hop = 0; hop < kMaxHops; ++hop) {
        unsigned char code[kCodeBytes] = {};
        if (!readMemory(at, code, sizeof(code))) break;
        const hookplan::Jump jump =
            hookplan::decodeJump(code, sizeof(code), reinterpret_cast<std::uint64_t>(at));
        if (jump.kind == hookplan::Jump::Kind::None) break;
        std::uint64_t target = jump.address;
        if (jump.kind == hookplan::Jump::Kind::Indirect &&
            !readMemory(reinterpret_cast<const void *>(jump.address), &target, sizeof(target)))
            break;
        at = reinterpret_cast<const unsigned char *>(target);
        jumped = true;
        const std::string module = moduleOf(at);
        if (!module.empty() && module != home) return "salta para " + module;
    }
    return jumped ? "salta para codigo fora de modulo" : "sem desvio";
}

void logTarget(const char *when, const char *name, const void *target) {
    if (!target) return;
    unsigned char code[kCodeBytes] = {};
    char hex[kCodeBytes * 3 + 1] = {};
    if (readMemory(target, code, sizeof(code))) {
        for (int i = 0; i < kCodeBytes; ++i)
            std::snprintf(hex + i * 3, 4, "%02X ", code[i]);
    }
    log::info("Painel no jogo: %s: %s=%p (%s) bytes %s-> %s", when, name, target, moduleOf(target).c_str(),
              hex, jumpDescription(static_cast<const unsigned char *>(target)).c_str());
}

} // namespace

void logState(const char *when) {
    logTarget(when, "Present", g_targets.present);
    logTarget(when, "Present1", g_targets.present1);
}

Installed install(PresentFn detour, PresentFn *original, Present1Fn detour1, Present1Fn *original1) {
    Installed done;
    const Targets targets = findTargets();
    if (!targets.present && !targets.present1) return done;
    g_targets = targets;
    logState("antes do desvio");
    if (!pinThisModule()) return done;
    const MH_STATUS status = MH_Initialize();
    if (status != MH_OK && status != MH_ERROR_ALREADY_INITIALIZED) return done;
    done.present =
        hook(targets.present, reinterpret_cast<void *>(detour), reinterpret_cast<void **>(original));
    done.present1 =
        hook(targets.present1, reinterpret_cast<void *>(detour1), reinterpret_cast<void **>(original1));
    logState("depois do desvio");
    return done;
}

} // namespace tc::presenthook

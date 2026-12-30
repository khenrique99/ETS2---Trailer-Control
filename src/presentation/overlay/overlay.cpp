#include "presentation/overlay/overlay.h"

#include "log.h"
#include "presentation/overlay/draw_watch.h"
#include "presentation/overlay/input_hook.h"
#include "presentation/overlay/install_plan.h"
#include "presentation/overlay/overlay_ui.h"
#include "presentation/overlay/present_hook.h"
#include "shared/hotkey_combo.h"
#include "shared/ipc.h"

#include <windows.h>

#include <d3d11.h>
#include <dxgi1_2.h>

#include <backends/imgui_impl_dx11.h>
#include <backends/imgui_impl_win32.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <mutex>

// Declarada em imgui_impl_win32.cpp dentro de "#if 0".
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam,
                                                             LPARAM lParam);

namespace tc {

namespace {

// O jogo desenha sem parar, ate no menu e na pausa: sem quadro por este tempo, o desvio nao esta valendo.
constexpr unsigned long long kFrameTimeoutMs = 3000;
// Painel aberto e nada desenhado por este tempo (jogo fora do DirectX 11): desiste e usa o app externo.
constexpr unsigned long long kDrawTimeoutMs = 3000;
// ... e tantos quadros seguidos: depois de um engasgo do jogo, um quadro de outra janela nao conta.
constexpr int kUndrawnFrames = 30;

// Tudo que os ganchos (funcoes soltas) precisam ver. Vive o tempo da DLL (fixada na memoria depois do
// desvio).
struct Hooks {
    presenthook::PresentFn origPresent = nullptr;
    presenthook::Present1Fn origPresent1 = nullptr;
    bool installed = false;               // escrito pela thread de instalacao; lido depois do join dela
    std::atomic<bool> requested{false};   // o jogador ja pediu o painel: instalar logo
    std::atomic<bool> pendingOpen{false}; // abrir quando os quadros chegarem
    std::atomic<unsigned long long> installedAtMs{0}; // quando o desvio passou a valer
    std::atomic<int> inflight{0};
    std::atomic<bool> enabled{false}; // [ui] mode = game
    std::atomic<bool> failed{false};
    std::atomic<bool> shuttingDown{false};
    std::atomic<unsigned long long> lastFrameMs{0}; // GetTickCount64 do ultimo Present que passou por nos
    bool refusalLogged = false;                     // thread de render
    std::atomic<unsigned long long> lastDrawMs{0};  // ultimo quadro em que o painel foi desenhado
    unsigned long long swapSeenMs = 0;              // thread de render: ultimo Present da nossa swap chain
    int undrawnFrames = 0;                          // thread de render: aberto e sem desenhar

    // ImGui + janela. Protegidos por mtx (WndProc e render podem rodar em threads diferentes).
    std::recursive_mutex mtx;
    std::atomic<bool> imguiReady{false};
    bool leftDown = false; // thread de render: ultimo estado do botao esquerdo entregue ao ImGui
    bool ownCursor =
        false; // o ponteiro do painel e movido pelo DirectInput (thread de render, como os abaixo)
    ImVec2 cursor{0.0f, 0.0f};
    std::deque<bool> clicks; // mudancas do botao que ainda faltam entregar
    HWND hwnd = nullptr;
    WNDPROC origWndProc = nullptr;
    bool unicodeWindow = true;
    ID3D11Device *device = nullptr;
    ID3D11DeviceContext *context = nullptr;
    IDXGISwapChain *swap = nullptr; // a swap chain da janela do jogo (as outras sao ignoradas)
    ui::Fonts fonts;
    ui::Context uiCtx;
    float fontScale = 0.0f;
    bool wasOpen = false;    // thread de render: o painel estava aberto no quadro anterior
    bool justOpened = false; // falta limpar o que sobrou da ultima vez
    unsigned long long openedAtMs = 0;
};

Hooks g;

thread_local bool tlInPresent = false;

struct InflightGuard {
    InflightGuard() { ++g.inflight; }
    ~InflightGuard() { --g.inflight; }
};

// TruckersMP: nada de gancho de video nem de entrada (risco de banimento). Convoy (SCS) pode.
bool blockedByMultiplayer() {
    return GetModuleHandleW(L"core_ets2mp.dll") != nullptr || GetModuleHandleW(L"core_atsmp.dll") != nullptr;
}

// Aberto e sendo desenhado: so assim o painel toma o mouse e o teclado do jogo.
bool panelInUse() {
    return Overlay::instance().isOpen() && g.imguiReady.load() && !g.failed.load() &&
           !g.shuttingDown.load() && draw::recent(g.lastDrawMs.load(), GetTickCount64());
}

bool framesArriving() {
    const unsigned long long last = g.lastFrameMs.load();
    return last != 0 && GetTickCount64() - last < kFrameTimeoutMs;
}

// ------------------------------------------------------------------ janela do jogo (mouse/teclado)

bool isRawMouseButtonUp(HRAWINPUT h) {
    RAWINPUT ri{};
    UINT size = sizeof(ri);
    if (GetRawInputData(h, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1))
        return true;
    if (ri.header.dwType != RIM_TYPEMOUSE) return true; // teclado/HID: segue para o jogo
    constexpr USHORT kUps = RI_MOUSE_LEFT_BUTTON_UP | RI_MOUSE_RIGHT_BUTTON_UP | RI_MOUSE_MIDDLE_BUTTON_UP |
                            RI_MOUSE_BUTTON_4_UP | RI_MOUSE_BUTTON_5_UP;
    return (ri.data.mouse.usButtonFlags & kUps) != 0;
}

LRESULT callOriginal(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (g.unicodeWindow) return CallWindowProcW(g.origWndProc, h, m, w, l);
    return CallWindowProcA(g.origWndProc, h, m, w, l);
}

LRESULT defProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    return g.unicodeWindow ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
}

LRESULT gameWndProcImpl(HWND h, UINT m, WPARAM w, LPARAM l) {
    Overlay &ov = Overlay::instance();
    if (!panelInUse()) return callOriginal(h, m, w, l);

    {
        std::lock_guard<std::recursive_mutex> lk(g.mtx);
        ImGui_ImplWin32_WndProcHandler(h, m, w, l);
    }

    switch (m) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        // Esc fecha (e so volta ao jogo depois de solto). O resto e do painel.
        if (w == VK_ESCAPE) {
            inputhook::hold(static_cast<std::uint8_t>(MapVirtualKeyW(VK_ESCAPE, MAPVK_VK_TO_VSC)));
            ov.close();
        }
        return 0;
    case WM_CHAR:
    case WM_SYSCHAR:
    case WM_DEADCHAR:
    case WM_UNICHAR: return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONDBLCLK:
    case WM_MOUSEMOVE:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: return 0;
    case WM_INPUT:
        // Movimento/clique do mouse nao chegam ao jogo; soltar de botao e teclado passam, para
        // nao deixar tecla ou botao "preso" no jogo.
        if (!isRawMouseButtonUp(reinterpret_cast<HRAWINPUT>(l))) return defProc(h, m, w, l);
        break;
    case WM_SETCURSOR:
        SetCursor(nullptr); // o ImGui desenha o proprio cursor
        return TRUE;
    default: break;
    }
    return callOriginal(h, m, w, l);
}

// Codigo e endereco da ultima falha do Windows (SEH) pegada nos nossos desvios, para o log.
std::atomic<unsigned long> lastSehCode{0};
std::atomic<const void *> lastSehAddress{nullptr};

int recordSeh(EXCEPTION_POINTERS *info) {
    if (info && info->ExceptionRecord) {
        lastSehCode = info->ExceptionRecord->ExceptionCode;
        lastSehAddress = info->ExceptionRecord->ExceptionAddress;
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

void logFailure(const char *where, bool cppException) {
    if (cppException) {
        log::error("Painel no jogo: excecao C++ em %s.", where);
    } else {
        log::error("Painel no jogo: falha do Windows em %s (codigo 0x%08lX, endereco %p).", where,
                   lastSehCode.load(), lastSehAddress.load());
    }
}

LRESULT guardedWndProc(HWND h, UINT m, WPARAM w, LPARAM l, bool &cppException) {
    try {
        return gameWndProcImpl(h, m, w, l);
    } catch (...) {
        cppException = true;
        return callOriginal(h, m, w, l);
    }
}

// Roda na thread da janela do jogo: qualquer falha nossa desliga o painel e devolve a mensagem ao jogo,
// em vez de derrubar o processo.
LRESULT CALLBACK gameWndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    bool cppException = false;
    __try {
        const LRESULT r = guardedWndProc(h, m, w, l, cppException);
        if (!cppException) return r;
    } __except (recordSeh(GetExceptionInformation())) {
    }
    g.failed = true;
    Overlay::instance().close();
    logFailure("tratamento de teclado/mouse", cppException);
    return callOriginal(h, m, w, l);
}

void subclassWindow(HWND hwnd) {
    if (g.origWndProc) return;
    g.unicodeWindow = IsWindowUnicode(hwnd) != FALSE;
    const LONG_PTR proc = reinterpret_cast<LONG_PTR>(&gameWndProc);
    LONG_PTR prev = g.unicodeWindow ? SetWindowLongPtrW(hwnd, GWLP_WNDPROC, proc)
                                    : SetWindowLongPtrA(hwnd, GWLP_WNDPROC, proc);
    g.origWndProc = reinterpret_cast<WNDPROC>(prev);
}

void unsubclassWindow() {
    if (!g.origWndProc || !g.hwnd) return;
    if (!IsWindow(g.hwnd)) { // a janela do jogo foi recriada: nao ha o que devolver
        g.origWndProc = nullptr;
        return;
    }
    const LONG_PTR now =
        g.unicodeWindow ? GetWindowLongPtrW(g.hwnd, GWLP_WNDPROC) : GetWindowLongPtrA(g.hwnd, GWLP_WNDPROC);
    if (now == reinterpret_cast<LONG_PTR>(&gameWndProc)) {
        const LONG_PTR orig = reinterpret_cast<LONG_PTR>(g.origWndProc);
        if (g.unicodeWindow)
            SetWindowLongPtrW(g.hwnd, GWLP_WNDPROC, orig);
        else
            SetWindowLongPtrA(g.hwnd, GWLP_WNDPROC, orig);
        g.origWndProc = nullptr;
    }
    // Se outro programa se pendurou depois de nos (ex.: o painel do Trailer Sounds), nao da para sair da
    // cadeia: o proc continua existindo e so repassa (shuttingDown).
}

// ------------------------------------------------------------------ ImGui

void releaseImGui() {
    if (!g.imguiReady) return;
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (g.context) g.context->Release();
    if (g.device) g.device->Release();
    g.context = nullptr;
    g.device = nullptr;
    g.swap = nullptr;
    g.imguiReady = false;
    g.fontScale = 0.0f;
}

float scaleFor(HWND hwnd) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const float h = static_cast<float>(rc.bottom - rc.top);
    // Um pouco maior que o app externo: o painel e lido de longe, sentado no banco do caminhao.
    return std::clamp(h / 1080.0f * 1.15f, 0.7f, 3.5f);
}

// Janela principal do jogo: a swap chain que aponta para uma janela visivel deste processo.
bool isGameSwapChain(IDXGISwapChain *swap, HWND &hwnd) {
    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(swap->GetDesc(&desc)) || !desc.OutputWindow) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(desc.OutputWindow, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(desc.OutputWindow)) return false;
    if (desc.BufferDesc.Width < 640 || desc.BufferDesc.Height < 360) return false;
    hwnd = desc.OutputWindow;
    return true;
}

// Painel aberto e nada na tela: o motivo vai para o log, uma vez so.
void logRefusal(IDXGISwapChain *swap, const char *why) {
    if (g.refusalLogged) return;
    g.refusalLogged = true;
    DXGI_SWAP_CHAIN_DESC desc{};
    swap->GetDesc(&desc);
    log::warn("Painel no jogo: nao desenhei (%s; janela %p, %ux%u).", why,
              static_cast<void *>(desc.OutputWindow), desc.BufferDesc.Width, desc.BufferDesc.Height);
}

bool ensureImGui(IDXGISwapChain *swap) {
    ID3D11Device *dev = nullptr;
    if (FAILED(swap->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void **>(&dev))) || !dev) {
        logRefusal(swap, "a swap chain nao e DirectX 11");
        return false;
    }

    HWND hwnd = nullptr;
    draw::Candidate candidate;
    candidate.ready = g.imguiReady;
    candidate.gameWindow = isGameSwapChain(swap, hwnd);
    candidate.sameSwap = swap == g.swap;
    candidate.sameDevice = dev == g.device;
    candidate.sameWindow = hwnd == g.hwnd;
    candidate.currentAlive = draw::recent(g.swapSeenMs, GetTickCount64());
    const draw::Swap choice = draw::choose(candidate);
    if (choice == draw::Swap::Ignore) {
        if (!g.imguiReady) logRefusal(swap, "nao e a janela do jogo");
        dev->Release();
        return false;
    }
    if (choice == draw::Swap::Adopt) {
        g.swap = swap;
        log::info("Painel no jogo: o jogo trocou a swap chain; desenhando na nova.");
    }
    if (choice == draw::Swap::Restart) {
        if (hwnd != g.hwnd) unsubclassWindow();
        releaseImGui();
    }
    if (choice == draw::Swap::Start || choice == draw::Swap::Restart) {
        ID3D11DeviceContext *ctx = nullptr;
        dev->GetImmediateContext(&ctx);
        if (!ctx) {
            dev->Release();
            return false;
        }
        // Cada etapa vai para o log: se o jogo cair aqui, a ultima linha mostra onde.
        DXGI_SWAP_CHAIN_DESC desc{};
        swap->GetDesc(&desc);
        log::info("Painel no jogo: iniciando o ImGui (janela %p, %ux%u, formato %d, buffers %u, efeito %d).",
                  static_cast<void *>(hwnd), desc.BufferDesc.Width, desc.BufferDesc.Height,
                  static_cast<int>(desc.BufferDesc.Format), desc.BufferCount,
                  static_cast<int>(desc.SwapEffect));
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.MouseDrawCursor = true;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange; // o teclado quem trata e o painel
        ui::applyStyle();
        g.hwnd = hwnd;
        const float scale = scaleFor(hwnd);
        g.fonts = ui::loadFonts(scale);
        g.fontScale = scale;
        if (!ImGui_ImplWin32_Init(hwnd) || !ImGui_ImplDX11_Init(dev, ctx)) {
            log::error("Painel no jogo: o ImGui nao iniciou (Win32/DX11).");
            ImGui::DestroyContext();
            ctx->Release();
            dev->Release();
            return false;
        }
        subclassWindow(hwnd);
        g.device = dev; // fica com a referencia do GetDevice
        g.context = ctx;
        g.swap = swap;
        g.swapSeenMs = GetTickCount64();
        g.imguiReady = true;
        log::info("Painel no jogo: pronto (janela %p).", static_cast<void *>(hwnd));
        return true;
    }
    dev->Release();
    return true;
}

// Com o DirectInput o clique nao chega como mensagem na janela do jogo: le o botao direto. So manda quando
// muda, para nao brigar com as mensagens quando elas chegam.
void pollMouseButton() {
    const int left = GetSystemMetrics(SM_SWAPBUTTON) != 0 ? VK_RBUTTON : VK_LBUTTON;
    const bool down = GetForegroundWindow() == g.hwnd && (GetAsyncKeyState(left) & 0x8000) != 0;
    if (down == g.leftDown) return;
    g.leftDown = down;
    ImGui::GetIO().AddMouseButtonEvent(0, down);
}

// Tira da fila so o mouse que veio do Windows; o teclado fica.
void dropWindowsMouseEvents() {
    ImVector<ImGuiInputEvent> &queue = ImGui::GetCurrentContext()->InputEventsQueue;
    for (int i = queue.Size - 1; i >= 0; --i) {
        if (queue[i].Source == ImGuiInputSource_Mouse) queue.erase(queue.Data + i);
    }
}

// O jogo prende o cursor do Windows no centro da tela: quando ele le o mouse pelo DirectInput, o ponteiro do
// painel e nosso. Chamada logo depois do NewFrame do backend, antes do NewFrame do ImGui.
void feedMouse() {
    input::MouseMotion motion;
    if (!inputhook::takeMouse(motion)) {
        pollMouseButton();
        return;
    }
    ImGuiIO &io = ImGui::GetIO();
    if (!g.ownCursor) {
        g.ownCursor = true;
        g.cursor = ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    }
    g.cursor.x = std::clamp(g.cursor.x + static_cast<float>(motion.dx), 0.0f, io.DisplaySize.x - 1.0f);
    g.cursor.y = std::clamp(g.cursor.y + static_cast<float>(motion.dy), 0.0f, io.DisplaySize.y - 1.0f);
    g.clicks.insert(g.clicks.end(), motion.clicks.begin(), motion.clicks.end());

    dropWindowsMouseEvents(); // a posicao e os cliques que vieram do Windows nao valem
    io.AddMousePosEvent(g.cursor.x, g.cursor.y);
    if (motion.wheel != 0) io.AddMouseWheelEvent(0.0f, static_cast<float>(motion.wheel) / WHEEL_DELTA);
    if (!g.clicks.empty()) { // uma mudanca por quadro: apertar e soltar no mesmo quadro nao viraria clique
        g.leftDown = g.clicks.front();
        g.clicks.pop_front();
        io.AddMouseButtonEvent(0, g.leftDown);
    }
}

// Lido pelo desvio do DirectInput, na thread do jogo.
bool guardsHotkey() {
    return g.enabled.load() && !g.failed.load() && !g.shuttingDown.load() && !blockedByMultiplayer();
}

// Fechou por um botao do painel com Enter/Espaco: a tecla so volta ao jogo depois de solta (Espaco e o
// freio de estacionamento).
void holdActivationKeys() {
    for (const int vk : {VK_RETURN, VK_SPACE}) {
        if ((GetAsyncKeyState(vk) & 0x8000) != 0)
            inputhook::hold(
                static_cast<std::uint8_t>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC)));
    }
}

// Desenha o painel por cima do quadro, na thread de render. Sem objetos com destrutor (SEH fora).
void renderFrame(IDXGISwapChain *swap) {
    std::lock_guard<std::recursive_mutex> lk(g.mtx);
    if (!ensureImGui(swap)) return;
    if (swap != g.swap) return;

    const float scale = scaleFor(g.hwnd);
    if (std::fabs(scale - g.fontScale) > 0.04f) {
        ImGui_ImplDX11_InvalidateDeviceObjects();
        g.fonts = ui::loadFonts(scale);
        g.fontScale = scale;
    }

    PanelHost *host = Overlay::instance().host();
    if (!host) return;

    if (g.justOpened) { // o que ficou da ultima vez (tecla "apertada", ajuste nao salvo) nao vale
        g.justOpened = false;
        ImGui::GetIO().ClearEventsQueue();
        ImGui::GetIO().ClearInputKeys();
        ui::onOpen(g.uiCtx);
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    feedMouse();
    ImGui::NewFrame();
    ui::draw(host->snapshot(), *host, g.uiCtx, g.fonts, g.fontScale);
    ImGui::Render();

    ID3D11Texture2D *back = nullptr;
    if (SUCCEEDED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&back))) && back) {
        ID3D11RenderTargetView *rtv = nullptr;
        if (SUCCEEDED(g.device->CreateRenderTargetView(back, nullptr, &rtv)) && rtv) {
            // Devolve os alvos do jogo depois: os outros overlays desenham em seguida na mesma cadeia.
            ID3D11RenderTargetView *previous[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
            ID3D11DepthStencilView *depth = nullptr;
            g.context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, previous, &depth);
            g.context->OMSetRenderTargets(1, &rtv, nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            g.lastDrawMs = GetTickCount64();
            g.undrawnFrames = 0;
            g.context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, previous, depth);
            for (ID3D11RenderTargetView *view : previous) {
                if (view) view->Release();
            }
            if (depth) depth->Release();
            rtv->Release();
        }
        back->Release();
    }

    if (g.uiCtx.closeRequested) {
        g.uiCtx.closeRequested = false;
        holdActivationKeys();
        Overlay::instance().close();
    }
}

// Excecao C++ nao e pega por __except; o try/catch fica separado para o __try nao misturar com destrutores.
bool renderGuarded(IDXGISwapChain *swap, bool &cppException) {
    try {
        renderFrame(swap);
        return true;
    } catch (...) {
        cppException = true;
        return false;
    }
}

bool renderSafe(IDXGISwapChain *swap, bool &cppException) {
    __try {
        return renderGuarded(swap, cppException);
    } __except (recordSeh(GetExceptionInformation())) {
        return false;
    }
}

// Painel acabou de fechar (Esc, atalho, botao): esquece o mouse acumulado.
void forgetMouse() {
    std::lock_guard<std::recursive_mutex> lk(g.mtx);
    inputhook::resetMouse();
    g.ownCursor = false;
    g.clicks.clear();
    if (g.imguiReady && g.leftDown) { // fechou com o botao apertado: nao deixa preso para a proxima vez
        g.leftDown = false;
        ImGui::GetIO().AddMouseButtonEvent(0, false);
    }
}

// Desliga o painel nesta sessao e abre o app externo no lugar.
void giveUp(const char *why) {
    g.failed = true;
    Overlay::instance().close();
    presenthook::logState("desistencia");
    log::error("Painel no jogo: %s; desligado nesta sessao. Usando o app externo.", why);
    if (PanelHost *host = Overlay::instance().host()) host->submit("abrir_tela");
}

void maybeRender(IDXGISwapChain *swap, UINT flags) {
    if (g.shuttingDown.load() || (flags & DXGI_PRESENT_TEST)) return;
    if (g.lastFrameMs.exchange(GetTickCount64()) == 0)
        log::info("Painel no jogo: recebendo os quadros do jogo.");
    if (g.failed.load()) return;
    Overlay::instance().onFrame();
    if (swap == g.swap) g.swapSeenMs = GetTickCount64();
    if (!Overlay::instance().isOpen()) {
        if (g.wasOpen) {
            g.wasOpen = false;
            forgetMouse();
        }
        return;
    }
    if (!g.wasOpen) {
        g.wasOpen = true;
        g.justOpened = true;
        g.openedAtMs = GetTickCount64();
        g.undrawnFrames = 0;
    }
    ++g.undrawnFrames; // zera quando desenha
    bool cppException = false;
    if (!renderSafe(swap, cppException)) {
        logFailure("desenho do painel", cppException);
        giveUp("o desenho falhou");
    } else if (g.undrawnFrames > kUndrawnFrames &&
               GetTickCount64() - std::max(g.openedAtMs, g.lastDrawMs.load()) > kDrawTimeoutMs) {
        giveUp("nao consegui desenhar (o jogo esta em DirectX 11?)");
    }
}

HRESULT STDMETHODCALLTYPE presentHook(IDXGISwapChain *swap, UINT sync, UINT flags) {
    InflightGuard guard;
    const bool outer = !tlInPresent;
    if (outer) {
        tlInPresent = true;
        maybeRender(swap, flags);
    }
    const HRESULT hr = g.origPresent(swap, sync, flags);
    if (outer) tlInPresent = false;
    return hr;
}

HRESULT STDMETHODCALLTYPE present1Hook(IDXGISwapChain1 *swap, UINT sync, UINT flags,
                                       const DXGI_PRESENT_PARAMETERS *params) {
    InflightGuard guard;
    const bool outer = !tlInPresent;
    if (outer) {
        tlInPresent = true;
        maybeRender(swap, flags);
    }
    const HRESULT hr = g.origPresent1(swap, sync, flags, params);
    if (outer) tlInPresent = false;
    return hr;
}

hookplan::Delays hookDelays() {
    hookplan::Delays delays;
    wchar_t text[16] = {};
    if (GetEnvironmentVariableW(ipc::kHookDelayEnv, text, 16) > 0) // teste: tudo curto
        delays.earliestMs = delays.gameplayMs = static_cast<unsigned long long>(_wtoi(text));
    return delays;
}

// Segura a instalacao ate a hora (install_plan.h). false = o plugin esta desligando.
bool waitForInstallTime() {
    const hookplan::Delays delays = hookDelays();
    const unsigned long long started = GetTickCount64();
    unsigned long long gameplayAt = 0;
    while (!g.shuttingDown.load()) {
        const unsigned long long now = GetTickCount64();
        PanelHost *host = Overlay::instance().host();
        if (!gameplayAt && host && !host->snapshot().paused) gameplayAt = now;
        if (hookplan::due(delays, started, gameplayAt, g.requested.load(), now)) return true;
        Sleep(50);
    }
    return false;
}

// O atalho foi apertado e o painel nao vai aparecer: abre o app externo no lugar.
void openExternalIfPending() {
    if (!g.pendingOpen.exchange(false)) return;
    if (PanelHost *host = Overlay::instance().host()) host->submit("abrir_tela");
}

// Teste (fake_game --selftest): o painel abre sozinho assim que o desvio vale.
bool openedByTest() {
    wchar_t testMode[8] = {};
    return GetEnvironmentVariableW(ipc::kOverlayTestEnv, testMode, 8) > 0 && testMode[0] == L'1';
}

// Codigo DIK (posicao fisica) de uma tecla virtual no layout atual; 0 = nenhuma.
std::uint8_t keyCodeOf(int vk) {
    const UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC_EX);
    return input::dikCode(vk, scan);
}

input::GuardedCombo guardedCombo(const std::string &text) {
    input::GuardedCombo guarded;
    hotkey::Combo combo;
    if (!hotkey::parse(text, combo)) return guarded;
    guarded.key = keyCodeOf(combo.vk);
    if (combo.vk == VK_OEM_MINUS) guarded.twin = keyCodeOf(VK_SUBTRACT); // "-" vale tambem no numerico
    guarded.ctrl = combo.ctrl;
    guarded.shift = combo.shift;
    guarded.alt = combo.alt;
    return guarded;
}

} // namespace

// ------------------------------------------------------------------ Overlay

Overlay &Overlay::instance() {
    static Overlay *inst = new Overlay; // de proposito nunca destruido (ver overlay.h)
    return *inst;
}

void Overlay::configure(const PanelOptions &options) {
    g.enabled = options.inGame;
    inputhook::setCombo(guardedCombo(options.hotkey));
    if (!options.inGame) {
        close();
        return;
    }
    if (blockedByMultiplayer()) {
        log::warn("Painel no jogo: desligado no TruckersMP. Usando o app externo.");
        return;
    }
    if (started_.exchange(true)) return;
    g.shuttingDown = false;
    if (g.installed) { // o jogo recarregou o plugin: o desvio continuou no lugar
        if (g.failed.load()) {
            log::warn("Painel no jogo: continua desligado nesta sessao. Usando o app externo.");
            return;
        }
        hooked_ = true;
        log::info("Painel no jogo: desvio ja instalado, reaproveitado.");
        if (openedByTest()) open_ = true;
        return;
    }
    if (openedByTest()) g.pendingOpen = g.requested = true; // como se o atalho tivesse sido apertado
    installThread_ = std::thread([this] { install(); });
}

// Thread propria: espera a hora, desvia e confere se os quadros chegam.
void Overlay::install() {
    if (!waitForInstallTime()) return;
    if (blockedByMultiplayer()) {
        log::warn("Painel no jogo: desligado no TruckersMP. Usando o app externo.");
        openExternalIfPending();
        return;
    }
    const presenthook::Installed done =
        presenthook::install(&presentHook, &g.origPresent, &present1Hook, &g.origPresent1);
    if (!done.present && !done.present1) {
        g.failed = true;
        log::warn("Painel no jogo: nao consegui instalar o desvio do Present (o jogo esta em DirectX 11?). "
                  "Usando o app externo.");
        openExternalIfPending();
        return;
    }
    g.installed = true;
    if (!inputhook::install(&panelInUse, &guardsHotkey)) {
        // O painel nunca abre com o jogo recebendo a entrada. O que chegou a ser desviado so repassa
        // (desfazer o desvio poderia apagar o de outro plugin).
        g.failed = true;
        log::warn("Painel no jogo: nao consegui bloquear o mouse/teclado do jogo (DirectInput); painel "
                  "desligado nesta sessao. Usando o app externo.");
        openExternalIfPending();
        return;
    }
    g.installedAtMs = GetTickCount64();
    hooked_ = true;
    log::info("Painel no jogo: instalado (Present%s%s).", done.present ? "" : " sem Present",
              done.present1 ? " + Present1" : "");
    while (waitingForFrames() && !g.shuttingDown.load())
        Sleep(50);
    if (g.lastFrameMs.load() == 0 && !g.shuttingDown.load()) {
        presenthook::logState("sem quadros");
        log::warn("Painel no jogo: os quadros do jogo nao chegaram. Usando o app externo.");
        openExternalIfPending();
    }
}

// Chamada a cada quadro (thread de render).
void Overlay::onFrame() {
    if (hooked_.load() && g.pendingOpen.load() && g.pendingOpen.exchange(false)) open_ = true;
}

bool Overlay::waitingForFrames() const {
    if (!hooked_.load()) return true;
    return g.lastFrameMs.load() == 0 && GetTickCount64() - g.installedAtMs.load() < hookplan::kFramesWaitMs;
}

void Overlay::shutdown() {
    g.enabled = false;
    open_ = false;
    g.pendingOpen = g.requested = false;
    g.shuttingDown = true;
    if (installThread_.joinable()) installThread_.join();
    // O desvio fica (ver present_hook.h): com shuttingDown os ganchos so repassam o quadro.
    hooked_ = false;
    started_ = false;
    // Espera quem ainda estiver dentro dos nossos ganchos.
    for (int i = 0; i < 200 && g.inflight.load() > 0; ++i)
        Sleep(5);
    // Se um erro de SEH interrompeu o desenho com o mutex preso, nao trava o fechamento do jogo.
    std::unique_lock<std::recursive_mutex> lk(g.mtx, std::try_to_lock);
    if (lk.owns_lock()) {
        unsubclassWindow();
        releaseImGui();
        g.wasOpen = false;
    }
}

bool Overlay::toggle() {
    if (!started_.load() || !g.enabled.load() || g.failed.load() || blockedByMultiplayer()) {
        close();
        return false;
    }
    if (waitingForFrames()) { // ainda instalando: guarda o pedido
        const bool pending = !g.pendingOpen.load();
        g.pendingOpen = pending;
        g.requested = true;
        log::info(pending ? "Painel no jogo: abre assim que o desvio valer."
                          : "Painel no jogo: pedido cancelado pelo atalho.");
        return true;
    }
    if (!framesArriving()) {
        presenthook::logState("desistencia");
        log::warn("Painel no jogo: os quadros do jogo nao chegam (outro programa regravou o Present?). "
                  "Usando o app externo.");
        close();
        return false;
    }
    const bool now = !open_.load();
    open_ = now;
    log::info("Painel no jogo: %s pelo atalho.", now ? "aberto" : "fechado");
    return true;
}

} // namespace tc

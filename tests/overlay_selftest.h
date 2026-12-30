#pragma once
// Parte do "jogo falso" que confere o painel dentro do jogo sem o ETS2: uma swap chain DirectX 11 numa janela
// fora da tela (sem tirar o foco de ninguem) e "outros overlays" com o MinHook deste exe (outra copia, como o
// Trailer Sounds), um instalado antes do plugin e outro depois.
#include <windows.h>

#include <d3d11.h>
#include <dxgi1_2.h>

#include <MinHook.h>

#include <cstdio>
#include <cstring>

namespace overlaytest {

constexpr int kWidth = 1280, kHeight = 720;
constexpr int kSlotPresent = 8, kSlotPresent1 = 22;
constexpr unsigned kGreen = 200; // canal verde do "cenario"; o painel aberto escurece ou cobre

using PresentFn = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, UINT, UINT);
using Present1Fn = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain1 *, UINT, UINT,
                                                const DXGI_PRESENT_PARAMETERS *);

struct Seen {
    PresentFn next = nullptr;
    Present1Fn next1 = nullptr;
    int calls = 0, calls1 = 0;
    unsigned corner = 0; // verde no canto do quadro, visto depois de o plugin desenhar
    ID3D11Device *device = nullptr;
    ID3D11DeviceContext *context = nullptr;
    ID3D11Texture2D *copy = nullptr; // 1x1
};
inline Seen g_seen;

inline void readCorner(IDXGISwapChain *swap) {
    ID3D11Texture2D *back = nullptr;
    if (FAILED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&back)))) return;
    const D3D11_BOX box{4, 4, 0, 5, 5, 1};
    g_seen.context->CopySubresourceRegion(g_seen.copy, 0, 0, 0, 0, back, 0, &box);
    back->Release();
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(g_seen.context->Map(g_seen.copy, 0, D3D11_MAP_READ, 0, &map))) return;
    g_seen.corner = static_cast<const unsigned char *>(map.pData)[1];
    g_seen.context->Unmap(g_seen.copy, 0);
}

// Instalado ANTES do plugin: roda depois dele na cadeia, entao enxerga o que ele desenhou.
inline HRESULT STDMETHODCALLTYPE earlierOverlay(IDXGISwapChain *swap, UINT sync, UINT flags) {
    ++g_seen.calls;
    readCorner(swap);
    return g_seen.next(swap, sync, flags);
}

// Instalado DEPOIS do plugin: roda antes dele e segue para ele.
inline HRESULT STDMETHODCALLTYPE laterOverlay(IDXGISwapChain1 *swap, UINT sync, UINT flags,
                                              const DXGI_PRESENT_PARAMETERS *params) {
    ++g_seen.calls1;
    return g_seen.next1(swap, sync, flags, params);
}

struct Game {
    HWND hwnd = nullptr;
    IDXGISwapChain *swap = nullptr;
    IDXGISwapChain1 *swap1 = nullptr;
    ID3D11RenderTargetView *target = nullptr;

    bool create() {
        hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"jogo falso",
                               WS_POPUP | WS_VISIBLE, -32000, -32000, kWidth, kHeight, nullptr, nullptr,
                               nullptr, nullptr);
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 1;
        sd.BufferDesc.Width = kWidth;
        sd.BufferDesc.Height = kHeight;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        bool created = false;
        for (D3D_DRIVER_TYPE type : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) {
            created = SUCCEEDED(D3D11CreateDeviceAndSwapChain(nullptr, type, nullptr, 0, nullptr, 0,
                                                              D3D11_SDK_VERSION, &sd, &swap, &g_seen.device,
                                                              nullptr, &g_seen.context));
            if (created) break;
        }
        if (!created) return false;
        swap->QueryInterface(__uuidof(IDXGISwapChain1), reinterpret_cast<void **>(&swap1));
        D3D11_TEXTURE2D_DESC td{};
        td.Width = td.Height = td.MipLevels = td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_STAGING;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ID3D11Texture2D *back = nullptr;
        if (!swap1 || FAILED(g_seen.device->CreateTexture2D(&td, nullptr, &g_seen.copy)) ||
            FAILED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&back))))
            return false;
        g_seen.device->CreateRenderTargetView(back, nullptr, &target);
        back->Release();
        return target != nullptr;
    }

    // Outra swap chain no mesmo dispositivo e na mesma janela; a anterior continua viva, mas o "jogo" para de
    // apresentar nela.
    bool newSwapChain() {
        DXGI_SWAP_CHAIN_DESC sd{};
        IDXGIDevice *dxgi = nullptr;
        IDXGIAdapter *adapter = nullptr;
        IDXGIFactory *factory = nullptr;
        IDXGISwapChain *next = nullptr;
        ID3D11Texture2D *back = nullptr;
        swap->GetDesc(&sd);
        const bool made =
            SUCCEEDED(
                g_seen.device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxgi))) &&
            SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
            SUCCEEDED(adapter->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void **>(&factory))) &&
            SUCCEEDED(factory->CreateSwapChain(g_seen.device, &sd, &next)) &&
            SUCCEEDED(next->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void **>(&back)));
        if (made) {
            swap = next;
            target->Release();
            target = nullptr;
            g_seen.device->CreateRenderTargetView(back, nullptr, &target);
            back->Release();
            next->QueryInterface(__uuidof(IDXGISwapChain1), reinterpret_cast<void **>(&swap1));
        }
        if (factory) factory->Release();
        if (adapter) adapter->Release();
        if (dxgi) dxgi->Release();
        return made && target && swap1;
    }

    void *slot(int index) const { return (*reinterpret_cast<void ***>(swap1))[index]; }

    // Um quadro do jogo: mensagens da janela, "cenario" verde e Present.
    void frame(bool usePresent1 = false) const {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&msg);
        const float scenery[4] = {0.0f, kGreen / 255.0f, 0.0f, 1.0f};
        g_seen.context->OMSetRenderTargets(1, &target, nullptr);
        g_seen.context->ClearRenderTargetView(target, scenery);
        if (usePresent1) {
            const DXGI_PRESENT_PARAMETERS params{};
            swap1->Present1(0, 0, &params);
        } else {
            swap->Present(0, 0);
        }
    }
};

} // namespace overlaytest

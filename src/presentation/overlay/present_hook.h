#pragma once
// Desvio do Present / Present1 do DirectX 11 com MinHook.
//
// O desvio vai no CODIGO das funcoes do dxgi.dll; a vtable da swap chain fica como esta. Trocar o ponteiro
// da vtable faz o overlay do Steam desviar a nossa propria funcao e os dois se chamarem sem parar ate
// estourar a pilha. Com o endereco de sempre na vtable, os outros overlays (Steam, Trailer Sounds) se
// encadeiam: quem instala por ultimo e chamado primeiro e segue para o anterior.
//
// Instalado, o desvio nao sai mais: quem desviar depois de nos passa a chamar o nosso codigo, entao a DLL
// e fixada na memoria ate o jogo fechar. Desligado, o gancho so repassa a chamada.

#include <windows.h>

#include <dxgi1_2.h>

namespace tc::presenthook {

using PresentFn = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, UINT, UINT);
using Present1Fn = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain1 *, UINT, UINT,
                                                const DXGI_PRESENT_PARAMETERS *);

struct Installed {
    bool present = false;
    bool present1 = false;
};

// Chamar uma vez por processo. 'original' e 'original1' recebem, antes de o desvio valer, o ponteiro que
// segue a cadeia. Sem DirectX 11 (ou se o MinHook recusar) volta tudo falso.
Installed install(PresentFn detour, PresentFn *original, Present1Fn detour1, Present1Fn *original1);

// Escreve no log os primeiros bytes de Present/Present1 e o modulo para onde o salto vai (evidencia de quem
// desviou quem). install() ja registra antes e depois.
void logState(const char *when);

} // namespace tc::presenthook

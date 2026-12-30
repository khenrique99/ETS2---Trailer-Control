#pragma once
// Painel do Trailer Control desenhado DENTRO do jogo (DirectX 11 + Dear ImGui), no mesmo molde do
// Trailer Sounds.
//
//  - Tarde (com o jogo rodando, ou no primeiro atalho: install_plan.h), uma thread desvia o Present /
//    Present1 do dxgi.dll (present_hook.h). Nenhum codigo do exe do jogo e alterado e nada da memoria do
//    jogo e lido daqui.
//  - Com o painel aberto, cada Present desenha o ImGui por cima do quadro e a janela do jogo e
//    "subclassada" para o mouse/teclado irem so para o painel (input_hook.h cuida do DirectInput).
//  - O estado vem de PanelHost::snapshot() a cada quadro e os comandos vao por PanelHost::submit().
//
// Threads: os ganchos e o ImGui rodam na thread de render; toggle()/close() em qualquer uma (o atalho chega
// pela thread do teclado). Tudo que e compartilhado fica atras de mutex ou atomic.

#include "application/panel_host.h"

#include <atomic>
#include <thread>

namespace tc {

class Overlay final : public Panel {
public:
    // Vive ate o fim do processo (nunca destruido): uma std::thread juntada no descarregamento da DLL pode
    // travar sob o loader lock.
    static Overlay &instance();

    // Antes do primeiro configure().
    void setHost(PanelHost *host) { host_ = host; }
    PanelHost *host() const { return host_.load(); }

    // Thread do jogo. Instala os ganchos na primeira vez que options.inGame for verdadeiro.
    void configure(const PanelOptions &options) override;
    // Thread de render, a cada quadro: abre o que o atalho pediu durante a instalacao.
    void onFrame();
    bool toggle() override;
    bool isOpen() const override { return open_.load(); }
    void close() { open_ = false; }

    // Desliga o painel (os ganchos passam a so repassar) e desfaz a subclasse; antes de o host sair.
    void shutdown();

private:
    Overlay() = default;
    void install();
    // Instalando, ou instalado ha pouco e sem o primeiro quadro.
    bool waitingForFrames() const;

    std::atomic<bool> hooked_{false};
    std::atomic<bool> open_{false};
    std::atomic<bool> started_{false};
    std::atomic<PanelHost *> host_{nullptr};
    std::thread installThread_;
};

} // namespace tc

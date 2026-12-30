#pragma once
// O painel esta mesmo na tela? Em qual swap chain desenhar? Sem Windows: testado em tests.cpp.

namespace tc::draw {

// Sem desenho por este tempo o jogo volta a receber mouse e teclado.
constexpr unsigned long long kFreshMs = 500;

inline bool recent(unsigned long long atMs, unsigned long long nowMs) {
    return atMs != 0 && nowMs - atMs < kFreshMs;
}

struct Candidate {
    bool ready = false;        // o ImGui ja esta preso a uma swap chain
    bool sameSwap = false;     // a que chegou e essa
    bool sameDevice = false;   // mesmo dispositivo DirectX
    bool sameWindow = false;   // mesma janela
    bool gameWindow = false;   // a que chegou e da janela do jogo
    bool currentAlive = false; // a atual foi apresentada ha pouco
};

enum class Swap {
    Keep,   // desenha
    Ignore, // nao e nossa
    Start,  // primeira: inicia o ImGui
    Adopt,  // o jogo trocou a swap chain: passa a desenhar nela
    Restart // trocou o dispositivo ou a janela: recomeca o ImGui
};

inline Swap choose(const Candidate &c) {
    if (!c.ready) return c.gameWindow ? Swap::Start : Swap::Ignore;
    if (c.sameSwap && c.sameDevice) return Swap::Keep;
    // Enquanto a atual vive, outra swap chain e de um overlay ou janela auxiliar.
    if (!c.gameWindow || (!c.sameSwap && c.currentAlive)) return Swap::Ignore;
    return c.sameDevice && c.sameWindow ? Swap::Adopt : Swap::Restart;
}

} // namespace tc::draw

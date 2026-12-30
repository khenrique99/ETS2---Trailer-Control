#pragma once
// Quando desviar o Present. Quem copia a funcao e so depois grava o proprio gancho apaga o de quem entrou no
// meio: o nosso vai o mais tarde possivel, com o jogo ja rodando ou quando o jogador pede o painel.
// Sem Windows: testado em tests.cpp.

namespace tc::hookplan {

struct Delays {
    // Desde o plugin ligar. O Trailer Sounds instala aos 10 s; os dois ao mesmo tempo podem se apagar.
    unsigned long long earliestMs = 14000;
    // Desde o primeiro quadro de jogo (nao pausado): os outros overlays ja se penduraram.
    unsigned long long gameplayMs = 10000;
};

// Espera pelos quadros depois de instalar, antes de desistir e usar o app externo.
constexpr unsigned long long kFramesWaitMs = 5000;

// gameplayAtMs = 0: o jogo ainda nao saiu do menu. requested = o jogador ja apertou o atalho.
inline bool due(const Delays &delays, unsigned long long startedAtMs, unsigned long long gameplayAtMs,
                bool requested, unsigned long long nowMs) {
    if (nowMs - startedAtMs < delays.earliestMs) return false;
    return requested || (gameplayAtMs != 0 && nowMs - gameplayAtMs >= delays.gameplayMs);
}

} // namespace tc::hookplan

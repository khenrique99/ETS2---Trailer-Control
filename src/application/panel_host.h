#pragma once
// O que o painel dentro do jogo e o plugin precisam um do outro, sem um conhecer o outro:
//  - PanelHost: o painel le o estado e manda comandos (implementado pelo Controller; thread-safe);
//  - Panel: o Controller liga, desliga, abre e fecha o painel (implementado pelo Overlay).
#include "trailer_registry.h"

#include <cstddef>
#include <string>

namespace tc {

// Ajustes do trailer_control.ini que o painel mostra e salva.
struct PanelSettings {
    bool requireStopped = true;
    double maxSpeedKmh = 3.0;
    double maxAttachDistanceM = 1.5;
};

inline bool operator==(const PanelSettings &a, const PanelSettings &b) {
    return a.requireStopped == b.requireStopped && a.maxSpeedKmh == b.maxSpeedKmh &&
           a.maxAttachDistanceM == b.maxAttachDistanceM;
}
inline bool operator!=(const PanelSettings &a, const PanelSettings &b) {
    return !(a == b);
}

// Copia por valor do que o painel mostra (ele desenha em outra thread).
struct PanelSnapshot {
    CombinationSnapshot combination;
    int selectedJoint = 0;
    std::string lastMessage;
    bool lastOk = true;
    bool paused = true;
    double speedKmh = 0.0;
    bool inputReady = false;  // controle nativo (articulacao do cavalo)
    bool inputActive = false; // o jogador associou o controle
    bool memoryReady = false; // articulacoes internas
    std::string memoryStatus;
    std::size_t queuedCommands = 0;
    std::string hotkey; // atalho no formato do .ini
    PanelSettings settings;
    bool settingsLoaded = false; // "settings" veio do .ini do jogador (senao sao os padroes)
};

class PanelHost {
public:
    virtual ~PanelHost() = default;
    virtual PanelSnapshot snapshot() const = 0;
    // Mesmas acoes do command.txt ("desengatar 1", "selecionar 0", "diagnostico"...); roda no proximo frame.
    virtual void submit(const std::string &action) = 0;
    // Grava no trailer_control.ini (na thread do jogo) e aplica.
    virtual void saveSettings(const PanelSettings &settings) = 0;
};

struct PanelOptions {
    bool inGame = true; // [ui] mode = game
    std::string hotkey; // [atalhos] abrir_tela
};

class Panel {
public:
    virtual ~Panel() = default;
    virtual void configure(const PanelOptions &options) = 0;
    // Abre ou fecha o painel. false = indisponivel (quem chamou abre o app externo). Qualquer thread.
    virtual bool toggle() = 0;
    virtual bool isOpen() const = 0;
};

} // namespace tc

#pragma once
// Regras do painel que nao dependem de desenho: o que cada articulacao oferece, o modo do .ini e o
// rascunho dos ajustes. Sem Windows: testado em tests.cpp.
#include "application/panel_host.h"

#include <string>
#include <vector>

namespace tc {

constexpr double kMaxSpeedLimitKmh = 30.0;
constexpr double kMaxAttachLimitM = 10.0;

// [ui] mode: so "external" desliga o painel dentro do jogo; qualquer outra coisa vale "game".
bool isInGameMode(const std::string &mode);

struct JointRow {
    Joint joint;
    bool selected = false;
    bool available = false; // ha quem atenda (controle nativo no cavalo, memoria nas internas)
    std::string action;     // "desengatar 1" ou "engatar 1"
};

// Uma linha por articulacao. Sem reboque, uma linha que oferece engatar no cavalo.
std::vector<JointRow> jointRows(const PanelSnapshot &state);

// Limita os ajustes a faixas validas.
PanelSettings clampSettings(PanelSettings settings);

// Faixas dos controles na tela (o .ini aceita mais).
constexpr double kSpeedSliderMaxKmh = 10.0;
constexpr double kAttachSliderMaxM = 5.0;

// Linhas da aba Ajustes.
enum class SettingRow { RequireStopped, MaxSpeed, AttachDistance };
constexpr int kSettingRows = 3;

// Setas: 'steps' para a direita (+) ou esquerda (-). Caixa liga/desliga; velocidade de 0,5; distancia de 0,1.
PanelSettings adjustSetting(PanelSettings settings, SettingRow row, int steps);

// Valor de um controle deslizante na posicao 'fraction' (0 a 1), ja no passo dele.
double sliderValue(SettingRow row, double fraction);

// Linha escolhida pelo teclado, sem sair da lista.
int stepSelection(int current, int step, int count);

// Numero como vai no .ini, sempre com ponto ("3", "1.5").
std::string formatSetting(double value);

// O que os controles de ajuste mostram: o que o plugin aplica, ou a edicao ainda nao confirmada.
class SettingsDraft {
public:
    // Chamar a cada quadro antes de desenhar os controles.
    void sync(const PanelSettings &applied, unsigned long long nowMs);
    void edit(const PanelSettings &changed);
    // Devolve o que gravar; continua mostrando ate o plugin aplicar (ou desistir).
    PanelSettings save(unsigned long long nowMs);
    void discard() { dirty_ = waiting_ = false; }

    const PanelSettings &value() const { return value_; }
    bool dirty() const { return dirty_; }

private:
    static constexpr unsigned long long kConfirmMs = 3000;

    PanelSettings value_;
    bool dirty_ = false;   // editado e nao salvo
    bool waiting_ = false; // salvo, esperando o plugin recarregar o .ini
    unsigned long long savedAtMs_ = 0;
};

// Salvar so com os valores do jogador na tela: nunca gravar os padroes por cima do .ini.
bool canSaveSettings(const PanelSnapshot &state, const SettingsDraft &draft);

} // namespace tc

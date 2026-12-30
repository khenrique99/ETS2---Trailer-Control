#pragma once
// O ETS2 le o mouse e o teclado pelo DirectInput, que nao passa pelas mensagens da janela: o desvio e em
// GetDeviceState / GetDeviceData do dinput8.dll (MinHook). Com o painel aberto o jogo nao recebe os dois;
// aberto ou fechado, a tecla do atalho com o modificador tambem nao. Volante, pedais e controles passam.

#include "presentation/overlay/input_filter.h"

namespace tc::inputhook {

// Chamar uma vez, depois de presenthook::install (que inicia o MinHook e fixa a DLL na memoria).
// blocking = o painel esta aberto; guarding = o painel esta valendo (esconder o atalho). Os dois sao
// consultados a cada leitura do jogo.
bool install(bool (*blocking)(), bool (*guarding)());

// Tecla do atalho (codigo DIK) e tecla a esconder ate ser solta. Qualquer thread.
void setCombo(const input::GuardedCombo &combo);
void hold(std::uint8_t key);

// Movimento e cliques lidos do DirectInput desde a ultima chamada. false = o jogo ainda nao leu o mouse por
// ele com o painel aberto (ai vale o cursor do Windows).
bool takeMouse(input::MouseMotion &out);
// Ao fechar o painel: esquece o que ficou acumulado.
void resetMouse();

} // namespace tc::inputhook

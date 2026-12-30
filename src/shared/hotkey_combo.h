#pragma once
// Atalho no formato do .ini ("CTRL+A"). Usado pela thread do teclado, pelo painel dentro do jogo
// (para esconder a tecla do jogo) e pelo app. Testado em tests.cpp.
#include <string>

namespace tc::hotkey {

// Atalho padrao para abrir a tela.
constexpr const char *kDefaultCombo = "CTRL+A";

struct Combo {
    bool ctrl = false, shift = false, alt = false;
    int vk = 0; // codigo de tecla virtual do Windows; 0 = invalido
};

// "CTRL+SHIFT+F9" -> Combo. false (e 'out' intacto) se nao houver uma tecla reconhecida.
bool parse(const std::string &text, Combo &out);

} // namespace tc::hotkey

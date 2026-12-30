#pragma once
// Desenho do painel (Dear ImGui), com a mesma cara do painel do Trailer Sounds. So aparencia e comandos; nada
// de DirectX ou janela aqui.
#include "application/panel_model.h"

#include <imgui.h>

namespace tc::ui {

struct Fonts {
    ImFont *regular = nullptr; // 13.5 px
    ImFont *bold = nullptr;
    ImFont *title = nullptr; // 18 px negrito
    ImFont *mid = nullptr;   // 22 px negrito (valores dos indicadores)
    ImFont *tiny = nullptr;  // 12 px
    bool unicode = false;    // Segoe UI carregada (reticencias); senao so ASCII/Latin-1
};

enum class Tab { Couplings, Settings };

// Estado do painel entre quadros.
struct Context {
    SettingsDraft draft;
    bool closeRequested = false;
    Tab tab = Tab::Couplings;
    int settingRow = 0;            // linha escolhida (teclado) na aba Ajustes
    int dragging = -1;             // controle sendo arrastado (-1 = nenhum)
    bool selectionVisible = false; // so destaca (e aciona) a linha escolhida depois de usar o teclado
    bool scrollToSelected = false;
};

// Cores base do ImGui; uma vez, logo depois de criar o contexto.
void applyStyle();
// Cria as fontes (Segoe UI do Windows, se existir) no atlas do ImGui. scale = fator de tela.
Fonts loadFonts(float scale);
// O painel acabou de abrir.
void onOpen(Context &ctx);
// Desenha o painel. scale = pixels por "unidade de layout" (1.0 em 1080p).
void draw(const PanelSnapshot &state, PanelHost &host, Context &ctx, const Fonts &fonts, float scale);

} // namespace tc::ui

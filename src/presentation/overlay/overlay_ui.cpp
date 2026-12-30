#include "presentation/overlay/overlay_ui.h"

#include "hotkey_text.h"

#include <windows.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace tc::ui {

namespace {

// Paleta do painel do Trailer Sounds, para os dois terem a mesma cara.
constexpr ImU32 rgb(int r, int g, int b, int a = 255) {
    return IM_COL32(r, g, b, a);
}
constexpr ImU32 kBg = rgb(243, 244, 246);
constexpr ImU32 kHeader = rgb(24, 31, 42);
constexpr ImU32 kWhite = rgb(255, 255, 255);
constexpr ImU32 kBorder = rgb(222, 226, 231);
constexpr ImU32 kText = rgb(31, 35, 40);
constexpr ImU32 kMuted = rgb(101, 109, 118);
constexpr ImU32 kAccent = rgb(37, 99, 235);
constexpr ImU32 kAccentHover = rgb(29, 78, 216);
constexpr ImU32 kGreen = rgb(26, 127, 55);
constexpr ImU32 kGreenSoft = rgb(220, 245, 228);
constexpr ImU32 kRed = rgb(207, 34, 46);
constexpr ImU32 kRedDark = rgb(170, 25, 35);
constexpr ImU32 kRedSoft = rgb(255, 230, 232);
constexpr ImU32 kAmber = rgb(154, 103, 0);
constexpr ImU32 kAmberSoft = rgb(255, 244, 214);
constexpr ImU32 kGray = rgb(140, 149, 159);
constexpr ImU32 kGraySoft = rgb(234, 238, 242);
constexpr ImU32 kSelected = rgb(232, 240, 254);

constexpr float kWidth = 900.0f; // unidades de layout (1080p)
constexpr float kHeight = 700.0f;
constexpr float kMargin = 24.0f; // ate as bordas da tela

enum HitId {
    kHitSave = 1,
    kHitDefaults,
    kHitClose,
    kHitDiagnose,
    kHitTab = 100,     // + Tab
    kHitJoint = 200,   // + articulacao
    kHitAction = 300,  // + articulacao
    kHitSetting = 400, // + linha
    kHitSlider = 500,  // + linha
};

struct Painter {
    ImDrawList *dl;
    const Fonts &f;
    float s; // escala
    float S(float v) const { return v * s; }
};

struct Rect {
    float x, y, w, h;
    ImVec2 min() const { return {x, y}; }
    ImVec2 max() const { return {x + w, y + h}; }
};

enum class Align { Left, Center, Right };

float textW(ImFont *font, const std::string &t) {
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, t.c_str()).x;
}

// Corta no limite da caixa com reticencias.
std::string fitText(const Painter &p, ImFont *font, const std::string &t, float maxW) {
    if (textW(font, t) <= maxW) return t;
    const char *ellipsis = p.f.unicode ? "\xE2\x80\xA6" : "...";
    std::string out = t;
    while (!out.empty()) {
        do { // volta ate o inicio de um caractere UTF-8
            out.pop_back();
        } while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80);
        if (textW(font, out + ellipsis) <= maxW) return out + ellipsis;
    }
    return {};
}

void fillRound(const Painter &p, const Rect &r, float radius, ImU32 c, ImDrawFlags flags = 0) {
    p.dl->AddRectFilled(r.min(), r.max(), c, radius, flags);
}

void strokeRound(const Painter &p, const Rect &r, float radius, ImU32 c) {
    p.dl->AddRect(r.min(), r.max(), c, radius, 0, 1.0f);
}

void card(const Painter &p, const Rect &r) {
    fillRound(p, r, p.S(10), kWhite);
    strokeRound(p, r, p.S(10), kBorder);
}

// Uma linha, centrada na altura da caixa.
void text(const Painter &p, ImFont *font, const std::string &t, const Rect &r, ImU32 col,
          Align a = Align::Left) {
    const std::string s = fitText(p, font, t, r.w);
    if (s.empty()) return;
    const ImVec2 sz = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, s.c_str());
    float x = r.x;
    if (a == Align::Center) x = r.x + (r.w - sz.x) * 0.5f;
    if (a == Align::Right) x = r.x + r.w - sz.x;
    const float y = r.y + (r.h - sz.y) * 0.5f;
    p.dl->AddText(font, font->FontSize, ImVec2(std::floor(x), std::floor(y)), col, s.c_str());
}

// Varias linhas, cortadas na caixa.
void paragraph(const Painter &p, ImFont *font, const std::string &t, const Rect &r, ImU32 col) {
    const ImVec4 clip(r.x, r.y, r.x + r.w, r.y + r.h);
    p.dl->AddText(font, font->FontSize, ImVec2(std::floor(r.x), std::floor(r.y)), col, t.c_str(), nullptr,
                  r.w, &clip);
}

// Area clicavel invisivel; hover/apertado pelo ImGui.
struct HitState {
    bool clicked = false, hovered = false, held = false;
};

HitState hit(int id, const Rect &r, bool enabled = true, bool allowOverlap = false) {
    HitState h;
    if (!enabled) return h;
    ImGui::PushID(id);
    ImGui::SetCursorScreenPos(r.min());
    if (allowOverlap) ImGui::SetNextItemAllowOverlap();
    h.clicked = ImGui::InvisibleButton("##hit", ImVec2(r.w, r.h));
    h.hovered = ImGui::IsItemHovered();
    h.held = ImGui::IsItemActive();
    ImGui::PopID();
    return h;
}

enum class BtnStyle { Primary, Danger, Secondary };

bool button(const Painter &p, int id, const Rect &r, const std::string &label, bool enabled, BtnStyle style) {
    const HitState h = hit(id, r, enabled);
    ImU32 fill = kWhite, fg = kText, border = kBorder;
    if (!enabled) {
        fill = kGraySoft;
        fg = kGray;
        border = kGraySoft;
    } else if (style == BtnStyle::Primary) {
        fill = h.hovered ? kAccentHover : kAccent;
        fg = kWhite;
    } else if (style == BtnStyle::Danger) {
        fill = h.hovered ? kRedDark : kRed;
        fg = kWhite;
    } else if (h.hovered) {
        fill = kGraySoft;
    }
    Rect rr = r;
    if (h.held && h.hovered) rr.y += p.S(1);
    fillRound(p, rr, p.S(6), fill);
    if (style == BtnStyle::Secondary || !enabled) strokeRound(p, rr, p.S(6), border);
    text(p, p.f.bold, label, rr, fg, Align::Center);
    return h.clicked;
}

// Selo com bolinha, encostado a direita de 'right'.
void chip(const Painter &p, float right, float y, const std::string &label, ImU32 fg, ImU32 bg,
          float minWidth) {
    const float h = p.S(28);
    const float w = std::max(minWidth, textW(p.f.bold, label) + p.S(36));
    const Rect r{right - w, y, w, h};
    fillRound(p, r, h * 0.5f, bg);
    const float d = p.S(8);
    p.dl->AddCircleFilled(ImVec2(r.x + p.S(10) + d * 0.5f, r.y + h * 0.5f), d * 0.5f, fg, 16);
    text(p, p.f.bold, label, Rect{r.x + p.S(22), r.y, r.w - p.S(26), r.h}, fg);
}

// Aba em "pilula"; devolve a largura usada.
float tabPill(const Painter &p, int id, const Rect &r, const std::string &label, bool active, bool *clicked) {
    const float w = textW(p.f.bold, label) + p.S(28);
    const Rect rr{r.x, r.y, w, r.h};
    const HitState h = hit(id, rr);
    if (active)
        fillRound(p, rr, rr.h * 0.5f, kSelected);
    else if (h.hovered)
        fillRound(p, rr, rr.h * 0.5f, kBg);
    text(p, p.f.bold, label, rr, active ? kAccent : kMuted, Align::Center);
    *clicked = h.clicked;
    return w;
}

// ------------------------------------------------------------------ textos

std::string narrow(const std::wstring &w) {
    if (w.empty()) return {};
    const int n =
        WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

const char *jointLabel(JointKind kind) {
    switch (kind) {
    case JointKind::TruckFifthWheel: return "Quinta roda do cavalo";
    case JointKind::DollyDrawbar: return "Lança do dolly";
    case JointKind::DollyFifthWheel: return "Quinta roda do dolly";
    case JointKind::TrailerFifthWheel: return "Quinta roda bitrem/rodotrem";
    case JointKind::TrailerHitch: return "Engate de lança";
    }
    return "?";
}

const char *unitLabel(UnitKind kind) {
    switch (kind) {
    case UnitKind::Truck: return "Cavalo";
    case UnitKind::Trailer: return "Carreta";
    case UnitKind::Dolly: return "Dolly";
    }
    return "?";
}

std::string unitText(const PanelSnapshot &state, int index) {
    const auto &units = state.combination.units;
    if (index < 0 || index >= static_cast<int>(units.size())) return {};
    const Unit &unit = units[static_cast<std::size_t>(index)];
    return std::string(unitLabel(unit.kind)) + " " + unit.displayName();
}

// ------------------------------------------------------------------ teclado

bool pressed(ImGuiKey key) {
    return ImGui::IsKeyPressed(key, true);
}

bool activatePressed() {
    return ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
           ImGui::IsKeyPressed(ImGuiKey_Space, false);
}

int axisPressed(ImGuiKey negative, ImGuiKey positive) {
    return (pressed(positive) ? 1 : 0) - (pressed(negative) ? 1 : 0);
}

void save(PanelHost &host, const PanelSnapshot &state, Context &ctx) {
    if (canSaveSettings(state, ctx.draft)) host.saveSettings(ctx.draft.save(GetTickCount64()));
}

void edit(Context &ctx, const PanelSettings &changed) {
    if (changed != ctx.draft.value()) ctx.draft.edit(clampSettings(changed));
}

void couplingKeys(PanelHost &host, const PanelSnapshot &state, Context &ctx) {
    const std::vector<JointRow> rows = jointRows(state);
    const int count = static_cast<int>(rows.size());
    const int selected = stepSelection(state.selectedJoint, 0, count);
    if (const int step = axisPressed(ImGuiKey_UpArrow, ImGuiKey_DownArrow)) {
        ctx.scrollToSelected = true;
        // Primeira seta so mostra onde esta a selecao.
        const int next = ctx.selectionVisible ? stepSelection(selected, step, count) : selected;
        ctx.selectionVisible = true;
        if (next != selected) host.submit("selecionar " + std::to_string(next));
    }
    // So aciona o que esta destacado: Espaco por habito (freio de mao) nao solta reboque.
    if (activatePressed()) {
        const JointRow &row = rows[static_cast<std::size_t>(selected)];
        if (!ctx.selectionVisible)
            ctx.selectionVisible = true;
        else if (row.available && !state.paused)
            host.submit(row.action);
    }
}

void settingKeys(const PanelSnapshot &state, Context &ctx) {
    if (!state.settingsLoaded) return;
    if (const int step = axisPressed(ImGuiKey_UpArrow, ImGuiKey_DownArrow)) {
        if (ctx.selectionVisible) ctx.settingRow = stepSelection(ctx.settingRow, step, kSettingRows);
        ctx.selectionVisible = true;
    }
    const auto row = static_cast<SettingRow>(ctx.settingRow);
    if (const int step = axisPressed(ImGuiKey_LeftArrow, ImGuiKey_RightArrow)) {
        ctx.selectionVisible = true;
        edit(ctx, adjustSetting(ctx.draft.value(), row, step));
    }
    if (activatePressed() && ctx.selectionVisible && row == SettingRow::RequireStopped)
        edit(ctx, adjustSetting(ctx.draft.value(), row, ctx.draft.value().requireStopped ? -1 : 1));
}

// Setas escolhem e ajustam, Enter/Espaco acionam, Tab troca a aba, Ctrl+S salva.
void handleKeys(PanelHost &host, const PanelSnapshot &state, Context &ctx) {
    if (ImGui::IsKeyPressed(ImGuiKey_Tab, false)) {
        ctx.tab = ctx.tab == Tab::Couplings ? Tab::Settings : Tab::Couplings;
        ctx.dragging = -1;
    }
    if (ctx.tab == Tab::Couplings)
        couplingKeys(host, state, ctx);
    else
        settingKeys(state, ctx);
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S)) save(host, state, ctx);
}

// ------------------------------------------------------------------ secoes

void paintHeader(const Painter &p, const Rect &win, const PanelSnapshot &state) {
    fillRound(p, Rect{win.x, win.y, win.w, p.S(56)}, p.S(10), kHeader, ImDrawFlags_RoundCornersTop);
    text(p, p.f.title, "Trailer Control", Rect{win.x + p.S(20), win.y, p.S(170), p.S(56)}, kWhite);
    text(p, p.f.tiny, "Voltar ao jogo:  Esc  ou  " + narrow(app::prettyCombo(state.hotkey)),
         Rect{win.x + p.S(196), win.y, win.w - p.S(480), p.S(56)}, kGray);
    chip(p, win.x + win.w - p.S(20), win.y + p.S(14),
         state.paused ? "Jogo pausado ou no menu" : "Jogo conectado", state.paused ? kAmber : kGreen,
         state.paused ? kAmberSoft : kGreenSoft, p.S(196));
}

void paintMetric(const Painter &p, const Rect &r, const std::string &label, const std::string &value,
                 ImU32 color) {
    fillRound(p, r, p.S(8), kBg);
    text(p, p.f.tiny, label, Rect{r.x + p.S(14), r.y + p.S(8), r.w - p.S(28), p.S(18)}, kMuted);
    const Rect box{r.x + p.S(14), r.y + p.S(30), r.w - p.S(28), p.S(34)};
    if (textW(p.f.mid, value) <= box.w)
        text(p, p.f.mid, value, box, color);
    else // nome comprido da composicao: menor, em ate duas linhas
        paragraph(p, p.f.bold, value, Rect{box.x, box.y, box.w, p.S(38)}, color);
}

void paintMetrics(const Painter &p, const Rect &r, const PanelSnapshot &state) {
    card(p, r);
    const float gap = p.S(12);
    const Rect inner{r.x + p.S(12), r.y + p.S(12), r.w - p.S(24), r.h - p.S(24)};
    const float unit = (inner.w - gap * 3) / 4.6f; // a composicao tem o nome mais comprido
    float x = inner.x;
    auto next = [&](float weight) {
        const Rect tile{x, inner.y, unit * weight, inner.h};
        x += tile.w + gap;
        return tile;
    };

    const std::string &name = state.combination.combinationName;
    paintMetric(p, next(1.6f), "Composição", name.empty() ? "Sem reboque" : name,
                name.empty() ? kMuted : kText);
    const int joints = static_cast<int>(state.combination.joints.size());
    paintMetric(p, next(1.0f), "Articulação selecionada",
                joints == 0 ? "nenhuma"
                            : "nº " + std::to_string(stepSelection(state.selectedJoint, 0, joints)),
                joints == 0 ? kMuted : kText);
    char speed[32];
    std::snprintf(speed, sizeof(speed), "%.0f km/h", state.speedKmh);
    const bool tooFast = state.settings.requireStopped && state.speedKmh > state.settings.maxSpeedKmh;
    paintMetric(p, next(0.8f), "Velocidade", speed, tooFast ? kAmber : kText);
    paintMetric(p, next(1.2f), "Desengate interno", state.memoryReady ? "ativo" : "indisponível",
                state.memoryReady ? kGreen : kAmber);
}

// Uma linha por articulacao: quem esta ligado a quem, o estado e o botao.
void paintJointRow(const Painter &p, PanelHost &host, const Context &ctx, const Rect &r,
                   const PanelSnapshot &state, const JointRow &row, bool hasTrailer) {
    const int index = row.joint.index;
    const HitState line = hit(kHitJoint + index, r, hasTrailer, true);
    const bool selected = ctx.selectionVisible && row.selected;
    if (selected || (!hasTrailer && ctx.selectionVisible))
        fillRound(p, r, p.S(8), kSelected);
    else if (line.hovered)
        fillRound(p, r, p.S(8), kBg);
    if (line.clicked) host.submit("selecionar " + std::to_string(index));

    const ImVec2 badge(r.x + p.S(24), r.y + r.h * 0.5f);
    p.dl->AddCircleFilled(badge, p.S(13), row.selected && hasTrailer ? kAccent : kGraySoft, 24);
    text(p, p.f.bold, std::to_string(index), Rect{badge.x - p.S(13), badge.y - p.S(13), p.S(26), p.S(26)},
         row.selected && hasTrailer ? kWhite : kMuted, Align::Center);

    const float buttonW = p.S(130), stateW = p.S(104);
    const float buttonX = r.x + r.w - buttonW - p.S(10);
    const float textX = r.x + p.S(50);
    const float textWidth = buttonX - stateW - p.S(24) - textX;
    const std::string title = hasTrailer ? jointLabel(row.joint.kind) : "Nenhum reboque no cavalo";
    const std::string detail = hasTrailer ? unitText(state, row.joint.front) +
                                                (p.f.unicode ? "  \xE2\x86\x92  " : "  >  ") +
                                                unitText(state, row.joint.rear)
                                          : "Encoste a quinta roda no reboque e engate.";
    text(p, p.f.bold, title, Rect{textX, r.y + p.S(5), textWidth, p.S(20)}, kText);
    text(p, p.f.tiny, detail, Rect{textX, r.y + p.S(25), textWidth, p.S(18)}, kMuted);

    if (hasTrailer) {
        const bool coupled = row.joint.coupled;
        chip(p, buttonX - p.S(14), r.y + (r.h - p.S(28)) * 0.5f, coupled ? "engatada" : "solta",
             coupled ? kGreen : kRed, coupled ? kGreenSoft : kRedSoft, stateW);
    }
    const Rect action{buttonX, r.y + (r.h - p.S(32)) * 0.5f, buttonW, p.S(32)};
    // Sem o controle associado o plugin nao engata o cavalo: no lugar do botao, a tecla do proprio jogo.
    if (index == 0 && !row.available) {
        text(p, p.f.tiny, "pela tecla do jogo", action, kMuted, Align::Center);
    } else if (button(p, kHitAction + index, action, row.joint.coupled ? "Desengatar" : "Engatar",
                      row.available && !state.paused,
                      row.joint.coupled ? BtnStyle::Danger : BtnStyle::Primary)) {
        host.submit(row.action);
    }
}

// O que impede engatar/desengatar agora, do mais urgente ao estado do desengate interno.
void couplingHint(const PanelSnapshot &state, std::string &hint, ImU32 &color) {
    color = kAmber;
    if (state.paused)
        hint = "Jogo pausado ou no menu: engatar e desengatar ficam indisponíveis.";
    else if (state.settings.requireStopped && state.speedKmh > state.settings.maxSpeedKmh)
        hint = "Pare o caminhão para engatar ou desengatar.";
    else if (state.queuedCommands > 0)
        hint = "Há comandos esperando o jogo despausar.";
    else
        color = kMuted;
    const std::string internal =
        (state.memoryReady ? "Dolly e bitrem: " : "Dolly e bitrem indisponíveis: ") + state.memoryStatus;
    if (state.memoryStatus.empty()) return;
    if (!state.memoryReady) color = kAmber;
    hint += hint.empty() ? internal : "\n" + internal;
}

void paintCouplings(const Painter &p, PanelHost &host, Context &ctx, const Rect &area,
                    const PanelSnapshot &state) {
    const float footH = p.S(48);
    const std::vector<JointRow> rows = jointRows(state);
    const bool hasTrailer = !state.combination.joints.empty();
    const float rowH = p.S(50), step = rowH + p.S(4);

    ImGui::SetCursorScreenPos(area.min());
    ImGui::BeginChild("##joints", ImVec2(area.w, area.h - footH), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav);
    const Painter inner{ImGui::GetWindowDrawList(), p.f, p.s};
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Rect r{origin.x, origin.y + step * static_cast<float>(i), width, rowH};
        if (ctx.scrollToSelected && rows[i].selected) {
            ImGui::SetCursorScreenPos(r.min());
            ImGui::Dummy(ImVec2(r.w, r.h));
            ImGui::SetScrollHereY();
            ctx.scrollToSelected = false;
        }
        paintJointRow(inner, host, ctx, r, state, rows[i], hasTrailer);
    }
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + step * static_cast<float>(rows.size())));
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::EndChild();

    const float y = area.y + area.h - footH;
    std::string hint;
    ImU32 color = kMuted;
    couplingHint(state, hint, color);
    paragraph(p, p.f.tiny, hint, Rect{area.x + p.S(12), y + p.S(10), area.w - p.S(160), footH - p.S(10)},
              color);
    if (button(p, kHitDiagnose, Rect{area.x + area.w - p.S(130), y + p.S(10), p.S(130), p.S(32)},
               "Diagnóstico", true, BtnStyle::Secondary))
        host.submit("diagnostico");
}

struct SettingLine {
    const char *label;
    std::string value;
    double fraction; // < 0 = caixa liga/desliga
    bool changed;    // diferente do padrao
};

SettingLine settingLine(const PanelSettings &s, SettingRow row) {
    const PanelSettings standard;
    char buf[32];
    if (row == SettingRow::RequireStopped)
        return {"Exigir o caminhão parado", s.requireStopped ? "sim" : "não", -1.0,
                s.requireStopped != standard.requireStopped};
    if (row == SettingRow::MaxSpeed) {
        std::snprintf(buf, sizeof(buf), "%.1f km/h", s.maxSpeedKmh);
        return {"Velocidade máxima para engatar", buf, s.maxSpeedKmh / kSpeedSliderMaxKmh,
                s.maxSpeedKmh != standard.maxSpeedKmh};
    }
    std::snprintf(buf, sizeof(buf), "%.1f m", s.maxAttachDistanceM);
    return {"Distância máxima de engate", s.maxAttachDistanceM <= 0.0 ? "sem checar" : buf,
            s.maxAttachDistanceM / kAttachSliderMaxM, s.maxAttachDistanceM != standard.maxAttachDistanceM};
}

void paintToggle(const Painter &p, const Rect &track, bool on) {
    const float h = p.S(22), w = p.S(42);
    const Rect r{track.x, track.y + (track.h - h) * 0.5f, w, h};
    fillRound(p, r, h * 0.5f, on ? kAccent : rgb(200, 206, 214));
    p.dl->AddCircleFilled(ImVec2(on ? r.x + w - h * 0.5f : r.x + h * 0.5f, r.y + h * 0.5f), h * 0.5f - p.S(3),
                          kWhite, 24);
}

void paintSlider(const Painter &p, const Rect &track, double fraction, bool hot) {
    const float f = static_cast<float>(std::clamp(fraction, 0.0, 1.0));
    const float cy = track.y + track.h * 0.5f, rh = p.S(6);
    fillRound(p, Rect{track.x, cy - rh * 0.5f, track.w, rh}, rh * 0.5f, kGraySoft);
    if (f > 0) fillRound(p, Rect{track.x, cy - rh * 0.5f, track.w * f, rh}, rh * 0.5f, kAccent);
    const float knob = hot ? p.S(9) : p.S(8);
    const ImVec2 at(track.x + track.w * f, cy);
    p.dl->AddCircleFilled(at, knob, kWhite, 24);
    p.dl->AddCircle(at, knob, hot ? kAccentHover : kAccent, 24, p.S(2.5f));
}

void paintSettingRow(const Painter &p, Context &ctx, const Rect &r, int index) {
    const auto row = static_cast<SettingRow>(index);
    const SettingLine line = settingLine(ctx.draft.value(), row);
    const bool toggle = line.fraction < 0;
    const float labelW = p.S(290), valueW = p.S(110);
    const Rect track{r.x + labelW + p.S(24), r.y, r.w - labelW - valueW - p.S(48), r.h};

    // A faixa inteira da linha (selecao e roda do mouse); o controle fica por cima.
    const HitState whole = hit(kHitSetting + index, r, true, true);
    const HitState slider = hit(kHitSlider + index,
                                toggle ? Rect{track.x, track.y, p.S(42), track.h}
                                       : Rect{track.x - p.S(10), track.y, track.w + p.S(20), track.h},
                                true, true);
    const ImGuiIO &io = ImGui::GetIO();
    if (whole.clicked || slider.clicked || slider.held) ctx.settingRow = index;
    if ((whole.hovered || slider.hovered) && io.MouseWheel != 0.0f)
        edit(ctx, adjustSetting(ctx.draft.value(), row, io.MouseWheel > 0 ? 1 : -1));
    if (toggle && slider.clicked)
        edit(ctx, adjustSetting(ctx.draft.value(), row, ctx.draft.value().requireStopped ? -1 : 1));
    if (!toggle && slider.held) {
        ctx.dragging = index;
        ctx.selectionVisible = false; // o mouse manda agora
        PanelSettings changed = ctx.draft.value();
        const double value = sliderValue(row, (io.MousePos.x - track.x) / std::max(1.0f, track.w));
        (row == SettingRow::MaxSpeed ? changed.maxSpeedKmh : changed.maxAttachDistanceM) = value;
        edit(ctx, changed);
    } else if (ctx.dragging == index) {
        ctx.dragging = -1;
    }

    if (ctx.selectionVisible && ctx.settingRow == index)
        fillRound(p, r, p.S(8), kSelected);
    else if (whole.hovered || slider.hovered || ctx.dragging == index)
        fillRound(p, r, p.S(8), kBg);

    const SettingLine shown = settingLine(ctx.draft.value(), row);
    text(p, p.f.regular, shown.label, Rect{r.x + p.S(12), r.y, labelW, r.h}, kText);
    if (toggle)
        paintToggle(p, track, ctx.draft.value().requireStopped);
    else
        paintSlider(p, track, shown.fraction, slider.hovered || ctx.dragging == index);
    text(p, shown.changed ? p.f.bold : p.f.regular, shown.value,
         Rect{r.x + r.w - valueW - p.S(12), r.y, valueW, r.h}, shown.changed ? kAccent : kMuted,
         Align::Right);
}

void paintSettings(const Painter &p, Context &ctx, const Rect &area, const PanelSnapshot &state) {
    if (!state.settingsLoaded) {
        paragraph(p, p.f.bold, "O trailer_control.ini ainda não foi lido: ajustes indisponíveis.",
                  Rect{area.x + p.S(12), area.y + p.S(8), area.w - p.S(24), p.S(40)}, kAmber);
        return;
    }
    const float rowH = p.S(46);
    float y = area.y + p.S(4);
    for (int i = 0; i < kSettingRows; ++i, y += rowH)
        paintSettingRow(p, ctx, Rect{area.x, y, area.w, rowH - p.S(4)}, i);
    y += p.S(14);
    const float x = area.x + p.S(12), w = area.w - p.S(24);
    text(p, p.f.tiny, "Distância \"sem checar\" (0): o jogo puxa o reboque até o engate.",
         Rect{x, y, w, p.S(20)}, ctx.draft.value().maxAttachDistanceM <= 0.0 ? kAmber : kMuted);
    text(p, p.f.tiny,
         "Atalho do painel: " + narrow(app::prettyCombo(state.hotkey)) +
             " (abrir_tela no trailer_control.ini).",
         Rect{x, y + p.S(22), w, p.S(20)}, kMuted);
}

void paintMain(const Painter &p, PanelHost &host, Context &ctx, const Rect &r, const PanelSnapshot &state) {
    card(p, r);
    const float top = r.y + p.S(12);
    text(p, p.f.bold, "Controle", Rect{r.x + p.S(20), top, p.S(100), p.S(32)}, kText);
    float x = r.x + p.S(130);
    const char *const labels[] = {"Engates", "Ajustes"};
    for (const Tab tab : {Tab::Couplings, Tab::Settings}) {
        bool clicked = false;
        const int i = static_cast<int>(tab);
        x += tabPill(p, kHitTab + i, Rect{x, top, 0, p.S(32)}, labels[i], ctx.tab == tab, &clicked) + p.S(4);
        if (clicked) ctx.tab = tab;
    }

    const float right = r.x + r.w - p.S(16);
    if (button(p, kHitSave, Rect{right - p.S(110), top, p.S(110), p.S(32)}, "Salvar",
               canSaveSettings(state, ctx.draft), BtnStyle::Primary))
        save(host, state, ctx);
    if (button(p, kHitDefaults, Rect{right - p.S(280), top, p.S(160), p.S(32)}, "Restaurar padrão",
               state.settingsLoaded && ctx.draft.value() != PanelSettings{}, BtnStyle::Secondary))
        edit(ctx, PanelSettings{}); // vale depois de Salvar

    const Rect body{r.x + p.S(8), top + p.S(46), r.w - p.S(16), r.h - p.S(64)};
    if (ctx.tab == Tab::Couplings)
        paintCouplings(p, host, ctx, body, state);
    else
        paintSettings(p, ctx, body, state);
}

void paintMessage(const Painter &p, const Rect &r, const PanelSnapshot &state) {
    if (state.lastMessage.empty()) return;
    fillRound(p, r, p.S(8), state.lastOk ? kGreenSoft : kRedSoft);
    text(p, p.f.bold, state.lastMessage, Rect{r.x + p.S(14), r.y, r.w - p.S(28), r.h},
         state.lastOk ? kGreen : kRed);
}

void paintFooter(const Painter &p, Context &ctx, const Rect &r) {
    const float h = p.S(34), buttonW = p.S(120);
    if (button(p, kHitClose, Rect{r.x + r.w - buttonW, r.y + (r.h - h) * 0.5f, buttonW, h}, "Fechar", true,
               BtnStyle::Primary))
        ctx.closeRequested = true;
    const bool unsaved = ctx.draft.dirty();
    const float w = r.w - buttonW - p.S(12);
    text(p, unsaved ? p.f.bold : p.f.regular,
         std::string("plugin " TRAILER_CONTROL_VERSION "  \xC2\xB7  ") +
             (unsaved ? "ajustes não salvos" : "tudo salvo no .ini"),
         Rect{r.x, r.y + p.S(4), w, p.S(22)}, unsaved ? kAmber : kMuted);
    text(p, p.f.tiny,
         "Setas escolhem e ajustam  \xC2\xB7  Enter aciona  \xC2\xB7  Tab muda de aba  \xC2\xB7  "
         "Ctrl + S salva",
         Rect{r.x, r.y + p.S(26), w, p.S(20)}, kGray);
}

} // namespace

void applyStyle() {
    ImGui::StyleColorsLight();
}

Fonts loadFonts(float scale) {
    Fonts f;
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
    static const ImWchar ranges[] = {0x0020, 0x00FF, 0x2010, 0x2027, 0x2190, 0x2195, 0};
    const char *regularPath = "C:\\Windows\\Fonts\\segoeui.ttf";
    const char *boldPath = "C:\\Windows\\Fonts\\segoeuib.ttf";
    const bool have = GetFileAttributesA(regularPath) != INVALID_FILE_ATTRIBUTES &&
                      GetFileAttributesA(boldPath) != INVALID_FILE_ATTRIBUTES;
    auto add = [&](const char *path, float px) -> ImFont * {
        ImFontConfig cfg;
        cfg.OversampleH = 2;
        cfg.OversampleV = 1;
        return io.Fonts->AddFontFromFileTTF(path, px * scale, &cfg, ranges);
    };
    if (have) {
        f.regular = add(regularPath, 13.5f);
        f.bold = add(boldPath, 13.5f);
        f.title = add(boldPath, 18.0f);
        f.mid = add(boldPath, 22.0f);
        f.tiny = add(regularPath, 12.0f);
        f.unicode = f.regular && f.bold && f.title && f.mid && f.tiny;
    }
    if (!f.unicode) {
        // Sem Segoe UI (ou falhou): fonte embutida do ImGui, sem reticencias nem setas.
        io.Fonts->Clear();
        ImFontConfig cfg;
        cfg.SizePixels = 13.0f * scale;
        ImFont *builtin = io.Fonts->AddFontDefault(&cfg);
        f.regular = f.bold = f.title = f.mid = f.tiny = builtin;
    }
    io.FontDefault = f.regular;
    return f;
}

void onOpen(Context &ctx) {
    ctx.draft.discard();
    ctx.closeRequested = false;
    ctx.selectionVisible = false;
    ctx.scrollToSelected = false;
    ctx.dragging = -1;
}

void draw(const PanelSnapshot &state, PanelHost &host, Context &ctx, const Fonts &fonts, float scale) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), display,
                                                  IM_COL32(0, 0, 0, 120)); // escurece o jogo atras

    const float w = std::min(kWidth * scale, display.x - kMargin);
    const float h = std::min(kHeight * scale, display.y - kMargin);
    ImGui::SetNextWindowPos(ImVec2(std::floor((display.x - w) * 0.5f), std::floor((display.y - h) * 0.5f)));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::SetNextWindowFocus();
    ImGui::Begin("##trailer_control", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav);
    ImGui::PushFont(fonts.regular);

    const Painter p{ImGui::GetWindowDrawList(), fonts, scale};
    const ImVec2 o = ImGui::GetWindowPos();
    const Rect win{o.x, o.y, w, h};

    ctx.draft.sync(state.settings, GetTickCount64());
    handleKeys(host, state, ctx);

    fillRound(p, win, p.S(10), kBg);
    strokeRound(p, win, p.S(10), rgb(0, 0, 0, 90));
    paintHeader(p, win, state);

    const float m = p.S(20);
    const float footerH = p.S(52);
    const Rect content{win.x + m, win.y + p.S(56) + m, w - 2 * m, h - p.S(56) - m - footerH - p.S(6)};
    const Rect metrics{content.x, content.y, content.w, p.S(100)};
    paintMetrics(p, metrics, state);
    const float messageH = p.S(40);
    const Rect main{content.x, metrics.y + metrics.h + p.S(14), content.w,
                    content.h - metrics.h - p.S(14) - messageH - p.S(12)};
    paintMain(p, host, ctx, main, state);
    paintMessage(p, Rect{content.x, main.y + main.h + p.S(12), content.w, messageH}, state);
    paintFooter(p, ctx, Rect{win.x + m, win.y + h - footerH, w - 2 * m, footerH});

    ImGui::PopFont();
    ImGui::End();
    ImGui::PopStyleVar(3);
}

} // namespace tc::ui

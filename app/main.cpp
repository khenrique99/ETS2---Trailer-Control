// Trailer Control - app externo.
//
// Janela que mostra a composicao do caminhao (lida de status.json, escrito pelo plugin dentro
// do jogo) e manda comandos de engatar/desengatar (command.txt). Funciona em outro monitor;
// nao toca no processo do jogo. Sem o jogo aberto, o "modo demonstracao" simula um rodotrem.
//
// Uso: TrailerControl.exe [--demo]

#include "hotkey_text.h"
#include "model.h"
#include "settings.h"
#include "shared/hotkey_combo.h"
#include "shared/ini_edit.h"
#include "shared/ipc.h"

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;
using namespace tc::app;

namespace {

// ------------------------------------------------------------------ cores / medidas

struct Palette {
    Color bg{255, 243, 244, 246};
    Color header{255, 24, 31, 42};
    Color headerText{255, 255, 255, 255};
    Color card{255, 255, 255, 255};
    Color border{255, 222, 226, 231};
    Color text{255, 31, 35, 40};
    Color muted{255, 101, 109, 118};
    Color accent{255, 37, 99, 235};
    Color accentHover{255, 29, 78, 216};
    Color green{255, 26, 127, 55};
    Color greenSoft{255, 220, 245, 228};
    Color red{255, 207, 34, 46};
    Color redSoft{255, 255, 230, 232};
    Color amber{255, 154, 103, 0};
    Color amberSoft{255, 255, 244, 214};
    Color gray{255, 140, 149, 159};
    Color graySoft{255, 234, 238, 242};
    Color selected{255, 232, 240, 254};
    Color truck{255, 255, 255, 255};
    Color truckOutline{255, 150, 158, 168}; // cabine branca precisa de contorno sobre o card branco
    Color trailer{255, 40, 40, 40};
    Color dolly{255, 180, 120, 0};
    // desenho dos veiculos
    Color chassis{255, 52, 60, 74};
    Color tyre{255, 31, 35, 40};
    Color hub{255, 176, 184, 194};
    Color glass{255, 214, 230, 255};
    Color headlight{255, 255, 214, 102};
    Color trailerDark{255, 22, 22, 22};
};
const Palette P;

enum HitId {
    kHitNone = 0,
    kHitTopmost = 1,
    kHitFolder = 2,
    kHitDemo = 3,
    kHitDiagnose = 4,
    kHitSettings = 5,
    kHitRowAction = 1000, // + indice da articulacao
    kHitRow = 2000,       // + indice
    kHitNode = 3000,      // + indice
    kHitScenario = 4000,  // + indice (so na demonstracao)
};

struct Hit {
    RectF r;
    int id;
    bool enabled;
};

// ------------------------------------------------------------------ estado do app

struct App {
    HWND hwnd = nullptr;
    float scale = 1.0f;
    std::unique_ptr<Source> source;
    GameState state;
    int selected = 0;
    bool topmost = false;
    HWND gameHwnd = nullptr; // janela do jogo (vem do plugin) para "voltar ao jogo"
    AppPrefs prefs;
    std::vector<Hit> hits;
    int hover = kHitNone;
    int pressed = kHitNone;
    bool tracking = false;

    struct PendingCmd {
        long long seq;
        int joint;
        unsigned long long sentAt;
    };
    std::vector<PendingCmd> pending;
    std::wstring localMessage; // mensagens do proprio app (ex.: sem resposta)
    bool localMessageOk = true;
    long long shownSeq = 0;
};
App g;

void returnToGame();

// Atalho que abre a tela (vem do plugin); com a tela na frente, ele tambem volta ao jogo.
std::string appHotkey() {
    const std::string h = narrow(g.state.appHotkey);
    return h.empty() ? std::string(tc::hotkey::kDefaultCombo) : h;
}

bool isAppHotkey(WPARAM vk) {
    const std::string c = makeCombo((GetKeyState(VK_CONTROL) & 0x8000) != 0, (GetKeyState(VK_SHIFT) & 0x8000) != 0,
                                    (GetKeyState(VK_MENU) & 0x8000) != 0, static_cast<unsigned>(vk));
    return !c.empty() && c == appHotkey();
}

float S(float v) { return v * g.scale; }

// ------------------------------------------------------------------ desenho util

void roundRectPath(GraphicsPath &path, const RectF &r, float radius) {
    const float d = radius * 2;
    path.Reset();
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
}

void fillRound(Graphics &gr, const RectF &r, float radius, const Color &c) {
    GraphicsPath path;
    roundRectPath(path, r, radius);
    SolidBrush b(c);
    gr.FillPath(&b, &path);
}

void strokeRound(Graphics &gr, const RectF &r, float radius, const Color &c, float width = 1.0f) {
    GraphicsPath path;
    roundRectPath(path, r, radius);
    Pen pen(c, width);
    gr.DrawPath(&pen, &path);
}

enum class Align { Left, Center, Right };

void text(Graphics &gr, const std::wstring &s, const RectF &r, float sizePx, const Color &c, bool bold = false,
          Align align = Align::Left, bool vcenter = true) {
    FontFamily fam(L"Segoe UI");
    Font font(&fam, sizePx, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat fmt;
    fmt.SetAlignment(align == Align::Left ? StringAlignmentNear
                     : align == Align::Center ? StringAlignmentCenter
                                              : StringAlignmentFar);
    fmt.SetLineAlignment(vcenter ? StringAlignmentCenter : StringAlignmentNear);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush b(c);
    gr.DrawString(s.c_str(), -1, &font, r, &fmt, &b);
}

float textWidth(Graphics &gr, const std::wstring &s, float sizePx, bool bold = false) {
    FontFamily fam(L"Segoe UI");
    Font font(&fam, sizePx, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    RectF out;
    gr.MeasureString(s.c_str(), -1, &font, PointF(0, 0), &out);
    return out.Width;
}

void addHit(const RectF &r, int id, bool enabled = true) { g.hits.push_back({r, id, enabled}); }

// Botao: primario (azul), perigo (vermelho), secundario (contorno).
enum class BtnStyle { Primary, Danger, Secondary };

void button(Graphics &gr, const RectF &r, const std::wstring &label, int id, bool enabled, BtnStyle style) {
    const bool hot = enabled && g.hover == id;
    const bool down = hot && g.pressed == id;
    Color fill, fg, border;
    if (!enabled) {
        fill = P.graySoft;
        fg = P.gray;
        border = P.graySoft;
    } else if (style == BtnStyle::Primary) {
        fill = hot ? P.accentHover : P.accent;
        fg = P.headerText;
        border = fill;
    } else if (style == BtnStyle::Danger) {
        fill = hot ? Color(255, 170, 25, 35) : P.red;
        fg = P.headerText;
        border = fill;
    } else {
        fill = hot ? P.graySoft : P.card;
        fg = P.text;
        border = P.border;
    }
    RectF rr = r;
    if (down) rr.Offset(0, S(1));
    fillRound(gr, rr, S(6), fill);
    if (style == BtnStyle::Secondary || !enabled) strokeRound(gr, rr, S(6), border);
    text(gr, label, rr, S(13), fg, true, Align::Center);
    addHit(r, id, enabled);
}

void chip(Graphics &gr, const RectF &r, const std::wstring &label, const Color &fg, const Color &bg) {
    fillRound(gr, r, r.Height / 2, bg);
    SolidBrush dot(fg);
    const float d = S(8);
    gr.FillEllipse(&dot, r.X + S(10), r.Y + (r.Height - d) / 2, d, d);
    text(gr, label, RectF(r.X + S(22), r.Y, r.Width - S(26), r.Height), S(12.5f), fg, true);
}

// ------------------------------------------------------------------ regras de UI

bool commandsBlocked(std::wstring *why) {
    const GameState &s = g.state;
    if (!s.connected) {
        if (why) *why = L"Jogo não conectado";
        return true;
    }
    if (s.requireStopped && s.speedKmh > s.maxSpeedKmh) {
        if (why) *why = L"Pare o caminhão";
        return true;
    }
    return false;
}

bool jointPending(int joint) {
    for (const auto &p : g.pending)
        if (p.joint == joint) return true;
    return false;
}

std::wstring unitLabel(int unitIndex) {
    for (const auto &u : g.state.units) {
        if (u.index != unitIndex) continue;
        if (u.kind == L"cavalo") return L"Cavalo";
        if (u.kind == L"dolly") return L"Dolly";
        int n = 0;
        for (const auto &v : g.state.units) {
            if (v.kind == L"carreta") ++n;
            if (v.index == unitIndex) break;
        }
        return L"Carreta " + std::to_wstring(n);
    }
    return L"?";
}

// "Lanca do dolly" (sem acento no plugin) -> rotulo com acento para a tela.
std::wstring niceKind(const std::wstring &k) {
    if (k == L"Lanca do dolly") return L"Lança do dolly";
    if (k == L"Engate de lanca") return L"Engate de lança";
    return k;
}

void sendCommand(const std::string &action, int joint) {
    const long long seq = g.source->send(action);
    if (seq == 0) {
        g.localMessage = L"Não foi possível gravar o comando na pasta Documentos\\ETS2TrailerControl.";
        g.localMessageOk = false;
        return;
    }
    if (joint >= 0) g.pending.push_back({seq, joint, GetTickCount64()});
    g.localMessage.clear();
}

void toggleJoint(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g.state.joints.size())) return;
    const JointView &j = g.state.joints[static_cast<size_t>(idx)];
    g.selected = idx;
    sendCommand(std::string(j.coupled ? "desengatar " : "engatar ") + std::to_string(idx), idx);
    // Volta ao jogo: se ele pausou com a tela na frente, o comando roda ao despausar.
    if (g.prefs.returnToGame && g.gameHwnd && !g.source->isDemo()) SetTimer(g.hwnd, 2, 300, nullptr);
}

void selectJoint(int idx, bool tellPlugin) {
    if (idx < 0 || idx >= static_cast<int>(g.state.joints.size())) return;
    g.selected = idx;
    if (tellPlugin && g.state.connected) sendCommand("selecionar " + std::to_string(idx), -1);
}

void setTopmost(bool on) {
    g.topmost = on;
    SetWindowPos(g.hwnd, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
}

void setDemo(bool on) {
    if (on) g.source = std::make_unique<DemoSource>();
    else g.source = std::make_unique<PluginSource>();
    g.state = GameState{};
    g.pending.clear();
    g.localMessage.clear();
    g.selected = 0;
    g.source->poll(g.state);
}

void setScenario(int index) {
    g.source->setScenario(index);
    g.pending.clear();
    g.localMessage.clear();
    g.selected = 0;
    g.source->poll(g.state);
}

// Devolve o foco ao jogo e tira a tela da frente (Esc, o atalho ou depois de um comando).
void returnToGame() {
    if (g.gameHwnd && IsWindow(g.gameHwnd)) {
        SetForegroundWindow(g.gameHwnd);
        ShowWindow(g.hwnd, SW_MINIMIZE);
    } else {
        ShowWindow(g.hwnd, SW_MINIMIZE);
    }
}

// O plugin pediu para aparecer (atalho no jogo).
void showFromGame(HWND game) {
    if (game) g.gameHwnd = game;
    if (IsIconic(g.hwnd)) ShowWindow(g.hwnd, SW_RESTORE);
    else ShowWindow(g.hwnd, SW_SHOW);
    SetForegroundWindow(g.hwnd);
    InvalidateRect(g.hwnd, nullptr, FALSE);
}

void openSettings() {
    const std::wstring path = !g.state.configPath.empty() ? g.state.configPath : g.prefs.lastConfigPath;
    if (showSettingsDialog(g.hwnd, path, g.prefs)) {
        if (g.state.connected && !g.source->isDemo()) {
            sendCommand("recarregar", -1);
        } else {
            g.localMessage = L"Configurações salvas. Valem na próxima vez que o jogo abrir.";
            g.localMessageOk = true;
        }
    }
}

// ------------------------------------------------------------------ pintura

void paintHeader(Graphics &gr, float w) {
    SolidBrush hb(P.header);
    gr.FillRectangle(&hb, 0.f, 0.f, w, S(56));
    text(gr, L"Trailer Control", RectF(S(20), 0, S(260), S(56)), S(18), P.headerText, true);
    if (!g.source->isDemo())
        text(gr, L"Voltar ao jogo:  Esc  ou  " + prettyCombo(appHotkey()), RectF(S(196), 0, w - S(420), S(56)), S(12.5f), P.gray);

    const GameState &s = g.state;
    std::wstring label;
    Color fg, bg;
    if (g.source->isDemo()) {
        label = L"Demonstração";
        fg = P.accent;
        bg = P.selected;
    } else if (!s.fileFound || !s.connected) {
        label = L"Aguardando o jogo";
        fg = P.gray;
        bg = P.graySoft;
    } else if (s.paused) {
        label = L"Jogo pausado";
        fg = P.amber;
        bg = P.amberSoft;
    } else {
        label = L"Jogo conectado";
        fg = P.green;
        bg = P.greenSoft;
    }
    const float cw = S(176);
    chip(gr, RectF(w - cw - S(20), S(14), cw, S(28)), label, fg, bg);
}

void paintWaiting(Graphics &gr, const RectF &area) {
    fillRound(gr, area, S(10), P.card);
    strokeRound(gr, area, S(10), P.border);
    const float cx = area.X + S(28);
    float y = area.Y + S(28);
    text(gr, L"Aguardando o jogo…", RectF(cx, y, area.Width - S(56), S(30)), S(20), P.text, true);
    y += S(42);
    const wchar_t *lines[] = {
        L"1. Instale trailer_control.dll e trailer_control.ini em  …\\Euro Truck Simulator 2\\bin\\win_x64\\plugins",
        L"2. Abra o ETS2 e aceite o aviso de \"SDK features\".",
        L"3. Entre no jogo com o caminhão: este app conecta sozinho.",
    };
    for (const wchar_t *l : lines) {
        text(gr, l, RectF(cx, y, area.Width - S(56), S(24)), S(13.5f), P.muted);
        y += S(28);
    }
    if (g.state.fileFound) {
        y += S(4);
        text(gr, L"Existe um status.json antigo, mas o plugin não está atualizando (jogo fechado?).",
             RectF(cx, y, area.Width - S(56), S(24)), S(12.5f), P.amber);
        y += S(28);
    }
    y += S(10);
    button(gr, RectF(cx, y, S(200), S(38)), L"Ver demonstração", kHitDemo, true, BtnStyle::Primary);
    button(gr, RectF(cx + S(212), y, S(150), S(38)), L"Abrir pasta", kHitFolder, true, BtnStyle::Secondary);
}

// ------------------------------------------------------------------ veiculos (vista lateral)
// A frente do cavalo aponta para a esquerda. Alturas em pixels fixos; posicoes horizontais em
// fracao da largura da unidade, para a mesma forma servir em qualquer largura.

struct VehicleGeo {
    float x, w;     // faixa horizontal da unidade
    float chassisY; // linha do chassi: e onde as articulacoes se ligam
    float groundY;
};

// Peso de largura relativo de cada tipo (carreta e bem mais comprida que o cavalo e o dolly).
float unitWeight(const std::wstring &kind) {
    if (kind == L"cavalo") return 1.0f;
    if (kind == L"dolly") return 0.7f;
    return 1.9f;
}

void drawWheel(Graphics &gr, float cx, float groundY, float r) {
    SolidBrush tyre(P.tyre);
    gr.FillEllipse(&tyre, cx - r, groundY - 2 * r, 2 * r, 2 * r);
    SolidBrush hub(P.hub);
    const float h = r * 0.45f;
    gr.FillEllipse(&hub, cx - h, groundY - r - h, 2 * h, 2 * h);
}

void drawAxles(Graphics &gr, const VehicleGeo &v, std::initializer_list<float> fractions, float maxR) {
    const float r = std::min(S(9), v.w * maxR);
    for (const float f : fractions) drawWheel(gr, v.x + f * v.w, v.groundY, r);
}

void drawTruck(Graphics &gr, const VehicleGeo &v) {
    auto X = [&](float f) { return v.x + f * v.w; };
    const float yc = v.chassisY;

    fillRound(gr, RectF(X(0.04f), yc - S(3), v.w * 0.96f, S(7)), S(2), P.chassis);
    fillRound(gr, RectF(X(0.54f), yc + S(4), v.w * 0.08f, S(8)), S(3), P.chassis); // tanque
    fillRound(gr, RectF(X(0.66f), yc - S(7), v.w * 0.30f, S(5)), S(2), P.tyre);    // quinta roda

    const PointF cab[] = {{X(0.0f), yc - S(2)},   {X(0.0f), yc - S(30)}, {X(0.07f), yc - S(50)},
                          {X(0.52f), yc - S(50)}, {X(0.52f), yc - S(2)}};
    SolidBrush cabBrush(P.truck);
    gr.FillPolygon(&cabBrush, cab, 5);
    Pen outline(P.truckOutline, S(1.2f));
    outline.SetLineJoin(LineJoinRound);
    gr.DrawPolygon(&outline, cab, 5);

    const PointF win[] = {{X(0.08f), yc - S(28)}, {X(0.12f), yc - S(44)}, {X(0.31f), yc - S(44)}, {X(0.31f), yc - S(28)}};
    SolidBrush glass(P.glass);
    gr.FillPolygon(&glass, win, 4);
    gr.DrawPolygon(&outline, win, 4);

    Pen door(P.truckOutline, S(1));
    gr.DrawLine(&door, X(0.38f), yc - S(46), X(0.38f), yc - S(6));
    fillRound(gr, RectF(X(0.0f), yc - S(13), std::max(S(3), v.w * 0.035f), S(5)), S(1), P.headlight);

    drawAxles(gr, v, {0.20f, 0.74f, 0.90f}, 0.075f);
}

// Graneleiro generico: carroceria com nervuras. Se atras vem outra carreta (bitrem) leva a quinta
// roda na traseira; se vem dolly, nao.
void drawGrainTrailer(Graphics &gr, const VehicleGeo &v, bool rearFifthWheel) {
    auto X = [&](float f) { return v.x + f * v.w; };
    const float yc = v.chassisY;

    fillRound(gr, RectF(X(0.0f), yc - S(3), v.w, S(7)), S(2), P.chassis);

    const float bodyEnd = rearFifthWheel ? 0.76f : 0.985f;
    const RectF body(X(0.02f), yc - S(50), v.w * (bodyEnd - 0.02f), S(46));
    fillRound(gr, body, S(4), P.trailer);
    Pen rib(Color(70, 255, 255, 255), S(1));
    const int ribs = std::max(3, static_cast<int>(body.Width / S(18)));
    for (int i = 1; i < ribs; ++i) {
        const float rx = body.X + body.Width * static_cast<float>(i) / static_cast<float>(ribs);
        gr.DrawLine(&rib, rx, body.Y + S(8), rx, body.Y + body.Height - S(4));
    }
    fillRound(gr, RectF(body.X, body.Y, body.Width, S(5)), S(2), P.trailerDark);

    fillRound(gr, RectF(X(0.03f), yc + S(4), S(6), S(4)), S(1), P.tyre); // pino-rei
    if (rearFifthWheel) fillRound(gr, RectF(X(0.78f), yc - S(7), v.w * 0.20f, S(5)), S(2), P.tyre);

    drawAxles(gr, v, {0.60f, 0.75f, 0.90f}, 0.06f);
}

// Dolly: lanca na frente, quinta roda em cima (recebe o pino-rei da carreta de tras).
void drawDolly(Graphics &gr, const VehicleGeo &v) {
    auto X = [&](float f) { return v.x + f * v.w; };
    const float yc = v.chassisY;

    Pen drawbar(P.chassis, S(3));
    gr.DrawLine(&drawbar, X(0.0f), yc + S(0.5f), X(0.42f), yc + S(0.5f));
    fillRound(gr, RectF(X(0.34f), yc - S(3), v.w * 0.66f, S(7)), S(2), P.dolly);
    fillRound(gr, RectF(X(0.46f), yc - S(9), v.w * 0.50f, S(6)), S(2), P.tyre);

    drawAxles(gr, v, {0.58f, 0.84f}, 0.11f);
}

void paintCombination(Graphics &gr, const RectF &card) {
    const GameState &s = g.state;
    fillRound(gr, card, S(10), P.card);
    strokeRound(gr, card, S(10), P.border);

    text(gr, s.combination.empty() ? L"Sem composição" : s.combination,
         RectF(card.X + S(20), card.Y + S(12), card.Width - S(260), S(28)), S(16), P.text, true);
    std::wstring ver = L"jogo " + (s.exeVersion.empty() ? L"?" : s.exeVersion) + L"  ·  plugin " +
                       (s.pluginVersion.empty() ? L"?" : s.pluginVersion);
    text(gr, ver, RectF(card.X + card.Width - S(260), card.Y + S(12), S(240), S(28)), S(12), P.muted, false,
         Align::Right);

    const size_t n = s.units.size();
    if (n == 0) return;
    const float gap = n > 4 ? S(38) : S(46);
    const float avail = card.Width - S(40) - gap * static_cast<float>(n - 1);
    float weights = 0;
    for (const UnitView &u : s.units) weights += unitWeight(u.kind);
    const float unit = std::min(avail / weights, S(120));
    const float totalW = unit * weights + gap * static_cast<float>(n - 1);
    float x = card.X + (card.Width - totalW) / 2;

    const float groundY = card.Y + S(52) + S(74);
    const float chassisY = groundY - S(17);

    // chao
    Pen road(P.border, S(2));
    gr.DrawLine(&road, card.X + S(20), groundY + S(1), card.X + card.Width - S(20), groundY + S(1));

    std::vector<RectF> boxes;
    for (size_t i = 0; i < n; ++i) {
        const UnitView &u = s.units[i];
        const float w = unit * unitWeight(u.kind);
        const VehicleGeo v{x, w, chassisY, groundY};
        boxes.push_back(RectF(x, chassisY, w, 0));

        if (u.kind == L"cavalo") {
            drawTruck(gr, v);
        } else if (u.kind == L"dolly") {
            drawDolly(gr, v);
        } else {
            const bool nextIsTrailer = i + 1 < n && s.units[i + 1].kind != L"dolly";
            drawGrainTrailer(gr, v, nextIsTrailer);
        }

        const float labelW = w + gap - S(8);
        const float lx = x + w / 2 - labelW / 2;
        text(gr, unitLabel(u.index), RectF(lx, groundY + S(8), labelW, S(20)), S(13.5f), P.text, true, Align::Center);
        text(gr, u.name, RectF(lx, groundY + S(27), labelW, S(18)), S(11.5f), P.muted, false, Align::Center);
        x += w + gap;
    }

    for (size_t i = 0; i + 1 < boxes.size() && i < s.joints.size(); ++i) {
        const JointView &j = s.joints[i];
        const float x1 = boxes[i].X + boxes[i].Width, x2 = boxes[i + 1].X;
        const float cy = chassisY + S(0.5f);
        const float cx = (x1 + x2) / 2;
        const Color c = jointPending(j.index) ? P.amber : (j.coupled ? P.green : P.red);
        Pen line(c, S(3));
        if (j.coupled) {
            gr.DrawLine(&line, x1, cy, x2, cy);
        } else {
            gr.DrawLine(&line, x1, cy, cx - S(14), cy);
            gr.DrawLine(&line, cx + S(14), cy, x2, cy);
        }
        const float rad = S(13);
        if (static_cast<int>(i) == g.selected) {
            Pen ring(P.accent, S(2.5f));
            gr.DrawEllipse(&ring, cx - rad - S(5), cy - rad - S(5), (rad + S(5)) * 2, (rad + S(5)) * 2);
        }
        SolidBrush nb(c);
        gr.FillEllipse(&nb, cx - rad, cy - rad, rad * 2, rad * 2);
        text(gr, std::to_wstring(j.index), RectF(cx - rad, cy - rad, rad * 2, rad * 2), S(12), P.headerText, true,
             Align::Center);
        addHit(RectF(cx - rad - S(6), cy - rad - S(6), (rad + S(6)) * 2, (rad + S(6)) * 2), kHitNode + j.index);
    }
}

// Demonstracao: um botao por composicao, para ver cada situacao sem abrir o jogo.
void paintScenarios(Graphics &gr, const RectF &r) {
    const int count = g.source->scenarioCount();
    if (count <= 0) return;
    const float labelW = S(76), gap = S(8);
    text(gr, L"Situação:", RectF(r.X + S(4), r.Y, labelW, r.Height), S(12.5f), P.muted, true);
    const float btnW = std::min(S(104), (r.Width - labelW - gap * static_cast<float>(count)) / static_cast<float>(count));
    float x = r.X + labelW;
    for (int i = 0; i < count; ++i) {
        button(gr, RectF(x, r.Y + S(2), btnW, r.Height - S(4)), g.source->scenarioLabel(i), kHitScenario + i, true,
               i == g.source->scenario() ? BtnStyle::Primary : BtnStyle::Secondary);
        x += btnW + gap;
    }
}

void paintJoints(Graphics &gr, const RectF &card) {
    const GameState &s = g.state;
    fillRound(gr, card, S(10), P.card);
    strokeRound(gr, card, S(10), P.border);
    text(gr, L"Articulações", RectF(card.X + S(20), card.Y + S(10), S(200), S(26)), S(14), P.text, true);

    if (s.joints.empty()) {
        text(gr, L"Nenhum reboque detectado. Pegue uma carga ou engate um reboque.",
             RectF(card.X + S(20), card.Y + S(44), card.Width - S(40), S(24)), S(13), P.muted);
        return;
    }

    std::wstring blockedWhy;
    const bool blocked = commandsBlocked(&blockedWhy);
    const float maxRowH = S(54);
    const float rowH = std::min(maxRowH, (card.Height - S(54)) / static_cast<float>(s.joints.size()));
    float y = card.Y + S(42);
    for (const JointView &j : s.joints) {
        if (y + rowH > card.Y + card.Height - S(6)) break;
        const RectF row(card.X + S(10), y, card.Width - S(20), rowH - S(4));
        const bool sel = j.index == g.selected;
        if (sel) fillRound(gr, row, S(8), P.selected);
        else if (g.hover == kHitRow + j.index) fillRound(gr, row, S(8), P.bg);
        addHit(row, kHitRow + j.index);

        const bool pend = jointPending(j.index);
        const Color c = pend ? P.amber : (j.coupled ? P.green : P.red);
        SolidBrush nb(c);
        const float rad = S(13);
        gr.FillEllipse(&nb, row.X + S(12), row.Y + row.Height / 2 - rad, rad * 2, rad * 2);
        text(gr, std::to_wstring(j.index), RectF(row.X + S(12), row.Y + row.Height / 2 - rad, rad * 2, rad * 2),
             S(12), P.headerText, true, Align::Center);

        const float tx = row.X + S(50);
        const float btnW = S(124), chipW = S(112);
        const float textW = row.Width - (tx - row.X) - btnW - chipW - S(36);
        const bool compact = rowH < S(52);
        const float titleY = compact ? S(3) : S(5);
        const float titleH = compact ? S(19) : S(22);
        const float detailY = compact ? S(22) : S(26);
        const float detailH = compact ? S(17) : S(20);
        const float detailFont = compact ? S(11.5f) : S(12);
        text(gr, niceKind(j.kind), RectF(tx, row.Y + titleY, textW, titleH), compact ? S(13) : S(14), P.text, true);

        std::wstring sub = unitLabel(j.front) + L"  ↔  " + unitLabel(j.rear);
        const bool noBackend = j.backend == L"nenhum";
        Color subColor = P.muted;
        if (noBackend) {
            sub += j.index == 0 ? L"   ·   controle nativo indisponível"
                                : L"   ·   indisponível: " + (s.memoryStatus.empty() ? L"backend de memória desligado"
                                                                                       : s.memoryStatus);
            subColor = P.amber;
        } else if (j.index == 0 && !s.inputActive && !g.source->isDemo()) {
            sub += L"   ·   use a tecla do jogo para engatar e desengatar";
        } else if (j.fromMemory) {
            sub += L"   ·   estado lido da memória";
        }
        text(gr, sub, RectF(tx, row.Y + detailY, textW, detailH), detailFont, subColor);

        const float chipH = compact ? S(24) : S(26);
        const RectF chipR(row.X + row.Width - btnW - chipW - S(22), row.Y + (row.Height - chipH) / 2, chipW, chipH);
        if (pend) chip(gr, chipR, L"Enviando…", P.amber, P.amberSoft);
        else if (j.coupled) chip(gr, chipR, L"Engatada", P.green, P.greenSoft);
        else chip(gr, chipR, L"Solta", P.red, P.redSoft);

        const bool inputUnavailable = j.index == 0 && !s.inputActive && !g.source->isDemo();
        const bool enabled = !blocked && !noBackend && !inputUnavailable && !pend;
        const float btnH = compact ? S(30) : S(34);
        const RectF btn(row.X + row.Width - btnW - S(10), row.Y + (row.Height - btnH) / 2, btnW, btnH);
        if (!inputUnavailable) {
            button(gr, btn, j.coupled ? L"Desengatar" : L"Engatar", kHitRowAction + j.index, enabled,
                   j.coupled ? BtnStyle::Danger : BtnStyle::Primary);
        }
        y += rowH;
    }

    if (!blocked && s.paused && !g.source->isDemo()) {
        text(gr, L"Jogo pausado: o comando roda quando você voltar ao jogo",
             RectF(card.X + card.Width - S(430), card.Y + S(10), S(410), S(26)), S(12.5f), P.amber, true, Align::Right);
    }
    if (blocked) {
        text(gr, blockedWhy, RectF(card.X + card.Width - S(300), card.Y + S(10), S(280), S(26)), S(12.5f), P.amber,
             true, Align::Right);
    }
}

void paintMessage(Graphics &gr, const RectF &r) {
    const GameState &s = g.state;
    std::wstring msg = g.localMessage;
    bool ok = g.localMessageOk;
    if (msg.empty()) {
        msg = s.lastMessage;
        ok = s.lastOk;
    }
    if (msg.empty()) return;
    fillRound(gr, r, S(8), ok ? P.greenSoft : P.redSoft);
    text(gr, msg, RectF(r.X + S(14), r.Y, r.Width - S(28), r.Height), S(13), ok ? P.green : P.red, true);
}

void paintFooter(Graphics &gr, const RectF &r) {
    const GameState &s = g.state;
    float x = r.X + r.Width;
    const float h = S(34), y = r.Y + (r.Height - h) / 2;
    x -= S(150);
    button(gr, RectF(x, y, S(150), h), g.source->isDemo() ? L"Sair da demo" : L"Demonstração", kHitDemo, true,
           BtnStyle::Secondary);
    x -= S(130);
    button(gr, RectF(x, y, S(120), h), L"Configurações", kHitSettings, true, BtnStyle::Secondary);
    x -= S(170);
    button(gr, RectF(x, y, S(160), h), g.topmost ? L"✓ Sempre no topo" : L"Sempre no topo", kHitTopmost, true,
           BtnStyle::Secondary);
    if (s.connected && !g.source->isDemo()) {
        x -= S(130);
        button(gr, RectF(x, y, S(120), h), L"Diagnóstico", kHitDiagnose, true, BtnStyle::Secondary);
    }
    // Texto no espaco que sobrou a esquerda dos botoes.
    if (s.connected || g.source->isDemo()) {
        wchar_t buf[128];
        if (s.requireStopped)
            swprintf_s(buf, L"%.1f km/h  ·  limite %d km/h", s.speedKmh,
                       static_cast<int>(s.maxSpeedKmh));
        else
            swprintf_s(buf, L"%.1f km/h", s.speedKmh);
        const bool fast = s.requireStopped && s.speedKmh > s.maxSpeedKmh;
        text(gr, buf, RectF(r.X, r.Y, x - r.X - S(12), r.Height), S(12.5f), fast ? P.amber : P.muted, fast);
    }
}

void paint(HDC hdc, const RECT &rc) {
    const float w = static_cast<float>(rc.right - rc.left), h = static_cast<float>(rc.bottom - rc.top);
    Graphics gr(hdc);
    gr.SetSmoothingMode(SmoothingModeAntiAlias);
    gr.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    gr.Clear(P.bg);
    g.hits.clear();

    paintHeader(gr, w);
    const float m = S(20);
    const float footerH = S(52);
    const RectF footer(m, h - footerH, w - 2 * m, footerH);
    const bool live = g.source->isDemo() || (g.state.fileFound && g.state.connected);
    const RectF content(m, S(56) + m, w - 2 * m, h - S(56) - m - footerH - S(6));
    if (!live) {
        paintWaiting(gr, content);
    } else {
        const RectF combo(content.X, content.Y, content.Width, S(184));
        paintCombination(gr, combo);
        const float msgH = S(40);
        float next = combo.Y + combo.Height + S(10);
        if (g.source->scenarioCount() > 0) {
            const float barH = S(34);
            paintScenarios(gr, RectF(content.X, next, content.Width, barH));
            next += barH + S(10);
        }
        const RectF joints(content.X, next, content.Width, content.Y + content.Height - msgH - S(12) - next);
        paintJoints(gr, joints);
        paintMessage(gr, RectF(content.X, joints.Y + joints.Height + S(12), content.Width, msgH));
    }
    paintFooter(gr, footer);
}

int hitTest(int x, int y) {
    // Ultimos desenhados ficam por cima (botao dentro da linha).
    for (auto it = g.hits.rbegin(); it != g.hits.rend(); ++it) {
        if (it->r.Contains(static_cast<REAL>(x), static_cast<REAL>(y))) return it->enabled ? it->id : kHitNone;
    }
    return kHitNone;
}

void onClick(int id) {
    if (id == kHitTopmost) setTopmost(!g.topmost);
    else if (id == kHitFolder) {
        const std::wstring dir = tc::ipc::folder();
        if (!dir.empty()) ShellExecuteW(g.hwnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (id == kHitDemo) setDemo(!g.source->isDemo());
    else if (id == kHitDiagnose) sendCommand("diagnostico", -1);
    else if (id == kHitSettings) openSettings();
    else if (id >= kHitRowAction && id < kHitRow) toggleJoint(id - kHitRowAction);
    else if (id >= kHitRow && id < kHitNode) selectJoint(id - kHitRow, true);
    else if (id >= kHitScenario) setScenario(id - kHitScenario);
    else if (id >= kHitNode) selectJoint(id - kHitNode, true);
    InvalidateRect(g.hwnd, nullptr, FALSE);
}

void onTimer() {
    bool changed = g.source->poll(g.state);
    if (!g.state.joints.empty() && g.state.selectedJoint >= 0 &&
        g.state.selectedJoint < static_cast<int>(g.state.joints.size()) && g.selected != g.state.selectedJoint) {
        g.selected = g.state.selectedJoint;
        changed = true;
    }
    if (!g.state.configPath.empty() && g.state.configPath != g.prefs.lastConfigPath) {
        g.prefs.lastConfigPath = g.state.configPath; // lembra para configurar com o jogo fechado
        g.prefs.save();
    }

    // Confirmacoes: o plugin devolve o seq do ultimo comando processado.
    const unsigned long long now = GetTickCount64();
    for (auto it = g.pending.begin(); it != g.pending.end();) {
        if (g.state.lastCommandSeq >= it->seq) {
            it = g.pending.erase(it);
            changed = true;
        } else if (now - it->sentAt > 4000) {
            g.localMessage = L"Sem resposta do plugin (o jogo está aberto e fora do menu?).";
            g.localMessageOk = false;
            it = g.pending.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    if (g.state.lastCommandSeq != g.shownSeq) {
        g.shownSeq = g.state.lastCommandSeq;
        g.localMessage.clear();
    }
    if (!g.state.joints.empty() && g.selected >= static_cast<int>(g.state.joints.size()))
        g.selected = static_cast<int>(g.state.joints.size()) - 1;
    if (changed) InvalidateRect(g.hwnd, nullptr, FALSE);
}

void updateScale(HWND hwnd) { g.scale = static_cast<float>(GetDpiForWindow(hwnd)) / 96.0f; }

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    // Com a janela de Configuracoes aberta a principal fica desabilitada: ignora entrada.
    const bool input = msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
    if (input && !IsWindowEnabled(hwnd)) return 0;
    switch (msg) {
    case WM_CREATE:
        g.hwnd = hwnd;
        updateScale(hwnd);
        SetTimer(hwnd, 1, 200, nullptr);
        return 0;
    case WM_TIMER:
        if (wp == 2) {
            KillTimer(hwnd, 2);
            returnToGame();
            return 0;
        }
        onTimer();
        return 0;
    case WM_DPICHANGED: {
        updateScale(hwnd);
        const RECT *r = reinterpret_cast<const RECT *>(lp);
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto *mmi = reinterpret_cast<MINMAXINFO *>(lp);
        mmi->ptMinTrackSize.x = static_cast<LONG>(S(720));
        mmi->ptMinTrackSize.y = static_cast<LONG>(S(580));
        return 0;
    }
    case WM_SIZE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        paint(mem, rc);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!g.tracking) {
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            g.tracking = true;
        }
        const int h = hitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (h != g.hover) {
            g.hover = h;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        SetCursor(LoadCursor(nullptr, h != kHitNone ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        g.tracking = false;
        g.hover = kHitNone;
        g.pressed = kHitNone;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) return TRUE; // cursor definido em WM_MOUSEMOVE
        break;
    case WM_LBUTTONDOWN:
        g.pressed = hitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        ReleaseCapture();
        const int h = hitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        const int p = g.pressed;
        g.pressed = kHitNone;
        if (h != kHitNone && h == p) onClick(h);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_SYSKEYDOWN:
        if (isAppHotkey(wp)) {
            returnToGame();
            return 0;
        }
        break;
    case WM_KEYDOWN: {
        const int n = static_cast<int>(g.state.joints.size());
        if (wp == VK_UP || wp == VK_LEFT) {
            if (n) selectJoint((g.selected + n - 1) % n, true);
        } else if (wp == VK_DOWN || wp == VK_RIGHT) {
            if (n) selectJoint((g.selected + 1) % n, true);
        } else if (wp == VK_RETURN || wp == VK_SPACE) {
            std::wstring why;
            if (n && !commandsBlocked(&why) && !jointPending(g.selected) &&
                g.state.joints[static_cast<size_t>(g.selected)].backend != L"nenhum")
                toggleJoint(g.selected);
        } else if (wp == VK_ESCAPE || isAppHotkey(wp)) {
            returnToGame();
        } else if (wp == 'T') {
            setTopmost(!g.topmost);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case tc::ipc::kMsgShowFromGame:
        showFromGame(reinterpret_cast<HWND>(wp));
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    // So uma janela: se ja houver outra, traz para frente.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\ETS2TrailerControlApp");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(tc::ipc::kAppWindowClass, nullptr)) {
            ShowWindow(other, SW_RESTORE);
            SetForegroundWindow(other);
        }
        return 0;
    }

    GdiplusStartupInput gdiIn;
    ULONG_PTR gdiToken = 0;
    GdiplusStartup(&gdiToken, &gdiIn, nullptr);

    const bool demo = cmdLine && wcsstr(cmdLine, L"--demo");
    // Aberto pelo plugin (atalho no jogo): "--from-game <hwnd do jogo>"
    if (const wchar_t *fg = cmdLine ? wcsstr(cmdLine, L"--from-game") : nullptr) {
        g.gameHwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(_wcstoui64(fg + 11, nullptr, 10)));
    }
    g.prefs.load();
    g.source = demo ? std::unique_ptr<Source>(std::make_unique<DemoSource>())
                    : std::unique_ptr<Source>(std::make_unique<PluginSource>());
    // "--scenario N" (so com --demo): abre direto numa composicao da demonstracao.
    if (demo) {
        if (const wchar_t *sc = wcsstr(cmdLine, L"--scenario")) {
            setScenario(static_cast<int>(wcstol(sc + 10 + (sc[10] == L'=' ? 1 : 0), nullptr, 10)));
        }
    }
    g.source->poll(g.state);

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = tc::ipc::kAppWindowClass;
    RegisterClassExW(&wc);

    const UINT dpi = GetDpiForSystem();
    const int w = MulDiv(860, static_cast<int>(dpi), 96), h = MulDiv(760, static_cast<int>(dpi), 96);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Trailer Control", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                CW_USEDEFAULT, w, h, nullptr, nullptr, inst, nullptr);
    if (!hwnd) return 1;

    // Barra de titulo escura, combinando com o cabecalho.
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    g.source.reset();
    GdiplusShutdown(gdiToken);
    if (mutex) CloseHandle(mutex);
    return static_cast<int>(m.wParam);
}

// Testes que rodam sem o jogo: protocolo, JSON e o modelo do app.
// Uso: ctest -C Release  (ou rodar tc_tests.exe direto)
#include "application/panel_model.h"
#include "command_inbox.h"
#include "domain/loose_trailers.h"
#include "hotkey_text.h"
#include "json.h"
#include "model.h"
#include "presentation/overlay/draw_watch.h"
#include "presentation/overlay/input_filter.h"
#include "presentation/overlay/install_plan.h"
#include "presentation/overlay/jump_decode.h"
#include "shared/hotkey_combo.h"
#include "shared/ini_edit.h"
#include "shared/ipc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
int g_failures = 0;
int g_checks = 0;

void check(bool cond, const char *what, int line) {
    ++g_checks;
    if (!cond) {
        ++g_failures;
        std::printf("FALHOU (linha %d): %s\n", line, what);
    }
}
#define CHECK(c) check((c), #c, __LINE__)

void testJson() {
    using tc::json::Value;
    Value v;
    const std::string doc = R"({"a": 1.5, "b": [true, false, null], "c": {"d": "x\"yç"}})";
    CHECK(tc::json::parse(doc, v));
    CHECK(v["a"].asNumber() == 1.5);
    CHECK(v["b"].size() == 3);
    CHECK(v["b"][0].asBool() == true);
    CHECK(v["b"][2].isNull());
    CHECK(v["c"]["d"].asString() == "x\"y\xC3\xA7");
    CHECK(v["nao_existe"]["nem_isso"].isNull());
    CHECK(!tc::json::parse("{\"a\": ", v));       // arquivo pela metade
    CHECK(!tc::json::parse("{\"a\": 1} lixo", v));
    CHECK(tc::json::parse("[]", v) && v.size() == 0);
}

void testCommands() {
    tc::ExternalCommand c;
    CHECK(tc::parseCommandLine("17 desengatar 2", c) && c.seq == 17 && c.action == "desengatar 2");
    CHECK(tc::parseCommandLine("18 desengatar_tudo", c) && c.action == "desengatar_tudo");
    CHECK(tc::parseCommandLine("1732540000000 engatar 0", c) && c.seq == 1732540000000LL);
    CHECK(!tc::parseCommandLine("", c));
    CHECK(!tc::parseCommandLine("abc desengatar 1", c));
    CHECK(!tc::parseCommandLine("5 Desengatar 1", c));  // so minusculas
    CHECK(!tc::parseCommandLine("5 desengatar -1", c)); // argumento so digitos
    CHECK(!tc::parseCommandLine("5 rm;rf 1", c));
}

const char *kStatus = R"JSON({
  "protocol": 1, "plugin_version": "0.2.0", "exe_version": "1.62.3.3",
  "timestamp_ms": TS, "paused": false, "speed_kmh": 0.40, "require_stopped": true, "max_speed_kmh": 3.00,
  "input_backend": true, "input_active": false, "memory_backend": true, "memory_status": "ativo (1.62.3.3)",
  "combination": "Rodotrem / Double com dolly", "chain_type": "double", "selected_joint": 1,
  "last_message": "ok", "last_ok": true,
  "last_command": {"seq": 42, "ok": false, "result": "engates a 3.10 m"},
  "units": [
    {"index": 0, "kind": "cavalo", "name": "Scania", "id": "", "body": "", "connected": true},
    {"index": 1, "kind": "carreta", "name": "Grain", "id": "x", "body": "", "connected": true},
    {"index": 2, "kind": "dolly", "name": "Dolly", "id": "y", "body": "", "connected": true}
  ],
  "joints": [
    {"index": 0, "front": 0, "rear": 1, "kind": "Quinta roda do cavalo", "coupled": true, "source": "telemetria", "backend": "entrada"},
    {"index": 1, "front": 1, "rear": 2, "kind": "Lanca do dolly", "coupled": false, "source": "memoria", "backend": "memoria"}
  ]
})JSON";

std::string statusWithTs(unsigned long long ts) {
    std::string s = kStatus;
    s.replace(s.find("TS"), 2, std::to_string(ts));
    return s;
}

void testStatus() {
    const unsigned long long now = tc::ipc::nowUnixMs();
    tc::json::Value v;
    CHECK(tc::json::parse(statusWithTs(now - 500), v));
    tc::app::GameState s;
    CHECK(tc::app::stateFromJson(v, now, s));
    CHECK(s.connected);
    CHECK(!s.paused);
    CHECK(s.memoryReady);
    CHECK(s.units.size() == 3);
    CHECK(s.joints.size() == 2);
    CHECK(s.joints[1].fromMemory && !s.joints[1].coupled);
    CHECK(s.lastCommandSeq == 42 && !s.lastCommandOk);
    CHECK(s.exeVersion == L"1.62.3.3");

    CHECK(tc::json::parse(statusWithTs(now - 10000), v));
    CHECK(tc::app::stateFromJson(v, now, s));
    CHECK(!s.connected); // batimento velho = jogo fechado

    CHECK(tc::app::heartbeatFresh(now + 500, now));    // relogio adiantado
    CHECK(!tc::app::heartbeatFresh(now + 60000, now)); // absurdo
    CHECK(!tc::app::heartbeatFresh(0, now));
}

void testIniEdit() {
    const std::string src = "; topo\r\n[geral]\r\nexigir_parado = 1\r\nvelocidade_max_kmh = 3   ; comentario\r\n\r\n"
                            "[atalhos]\r\nabrir_tela = CTRL+MINUS\r\n";
    const std::string out = tc::ini::apply(src, {{"geral", "velocidade_max_kmh", "5"},
                                                  {"geral", "nova", "x;y"},
                                                  {"memoria", "habilitado", "0"},
                                                  {"ATALHOS", "abrir_tela", "CTRL+F9"}});
    CHECK(tc::ini::get(out, "geral", "velocidade_max_kmh") == "5");
    CHECK(out.find("; comentario") != std::string::npos); // comentario preservado
    CHECK(out.find("; topo") == 0);
    CHECK(tc::ini::get(out, "geral", "nova") == "xy");      // ';' removido
    CHECK(tc::ini::get(out, "memoria", "habilitado") == "0"); // secao nova
    CHECK(tc::ini::get(out, "atalhos", "abrir_tela") == "CTRL+F9");
    CHECK(tc::ini::get(out, "geral", "exigir_parado") == "1");
    CHECK(out.find("\r\n") != std::string::npos && out.find("\n\n") == std::string::npos); // mantem CRLF
    // a chave nova fica dentro de [geral], antes de [atalhos]
    CHECK(out.find("nova = xy") < out.find("[atalhos]"));
}

void testHotkeyText() {
    using namespace tc::app;
    CHECK(makeCombo(true, false, false, VK_OEM_MINUS) == "CTRL+MINUS");
    CHECK(makeCombo(true, false, false, VK_SUBTRACT) == "CTRL+MINUS"); // "-" do numerico
    CHECK(makeCombo(true, true, false, VK_F9) == "CTRL+SHIFT+F9");
    CHECK(makeCombo(false, false, true, 'T') == "ALT+T");
    CHECK(makeCombo(true, false, false, VK_SHIFT).empty()); // so modificador
    CHECK(makeCombo(true, false, false, VK_VOLUME_UP).empty()); // nao suportada
    CHECK(prettyCombo("CTRL+MINUS") == L"Ctrl + -");
    CHECK(prettyCombo("alt+numpad3") == L"Alt + Num 3");
    CHECK(prettyCombo("CTRL+SHIFT+F9") == L"Ctrl + Shift + F9");
}

void testDemo() {
    tc::app::DemoSource demo;
    tc::app::GameState s;
    CHECK(demo.poll(s));
    CHECK(s.joints.size() == 3 && s.joints[1].coupled);
    const long long seq = demo.send("desengatar 1");
    Sleep(450);
    CHECK(demo.poll(s));
    CHECK(!s.joints[1].coupled);
    CHECK(s.lastCommandSeq == seq && s.lastCommandOk);
    demo.send("desengatar 1"); // ja solta
    Sleep(450);
    CHECK(demo.poll(s));
    CHECK(!s.lastCommandOk);
}

void testDemoScenarios() {
    tc::app::DemoSource demo;
    tc::app::GameState s;
    CHECK(demo.scenarioCount() >= 2);
    for (int i = 0; i < demo.scenarioCount(); ++i) {
        demo.setScenario(i);
        CHECK(demo.scenario() == i);
        CHECK(demo.poll(s));
        CHECK(!s.units.empty() && s.units[0].kind == L"cavalo");
        CHECK(s.joints.size() + 1 == s.units.size()); // uma articulacao entre cada par de unidades
        CHECK(!demo.scenarioLabel(i).empty());
    }
    demo.setScenario(99); // fora da faixa: ignorado
    CHECK(demo.scenario() == demo.scenarioCount() - 1);
}
void testHotkeyCombo() {
    tc::hotkey::Combo c;
    CHECK(tc::hotkey::parse(tc::hotkey::kDefaultCombo, c) && c.ctrl && !c.shift && !c.alt && c.vk == 'A');
    CHECK(tc::hotkey::parse(" ctrl + shift + f9 ", c) && c.ctrl && c.shift && c.vk == VK_F9);
    CHECK(tc::hotkey::parse("CTRL+MINUS", c) && c.vk == VK_OEM_MINUS);
    CHECK(tc::hotkey::parse("ALT+NUMPAD3", c) && c.alt && !c.ctrl && c.vk == VK_NUMPAD3);
    CHECK(!tc::hotkey::parse("", c));
    CHECK(!tc::hotkey::parse("CTRL", c));
    CHECK(!tc::hotkey::parse("CTRL+BANANA", c) && c.vk == VK_NUMPAD3); // 'c' fica como estava
}

struct KeyEvent {
    std::uint32_t offset, value, extra[3];
};
constexpr std::uint8_t kA = 0x1E, kB = 0x30, kEsc = 0x01;

std::vector<std::pair<int, int>> filtered(tc::input::KeyGuard &guard,
                                          std::initializer_list<std::pair<int, bool>> keys,
                                          tc::input::Modifiers now = {}, bool consume = true) {
    std::vector<KeyEvent> events;
    for (const auto &k : keys)
        events.push_back({static_cast<std::uint32_t>(k.first), k.second ? 0x80u : 0u, {}});
    const std::size_t n = guard.filterEvents(events.data(), sizeof(KeyEvent), events.size(), now, consume);
    std::vector<std::pair<int, int>> out;
    for (std::size_t i = 0; i < n; ++i)
        out.push_back({static_cast<int>(events[i].offset), events[i].value ? 1 : 0});
    return out;
}

tc::input::KeyGuard ctrlAGuard() {
    tc::input::KeyGuard guard;
    guard.setCombo({kA, 0, true, false, false});
    return guard;
}

void testKeyGuardEvents() {
    using Out = std::vector<std::pair<int, int>>;
    const int ctrl = tc::input::kKeyLeftCtrl, shift = tc::input::kKeyLeftShift;
    tc::input::Modifiers ctrlHeld{};
    ctrlHeld[0] = true;
    auto guard = ctrlAGuard();
    // A sozinho (e outras teclas) continuam do jogo
    CHECK((filtered(guard, {{kA, true}, {kA, false}, {kB, true}}) == Out{{kA, 1}, {kA, 0}, {kB, 1}}));
    // Ctrl + A na mesma leitura: so o aperto do A some; os "soltou" passam
    CHECK((filtered(guard, {{ctrl, true}, {kA, true}, {kA, false}, {ctrl, false}}) ==
           Out{{ctrl, 1}, {kA, 0}, {ctrl, 0}}));
    // Ctrl apertado numa leitura anterior
    CHECK((filtered(guard, {{kA, true}}, ctrlHeld).empty()));
    // Ctrl solto depois do A, ja fora do teclado na hora da leitura
    CHECK((filtered(guard, {{kA, true}, {ctrl, false}}) == Out{{ctrl, 0}}));
    // Ctrl apertado depois do A: era o A sozinho
    CHECK((filtered(guard, {{kA, true}, {ctrl, true}}, ctrlHeld) == Out{{kA, 1}, {ctrl, 1}}));
    // Ctrl + Shift + A nao e o atalho
    CHECK((filtered(guard, {{ctrl, true}, {shift, true}, {kA, true}}).size() == 3));
    // Atalho sem Ctrl/Alt nao esconde a tecla
    tc::input::KeyGuard bare;
    bare.setCombo({kA, 0, false, false, false});
    CHECK(filtered(bare, {{kA, true}}).size() == 1);
    // Esc que fechou o painel: so volta a valer depois de solto
    guard.hold(kEsc);
    CHECK(filtered(guard, {{kEsc, true}}, {}, false).empty()); // espiada (PEEK) nao muda nada
    CHECK(filtered(guard, {{kEsc, true}}).empty());
    CHECK((filtered(guard, {{kEsc, false}}) == Out{{kEsc, 0}}));
    CHECK(filtered(guard, {{kEsc, true}}).size() == 1);
}

void testKeyGuardState() {
    auto guard = ctrlAGuard();
    unsigned char keys[256] = {};
    auto read = [&](bool ctrl, bool a) {
        std::fill(std::begin(keys), std::end(keys), static_cast<unsigned char>(0));
        if (ctrl) keys[tc::input::kKeyRightCtrl] = 0x80;
        if (a) keys[kA] = 0x80;
        guard.filterState(keys);
        return keys[kA] != 0;
    };
    CHECK(read(false, true)); // A sozinho passa
    CHECK(!read(false, false));
    CHECK(!read(true, true));                   // Ctrl + A escondido
    CHECK(keys[tc::input::kKeyRightCtrl] != 0); // o Ctrl passa
    CHECK(!read(false, true));                  // soltou o Ctrl antes do A: continua escondido
    CHECK(!read(false, false));
    CHECK(read(false, true)); // depois de soltar, o A volta a valer
}

void testMouseFilter() {
    KeyEvent events[] = {{0, 5, {}}, {12, 0x80, {}}, {12, 0, {}}};
    CHECK(tc::input::keepReleases(events, sizeof(KeyEvent), 3, true) == 1 && events[0].offset == 12);
}

void testExtendedKeys() {
    // O Windows devolve setas e o bloco Insert..PgDn sem o E0 (codigo do teclado numerico).
    CHECK(tc::input::dikCode(0x25, 0x4B) == 0xCB);   // seta esquerda, e nao o 4 do numerico
    CHECK(tc::input::dikCode(0x26, 0x48) == 0xC8);   // seta para cima
    CHECK(tc::input::dikCode(0x24, 0x47) == 0xC7);   // Home
    CHECK(tc::input::dikCode(0x23, 0x4F) == 0xCF);   // End
    CHECK(tc::input::dikCode(0x21, 0x49) == 0xC9);   // PgUp
    CHECK(tc::input::dikCode(0x22, 0x51) == 0xD1);   // PgDn
    CHECK(tc::input::dikCode(0x2D, 0x52) == 0xD2);   // Insert
    CHECK(tc::input::dikCode(0x2E, 0x53) == 0xD3);   // Delete
    CHECK(tc::input::dikCode(0x2E, 0xE053) == 0xD3); // ja com o prefixo
    CHECK(tc::input::dikCode(0x64, 0x4B) == 0x4B);   // o 4 do numerico continua sem E0
    CHECK(tc::input::dikCode('A', 0x1E) == 0x1E);
    CHECK(tc::input::dikCode(0x25, 0) == 0);

    // Ctrl + seta esquerda some da leitura; o 4 do numerico continua passando.
    tc::input::KeyGuard guard;
    tc::input::GuardedCombo combo;
    combo.key = tc::input::dikCode(0x25, 0x4B);
    combo.ctrl = true;
    guard.setCombo(combo);
    unsigned char keys[256] = {};
    keys[tc::input::kKeyLeftCtrl] = keys[0xCB] = keys[0x4B] = 0x80;
    guard.filterState(keys);
    CHECK(keys[0xCB] == 0 && keys[0x4B] == 0x80);
}

void testDrawWatch() {
    using tc::draw::Swap;
    CHECK(!tc::draw::recent(0, 100));
    CHECK(tc::draw::recent(1000, 1000 + tc::draw::kFreshMs - 1));
    CHECK(!tc::draw::recent(1000, 1000 + tc::draw::kFreshMs)); // parou de desenhar: solta a entrada

    tc::draw::Candidate c;
    CHECK(tc::draw::choose(c) == Swap::Ignore); // nada iniciado e nao e a janela do jogo
    c.gameWindow = true;
    CHECK(tc::draw::choose(c) == Swap::Start);
    c.ready = c.sameSwap = c.sameDevice = c.sameWindow = c.currentAlive = true;
    CHECK(tc::draw::choose(c) == Swap::Keep);
    c.sameSwap = false;
    CHECK(tc::draw::choose(c) == Swap::Ignore); // a atual ainda vive
    c.currentAlive = false;
    CHECK(tc::draw::choose(c) == Swap::Adopt);
    c.sameDevice = false;
    CHECK(tc::draw::choose(c) == Swap::Restart);
    c.gameWindow = false;
    CHECK(tc::draw::choose(c) == Swap::Ignore);
    c.gameWindow = c.sameSwap = c.currentAlive = true; // endereco reaproveitado em outro dispositivo
    CHECK(tc::draw::choose(c) == Swap::Restart);
}

void testSaveNeedsIni() {
    tc::PanelSnapshot state; // antes de o plugin publicar o .ini: so padroes
    tc::SettingsDraft draft;
    draft.sync(state.settings, 0);
    draft.edit({false, 5.0, 2.0});
    CHECK(!tc::canSaveSettings(state, draft));
    state.settingsLoaded = true;
    CHECK(tc::canSaveSettings(state, draft));
    draft.discard();
    CHECK(!tc::canSaveSettings(state, draft));
}

void testInstallPlan() {
    const tc::hookplan::Delays d; // 14 s desde o plugin, 10 s de jogo
    // No menu, sem pedido: nunca instala.
    CHECK(!tc::hookplan::due(d, 1000, 0, false, 600000));
    // Jogando: so depois de o jogo rodar um pouco.
    CHECK(!tc::hookplan::due(d, 1000, 60000, false, 69999));
    CHECK(tc::hookplan::due(d, 1000, 60000, false, 70000));
    // Atalho no menu principal: na hora, mas nunca antes do minimo (Trailer Sounds instala aos 10 s).
    CHECK(!tc::hookplan::due(d, 1000, 0, true, 14999));
    CHECK(tc::hookplan::due(d, 1000, 0, true, 15000));
}

void testJumpDecode() {
    using Kind = tc::hookplan::Jump::Kind;
    const unsigned char rel32[] = {0xE9, 0x10, 0x00, 0x00, 0x00};
    auto jump = tc::hookplan::decodeJump(rel32, sizeof(rel32), 0x1000);
    CHECK(jump.kind == Kind::Direct && jump.address == 0x1015);
    const unsigned char back[] = {0xE9, 0xFB, 0xFF, 0xFF, 0xFF}; // para si mesmo
    CHECK(tc::hookplan::decodeJump(back, sizeof(back), 0x1000).address == 0x1000);
    const unsigned char rip[] = {0xFF, 0x25, 0x00, 0x00, 0x00, 0x00}; // o "relay" do MinHook
    jump = tc::hookplan::decodeJump(rip, sizeof(rip), 0x2000);
    CHECK(jump.kind == Kind::Indirect && jump.address == 0x2006);
    const unsigned char rax[] = {0x48, 0xB8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0xFF, 0xE0};
    CHECK(tc::hookplan::decodeJump(rax, sizeof(rax), 0).address == 0x1122334455667788ULL);
    const unsigned char prologue[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x55};
    CHECK(tc::hookplan::decodeJump(prologue, sizeof(prologue), 0x1000).kind == Kind::None);
    CHECK(tc::hookplan::decodeJump(rel32, 2, 0x1000).kind == Kind::None);
}

void testPanelKeys() {
    using Row = tc::SettingRow;
    const tc::PanelSettings applied{true, 3.0, 1.5};
    CHECK(!tc::adjustSetting(applied, Row::RequireStopped, -1).requireStopped);
    CHECK(tc::adjustSetting(applied, Row::RequireStopped, 1).requireStopped);
    CHECK(tc::adjustSetting(applied, Row::MaxSpeed, 1).maxSpeedKmh == 3.5);
    CHECK(tc::adjustSetting(applied, Row::MaxSpeed, -10).maxSpeedKmh == 0.0);
    CHECK(std::fabs(tc::adjustSetting(applied, Row::AttachDistance, -1).maxAttachDistanceM - 1.4) < 1e-9);
    CHECK(tc::adjustSetting(applied, Row::AttachDistance, 100).maxAttachDistanceM == 5.0);
    // Valor do .ini acima do controle: a seta para a direita nao o derruba para o maximo da tela.
    CHECK(tc::adjustSetting({true, 20.0, 1.5}, Row::MaxSpeed, 1).maxSpeedKmh == 20.0);
    CHECK(tc::adjustSetting(applied, Row::MaxSpeed, 0) == applied);
    CHECK(tc::sliderValue(Row::MaxSpeed, 0.5) == 5.0 && tc::sliderValue(Row::MaxSpeed, 2.0) == 10.0);
    CHECK(tc::sliderValue(Row::AttachDistance, -1.0) == 0.0);
    CHECK(tc::stepSelection(0, -1, 3) == 0 && tc::stepSelection(0, 1, 3) == 1);
    CHECK(tc::stepSelection(2, 1, 3) == 2 && tc::stepSelection(7, 0, 3) == 2);
    CHECK(tc::stepSelection(5, 1, 0) == 0);
}

void testPanelModel() {
    CHECK(tc::isInGameMode("game") && tc::isInGameMode("") && tc::isInGameMode("qualquer"));
    CHECK(!tc::isInGameMode("external") && !tc::isInGameMode(" External "));

    tc::PanelSnapshot state;
    state.inputReady = true;
    CHECK(!tc::jointRows(state)[0].available); // controle nao associado: sem botao no cavalo
    state.inputActive = true;
    auto rows = tc::jointRows(state); // sem reboque: oferece engatar no cavalo
    CHECK(rows.size() == 1 && rows[0].action == "engatar 0" && rows[0].available);

    tc::Joint truck, dolly;
    truck.coupled = true;
    dolly.index = dolly.front = 1;
    dolly.rear = 2;
    dolly.kind = tc::JointKind::DollyDrawbar;
    state.combination.joints = {truck, dolly};
    state.selectedJoint = 1;
    rows = tc::jointRows(state);
    CHECK(rows.size() == 2 && rows[0].action == "desengatar 0" && rows[1].action == "engatar 1");
    CHECK(!rows[0].selected && rows[1].selected);
    CHECK(rows[0].available && !rows[1].available); // interna sem backend de memoria
    state.memoryReady = true;
    CHECK(tc::jointRows(state)[1].available);

    const tc::PanelSettings limited = tc::clampSettings({true, -1.0, 99.0});
    CHECK(limited.maxSpeedKmh == 0.0 && limited.maxAttachDistanceM == tc::kMaxAttachLimitM);
    CHECK(tc::formatSetting(3.0) == "3" && tc::formatSetting(1.5) == "1.5");
}

void testSettingsDraft() {
    const tc::PanelSettings applied{true, 3.0, 1.5};
    const tc::PanelSettings edited{false, 5.0, 2.0};
    tc::SettingsDraft draft;
    draft.sync(applied, 0);
    CHECK(draft.value() == applied && !draft.dirty());
    draft.edit(edited);
    draft.sync(applied, 10); // editado: o plugin nao sobrescreve
    CHECK(draft.value() == edited && draft.dirty());
    CHECK(draft.save(100) == edited && !draft.dirty());
    draft.sync(applied, 200); // ainda nao recarregou o .ini
    CHECK(draft.value() == edited);
    draft.sync(edited, 300);
    CHECK(draft.value() == edited);
    draft.sync(applied, 400); // mudou por fora depois: vale o do plugin
    CHECK(draft.value() == applied);
    draft.edit(edited);
    draft.save(1000);
    draft.sync(applied, 1000 + 5000); // nunca confirmou: volta ao que vale
    CHECK(draft.value() == applied);
}

void testLooseTrailers() {
    tc::LooseTrailers loose;
    loose.add(0x100);
    loose.add(0x100); // repetido nao ocupa outra vaga
    loose.add(0x200);
    loose.add(0);
    CHECK(loose.contains(0x100) && loose.contains(0x200) && !loose.contains(0));
    loose.remove(0x100);
    CHECK(!loose.contains(0x100) && loose.contains(0x200));

    // fora do teleporte, mover o reboque nao libera o religamento
    loose.add(0x100);
    loose.onMove(0x100);
    CHECK(loose.contains(0x100));
    CHECK(loose.takeReleased().empty());

    // teleporte: o que o jogo move pode ser religado; o que ele deixa continua solto
    loose.add(0x300);
    loose.beginTeleport();
    loose.onMove(0x100);
    loose.onMove(0x100); // o jogo move antes e depois do caminhao
    loose.onMove(0x300);
    loose.onMove(0x999); // engatado o tempo todo: nao entra em lista nenhuma
    CHECK(!loose.contains(0x100) && !loose.contains(0x300) && loose.contains(0x200));
    loose.endTeleport([](std::uintptr_t trailer) { return trailer == 0x100; });
    CHECK(!loose.contains(0x100)); // engatou
    CHECK(loose.contains(0x300));  // foi movido mas nao engatou: volta a ser solto
    const auto released = loose.takeReleased();
    CHECK(released.size() == 2);
    CHECK(std::count(released.begin(), released.end(), 0x100) == 1);
    CHECK(std::count(released.begin(), released.end(), 0x300) == 1);
    CHECK(loose.takeReleased().empty());
    loose.onMove(0x200); // o teleporte ja acabou
    CHECK(loose.contains(0x200));

    // so a thread do teleporte libera
    loose.beginTeleport();
    std::thread other([&loose] { loose.onMove(0x200); });
    other.join();
    CHECK(loose.contains(0x200));

    // reboque destruido sai de tudo
    loose.onMove(0x200);
    loose.forget(0x200);
    loose.forget(0x300);
    loose.endTeleport([](std::uintptr_t) { return false; });
    CHECK(!loose.contains(0x200) && !loose.contains(0x300));
    CHECK(loose.takeReleased().empty());

    // mais reboques do que o jogo aceita: os excedentes sao ignorados
    tc::LooseTrailers full;
    for (std::uintptr_t t = 1; t <= tc::kMaxTrailers + 1; ++t)
        full.add(t);
    CHECK(full.contains(tc::kMaxTrailers));
    CHECK(!full.contains(tc::kMaxTrailers + 1));
}

} // namespace

int main() {
    testJson();
    testCommands();
    testStatus();
    testIniEdit();
    testHotkeyText();
    testDemo();
    testDemoScenarios();
    testHotkeyCombo();
    testKeyGuardEvents();
    testKeyGuardState();
    testMouseFilter();
    testExtendedKeys();
    testDrawWatch();
    testInstallPlan();
    testJumpDecode();
    testPanelKeys();
    testPanelModel();
    testSaveNeedsIni();
    testSettingsDraft();
    testLooseTrailers();
    std::printf("%d verificacoes, %d falha(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

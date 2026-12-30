// "Jogo falso": carrega trailer_control.dll e faz o papel do ETS2 pelo SCS SDK, para testar
// o plugin + app sem o jogo. Simula um rodotrem (cavalo + carreta + dolly + carreta) parado,
// com o dispositivo de entrada ativo; quando o plugin "aperta" o botao de engate, o falso
// jogo solta/engata o conjunto do cavalo como o jogo de verdade faria.
//
// Uso: fake_game.exe <caminho\trailer_control.dll> [segundos=30]
//
// O backend de memoria fica desligado aqui (este exe nao e o eurotrucks2.exe), entao as
// articulacoes internas aparecem como "indisponiveis" - isso so da para testar no jogo.

#include <windows.h>

#include <scssdk_input.h>
#include <scssdk_telemetry.h>
#include <eurotrucks2/scssdk_eut2.h>
#include <eurotrucks2/scssdk_telemetry_eut2.h>

#include "json.h"
#include "overlay_selftest.h"
#include "shared/ini_edit.h"
#include "shared/ipc.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace {

struct ChannelSub {
    scs_telemetry_channel_callback_t cb;
    scs_context_t ctx;
};

std::map<scs_event_t, std::pair<scs_telemetry_event_callback_t, scs_context_t>> g_events;
std::map<std::string, ChannelSub> g_channels;
const scs_input_device_t *g_device = nullptr;
bool g_trailerCoupled = true;
std::mutex g_logMutex; // o painel loga das threads dele
std::string g_log;

SCSAPI_VOID logCb(const scs_log_type_t type, const scs_string_t msg) {
    const char *t = type == SCS_LOG_TYPE_error ? "ERRO " : type == SCS_LOG_TYPE_warning ? "AVISO" : "info ";
    std::printf("[jogo] %s %s\n", t, msg);
    std::lock_guard<std::mutex> lock(g_logMutex);
    g_log += msg;
    g_log += '\n';
}

bool logged(const char *needle) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_log.find(needle) != std::string::npos;
}

void clearLog() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    g_log.clear();
}

int expect(bool ok, const char *what) {
    std::printf("[teste] %-14s -> %s\n", what, ok ? "OK" : "FALHOU");
    return ok ? 0 : 1;
}

SCSAPI_RESULT regEvent(const scs_event_t e, const scs_telemetry_event_callback_t cb, const scs_context_t ctx) {
    g_events[e] = {cb, ctx};
    return SCS_RESULT_ok;
}
SCSAPI_RESULT unregEvent(const scs_event_t e) {
    g_events.erase(e);
    return SCS_RESULT_ok;
}
SCSAPI_RESULT regChannel(const scs_string_t name, const scs_u32_t, const scs_value_type_t, const scs_u32_t,
                         const scs_telemetry_channel_callback_t cb, const scs_context_t ctx) {
    g_channels[name] = {cb, ctx};
    return SCS_RESULT_ok;
}
SCSAPI_RESULT unregChannel(const scs_string_t name, const scs_u32_t, const scs_value_type_t) {
    g_channels.erase(name);
    return SCS_RESULT_ok;
}
SCSAPI_RESULT regDevice(const scs_input_device_t *const dev) {
    g_device = dev;
    std::printf("[jogo] dispositivo de entrada registrado: %s (%u entrada[s])\n", dev->display_name,
                dev->input_count);
    return SCS_RESULT_ok;
}

void fireEvent(scs_event_t e, const void *info) {
    const auto it = g_events.find(e);
    if (it != g_events.end()) it->second.first(e, info, it->second.second);
}

void fireChannel(const std::string &name, const scs_value_t &v) {
    const auto it = g_channels.find(name);
    if (it != g_channels.end()) it->second.cb(name.c_str(), SCS_U32_NIL, &v, it->second.ctx);
}

scs_named_value_t strAttr(const char *name, const char *value) {
    scs_named_value_t a{};
    a.name = name;
    a.index = SCS_U32_NIL;
    a.value.type = SCS_VALUE_TYPE_string;
    a.value.value_string.value = value;
    return a;
}

void sendTrailerConfig(int idx, const char *id, const char *name, float hookZ) {
    static std::vector<std::string> ids;
    char cfgId[32];
    std::snprintf(cfgId, sizeof(cfgId), "trailer.%d", idx);
    ids.emplace_back(cfgId);
    std::vector<scs_named_value_t> attrs = {strAttr("id", id), strAttr("name", name),
                                            strAttr("chain.type", "double"), strAttr("brand", "SCS")};
    scs_named_value_t hook{};
    hook.name = SCS_TELEMETRY_CONFIG_ATTRIBUTE_hook_position;
    hook.index = SCS_U32_NIL;
    hook.value.type = SCS_VALUE_TYPE_fvector;
    hook.value.value_fvector = {0.f, 1.2f, hookZ};
    attrs.push_back(hook);
    attrs.push_back(scs_named_value_t{}); // terminador
    scs_telemetry_configuration_t cfg{};
    cfg.id = ids.back().c_str();
    cfg.attributes = attrs.data();
    fireEvent(SCS_TELEMETRY_EVENT_configuration, &cfg);
}

void setCoupled(bool coupled) {
    g_trailerCoupled = coupled;
    scs_value_t v{};
    v.type = SCS_VALUE_TYPE_bool;
    v.value_bool.value = coupled ? 1 : 0;
    for (int i = 0; i < 3; ++i) fireChannel("trailer." + std::to_string(i) + ".connected", v);
    std::printf("[jogo] conjunto %s\n", coupled ? "ENGATADO no cavalo" : "SOLTO do cavalo");
}

// Le os eventos do dispositivo como o jogo faz a cada frame.
void pumpInput(bool &held) {
    if (!g_device) return;
    scs_u32_t flags = SCS_INPUT_EVENT_CALLBACK_FLAG_first_in_frame;
    for (int guard = 0; guard < 8; ++guard) {
        scs_input_event_t ev{};
        if (g_device->input_event_callback(&ev, flags, g_device->callback_context) != SCS_RESULT_ok) break;
        flags = 0;
        const bool down = ev.value_bool.value != 0;
        if (down && !held) std::printf("[jogo] botao 'engatar/desengatar' pressionado\n");
        if (!down && held) setCoupled(!g_trailerCoupled); // o jogo age ao soltar o botao
        held = down;
    }
}

// ---- autoteste: manda comandos como o app faria e confere o status.json ----
struct Step {
    const char *cmd;
    bool expectOk;
    int joint;          // articulacao a conferir (-1 = nenhuma)
    bool expectCoupled;
    int joint2 = -1;    // segunda articulacao a conferir depois do efeito
    bool expectCoupled2 = false;
};

std::wstring widen(const std::string &utf8) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? static_cast<size_t>(n - 1) : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &w[0], n);
    return w;
}

bool readStatus(tc::json::Value &v) {
    std::string text;
    return tc::ipc::readAll(tc::ipc::statusPath(), text) && tc::json::parse(text, v);
}

void frame(bool &held) {
    scs_telemetry_frame_start_t fs{};
    fireEvent(SCS_TELEMETRY_EVENT_frame_start, &fs);
    pumpInput(held);
    fireEvent(SCS_TELEMETRY_EVENT_frame_end, nullptr);
    Sleep(16);
}

int selfTest(bool &held) {
    const Step steps[] = {
        {"selecionar 2", true, -1, false},
        {"desengatar 0", true, 0, false},  // cavalo solta o conjunto (via entrada)
        {"desengatar 0", false, 0, false}, // ja solto
        {"engatar 0", true, 0, true},
        {"desengatar 1", false, 1, true},  // interna: memoria indisponivel aqui
        {"desengatar 9", false, -1, false}, // nao existe
        {"voar 1", false, -1, false},       // acao desconhecida
        {"diagnostico", true, -1, false},   // so leitura; aqui nao ha tabela para o exe
        {"desengatar 0", true, 0, false, 1, true}, // conjunto solto: dolly continua preso na carreta
        {"engatar 0", true, 0, true},
    };
    int failures = 0;
    long long seq = static_cast<long long>(tc::ipc::nowUnixMs());
    for (const Step &s : steps) {
        ++seq;
        tc::ipc::writeAtomic(tc::ipc::commandPath(), std::to_string(seq) + " " + s.cmd + "\n");
        bool done = false;
        tc::json::Value v;
        for (int f = 0; f < 120 && !done; ++f) { // ate 2 s
            frame(held);
            if (!readStatus(v) || v["last_command"]["seq"].asInt() != seq) continue;
            // espera o efeito no jogo (o botao virtual leva alguns frames)
            if (s.joint >= 0 && s.expectOk && v["joints"][static_cast<size_t>(s.joint)]["coupled"].asBool() != s.expectCoupled)
                continue;
            done = true;
        }
        const bool ok = v["last_command"]["ok"].asBool();
        bool pass = done && ok == s.expectOk;
        if (pass && s.joint >= 0) pass = v["joints"][static_cast<size_t>(s.joint)]["coupled"].asBool() == s.expectCoupled;
        if (pass && s.joint2 >= 0) pass = v["joints"][static_cast<size_t>(s.joint2)]["coupled"].asBool() == s.expectCoupled2;
        std::printf("[teste] %-14s -> %s  (%s)\n", s.cmd, pass ? "OK" : "FALHOU",
                    v["last_command"]["result"].asString().c_str());
        if (!pass) ++failures;
    }
    // Jogo pausado (ex.: a tela do app na frente): o comando fica na fila e roda ao despausar.
    {
        fireEvent(SCS_TELEMETRY_EVENT_paused, nullptr);
        ++seq;
        tc::ipc::writeAtomic(tc::ipc::commandPath(), std::to_string(seq) + " desengatar 0\n");
        tc::json::Value v;
        bool queued = false, executed = false;
        for (int f = 0; f < 60 && !queued; ++f) {
            frame(held);
            queued = readStatus(v) && v["last_command"]["seq"].asInt() == seq &&
                     v["queued_commands"].asInt() == 1 && v["joints"][0]["coupled"].asBool();
        }
        fireEvent(SCS_TELEMETRY_EVENT_started, nullptr);
        for (int f = 0; f < 120 && !executed; ++f) {
            frame(held);
            executed = readStatus(v) && v["queued_commands"].asInt() == 0 && !v["joints"][0]["coupled"].asBool();
        }
        const bool pass = queued && executed;
        std::printf("[teste] %-14s -> %s  (%s)\n", "fila pausado", pass ? "OK" : "FALHOU",
                    v["last_message"].asString().c_str());
        if (!pass) ++failures;
    }
    // Recarregar configuracao (a tela de configuracoes salva o .ini e manda isto).
    {
        ++seq;
        tc::ipc::writeAtomic(tc::ipc::commandPath(), std::to_string(seq) + " recarregar\n");
        tc::json::Value v;
        bool ok = false;
        for (int f = 0; f < 60 && !ok; ++f) {
            frame(held);
            ok = readStatus(v) && v["last_command"]["seq"].asInt() == seq &&
                 v["last_command"]["ok"].asBool() && v["app_hotkey"].asString() == "CTRL+A" &&
                 !v["config_path"].asString().empty();
        }
        std::printf("[teste] %-14s -> %s  (%s)\n", "recarregar", ok ? "OK" : "FALHOU",
                    v["last_command"]["result"].asString().c_str());
        if (!ok) ++failures;
    }
    // Editar o .ini (a mao ou pela tela) vale sozinho, sem comando: o plugin vigia o arquivo.
    {
        tc::json::Value v;
        std::string original;
        const bool read = readStatus(v) && tc::ipc::readAll(widen(v["config_path"].asString()), original);
        const std::wstring path = widen(v["config_path"].asString());
        auto waitHotkey = [&](const char *combo) {
            for (int f = 0; f < 400; ++f) { // ~6 s: o plugin checa o arquivo a cada 1 s
                frame(held);
                if (readStatus(v) && v["app_hotkey"].asString() == combo) return true;
            }
            return false;
        };
        bool ok = read && tc::ipc::writeAtomic(path, tc::ini::apply(original, {{"atalhos", "abrir_tela", "CTRL+F9"}})) &&
                  waitHotkey("CTRL+F9");
        // Devolve o .ini como estava (e confere que o plugin acompanha)
        ok = tc::ipc::writeAtomic(path, original) && waitHotkey("CTRL+A") && ok;
        std::printf("[teste] %-14s -> %s\n", "ini vigiado", ok ? "OK" : "FALHOU");
        if (!ok) ++failures;
    }
    // seq menor que o anterior (relogio do PC voltou / outro app) ainda e executado;
    // o mesmo seq repetido (reenvio) nao.
    {
        const long long older = seq - 100000;
        tc::ipc::writeAtomic(tc::ipc::commandPath(), std::to_string(older) + " selecionar 1\n");
        tc::json::Value v;
        bool ok = false;
        for (int f = 0; f < 60 && !ok; ++f) {
            frame(held);
            ok = readStatus(v) && v["last_command"]["seq"].asInt() == older && v["selected_joint"].asInt() == 1;
        }
        tc::ipc::writeAtomic(tc::ipc::commandPath(), std::to_string(older) + " selecionar 2\n");
        for (int f = 0; f < 20; ++f) frame(held);
        const bool dupIgnored = readStatus(v) && v["selected_joint"].asInt() == 1;
        std::printf("[teste] %-14s -> %s\n", "seq fora ordem", ok && dupIgnored ? "OK" : "FALHOU");
        if (!(ok && dupIgnored)) ++failures;
    }
    // Multiplayer: Convoy liberado, TruckersMP bloqueado.
    {
        auto setOffset = [](int minutes) {
            scs_value_t v{};
            v.type = SCS_VALUE_TYPE_s32;
            v.value_s32.value = minutes;
            fireChannel(SCS_TELEMETRY_CHANNEL_multiplayer_time_offset, v);
        };
        auto waitStatus = [&](const char *needle, bool present) {
            tc::json::Value v;
            for (int f = 0; f < 240; ++f) { // ate 4 s (checagem a cada 2 s)
                frame(held);
                if (!readStatus(v)) continue;
                const bool has = v["memory_status"].asString().find(needle) != std::string::npos;
                if (has == present) return true;
            }
            return false;
        };
        // Convoy liberado (permitir_convoy = 1, o padrao): o backend NAO pode desligar.
        setOffset(37);
        bool convoyStayedOn = true;
        tc::json::Value v;
        for (int f = 0; f < 180; ++f) { // 3 s: passa por pelo menos uma checagem
            frame(held);
            if (readStatus(v) && v["memory_status"].asString().find("multiplayer") != std::string::npos)
                convoyStayedOn = false;
        }
        setOffset(0);
        std::printf("[teste] %-14s -> %s\n", "convoy", convoyStayedOn ? "OK" : "FALHOU");
        if (!convoyStayedOn) ++failures;

        // TruckersMP: a DLL dele no processo desliga o backend; ao sair, volta.
        wchar_t dir[MAX_PATH];
        GetModuleFileNameW(nullptr, dir, MAX_PATH);
        std::wstring tmp(dir);
        tmp = tmp.substr(0, tmp.find_last_of(L"\\/")) + L"\\core_ets2mp.dll";
        HMODULE fakeTmp = LoadLibraryW(tmp.c_str());
        const bool off = fakeTmp && waitStatus("TruckersMP", true);
        if (fakeTmp) FreeLibrary(fakeTmp);
        const bool back = waitStatus("multiplayer", false);
        std::printf("[teste] %-14s -> %s\n", "truckersmp", off && back ? "OK" : "FALHOU");
        if (!(off && back)) ++failures;
    }
    std::printf("[teste] %d falha(s)\n", failures);
    return failures;
}

// ---- painel dentro do jogo ----

// Quadros ate a condicao valer (no maximo ~5 s).
template <class Condition> bool framesUntil(const overlaytest::Game &game, Condition condition) {
    for (int f = 0; f < 300; ++f) {
        game.frame();
        if (condition()) return true;
        Sleep(16);
    }
    return false;
}

bool panelOnScreen() {
    return overlaytest::g_seen.corner < overlaytest::kGreen - 40;
}
bool sceneryOnScreen() {
    return overlaytest::g_seen.corner == overlaytest::kGreen;
}

// Desvio instalado em cima de outro overlay, painel desenhando e fechando com Esc, e outro desvio por cima.
int overlayInstalled(overlaytest::Game &game, void *present, void *present1) {
    int failures = 0;
    for (int i = 0; i < 100 && !logged("Painel no jogo: instalado"); ++i)
        Sleep(50);
    failures += expect(logged("Painel no jogo: instalado"), "painel instala");
    failures += expect(!logged("nao consegui bloquear"), "entrada");
    // Trocar o ponteiro da vtable derruba o jogo junto do overlay do Steam.
    failures += expect(game.slot(overlaytest::kSlotPresent) == present &&
                           game.slot(overlaytest::kSlotPresent1) == present1,
                       "vtable intacta");
    failures += expect(framesUntil(game, panelOnScreen), "painel desenha");
    failures += expect(overlaytest::g_seen.calls > 0 && logged("recebendo os quadros"), "cadeia: antes");
    // O painel nao pode ficar "aberto" bloqueando o jogo numa swap chain que deixou de ser apresentada.
    failures += expect(game.newSwapChain() && framesUntil(game, panelOnScreen), "segue a nova swap chain");
    PostMessageW(game.hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
    failures += expect(framesUntil(game, sceneryOnScreen), "Esc fecha");

    const bool later = MH_CreateHook(present1, reinterpret_cast<void *>(&overlaytest::laterOverlay),
                                     reinterpret_cast<void **>(&overlaytest::g_seen.next1)) == MH_OK &&
                       MH_EnableHook(present1) == MH_OK;
    game.frame(true);
    failures += expect(later && overlaytest::g_seen.calls1 == 1, "cadeia: depois");
    return failures;
}

// Outro programa impede o desvio do DirectInput: o painel nao pode abrir com o jogo recebendo a entrada.
HRESULT WINAPI noDirectInput(HINSTANCE, DWORD, const IID &, LPVOID *, IUnknown *) {
    return E_FAIL;
}

int noInputTest(const scs_telemetry_init_params_v101_t &tp, decltype(&scs_telemetry_init) telInit,
                decltype(&scs_telemetry_shutdown) telShutdown) {
    overlaytest::Game game;
    if (!game.create()) {
        std::printf("[teste] PULADO: sem DirectX 11\n");
        return 0;
    }
    HMODULE dinput = LoadLibraryW(L"dinput8.dll");
    void *create = dinput ? reinterpret_cast<void *>(GetProcAddress(dinput, "DirectInput8Create")) : nullptr;
    void *original = nullptr, *present = game.slot(overlaytest::kSlotPresent);
    int failures = 0;
    failures +=
        expect(create && MH_Initialize() == MH_OK &&
                   MH_CreateHook(create, reinterpret_cast<void *>(&noDirectInput), &original) == MH_OK &&
                   MH_EnableHook(create) == MH_OK &&
                   MH_CreateHook(present, reinterpret_cast<void *>(&overlaytest::earlierOverlay),
                                 reinterpret_cast<void **>(&overlaytest::g_seen.next)) == MH_OK &&
                   MH_EnableHook(present) == MH_OK,
               "preparo");
    failures += expect(telInit(SCS_TELEMETRY_VERSION_1_01, &tp) == SCS_RESULT_ok, "init");
    for (int i = 0; i < 100 && !logged("nao consegui bloquear"); ++i)
        Sleep(50);
    failures +=
        expect(logged("nao consegui bloquear") && logged("Usando o app externo"), "cai no app externo");
    for (int f = 0; f < 60; ++f) {
        game.frame();
        Sleep(16);
    }
    failures += expect(sceneryOnScreen() && !logged("Painel no jogo: pronto"), "painel nao abre");
    telShutdown();
    std::printf("[teste] sem DirectInput: %d falha(s)\n", failures);
    return failures == 0 ? 0 : 1;
}

// Instalacao tardia sem atalho: nada de desvio no menu; com o jogo rodando, instala e registra quem estava
// la.
int gameplayTest(const scs_telemetry_init_params_v101_t &tp, decltype(&scs_telemetry_init) telInit,
                 decltype(&scs_telemetry_shutdown) telShutdown) {
    overlaytest::Game game;
    if (!game.create()) {
        std::printf("[teste] PULADO: sem DirectX 11\n");
        return 0;
    }
    unsigned char code[16];
    void *present = game.slot(overlaytest::kSlotPresent);
    std::memcpy(code, present, sizeof(code));
    int failures = 0;
    failures += expect(telInit(SCS_TELEMETRY_VERSION_1_01, &tp) == SCS_RESULT_ok, "init");
    Sleep(1500);
    failures += expect(!logged("Painel no jogo: instalado") && std::memcmp(code, present, sizeof(code)) == 0,
                       "no menu nao desvia");
    fireEvent(SCS_TELEMETRY_EVENT_started, nullptr);
    for (int i = 0; i < 100 && !logged("Painel no jogo: instalado"); ++i)
        Sleep(50);
    failures += expect(logged("Painel no jogo: instalado"), "com o jogo rodando instala");
    game.frame();
    failures += expect(logged("antes do desvio: Present=") && logged("sem desvio") &&
                           logged("depois do desvio: Present=") && logged("trailer_control.dll"),
                       "evidencia no log");
    failures += expect(logged("recebendo os quadros") && !logged("Painel no jogo: pronto"), "fechado");
    telShutdown();
    std::printf("[teste] instalacao tardia: %d falha(s)\n", failures);
    return failures == 0 ? 0 : 1;
}

} // namespace

int wmain(int argc, wchar_t **argv) {
    if (argc < 2) {
        std::printf("uso: fake_game.exe <trailer_control.dll> [segundos]\n");
        return 2;
    }
    const bool selftest = argc >= 3 && wcscmp(argv[2], L"--selftest") == 0;
    const bool noInput = argc >= 3 && wcscmp(argv[2], L"--selftest-noinput") == 0;
    const bool gameplay = argc >= 3 && wcscmp(argv[2], L"--selftest-gameplay") == 0;
    const int seconds = (argc >= 3 && !selftest) ? _wtoi(argv[2]) : 30;
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) {
        std::printf("nao carregou a DLL (erro %lu)\n", GetLastError());
        return 1;
    }
    auto telInit = reinterpret_cast<decltype(&scs_telemetry_init)>(GetProcAddress(dll, "scs_telemetry_init"));
    auto telShutdown = reinterpret_cast<decltype(&scs_telemetry_shutdown)>(GetProcAddress(dll, "scs_telemetry_shutdown"));
    auto inInit = reinterpret_cast<decltype(&scs_input_init)>(GetProcAddress(dll, "scs_input_init"));
    auto inShutdown = reinterpret_cast<decltype(&scs_input_shutdown)>(GetProcAddress(dll, "scs_input_shutdown"));
    if (!telInit || !telShutdown || !inInit || !inShutdown) {
        std::printf("exports do SDK ausentes na DLL\n");
        return 1;
    }

    if (selftest || noInput || gameplay) {
        // Pasta de troca propria: um jogo aberto nesta maquina nao recebe os comandos do teste.
        wchar_t self[MAX_PATH];
        GetModuleFileNameW(nullptr, self, MAX_PATH);
        std::wstring folder(self);
        folder = folder.substr(0, folder.find_last_of(L"\\/")) + L"\\ipc-selftest";
        SetEnvironmentVariableW(tc::ipc::kFolderOverrideEnv, folder.c_str());
        SetEnvironmentVariableW(tc::ipc::kHookDelayEnv, L"300");
        if (!gameplay) SetEnvironmentVariableW(tc::ipc::kOverlayTestEnv, L"1"); // como o atalho apertado
    }

    const scs_u32_t gameVersion = SCS_TELEMETRY_EUT2_GAME_VERSION_CURRENT;

    scs_input_init_params_v100_t ip{};
    ip.common.game_name = "Euro Truck Simulator 2 (falso)";
    ip.common.game_id = SCS_GAME_ID_EUT2;
    ip.common.game_version = gameVersion;
    ip.common.log = logCb;
    ip.register_device = regDevice;

    scs_telemetry_init_params_v101_t tp{};
    tp.common = ip.common;
    tp.register_for_event = regEvent;
    tp.unregister_from_event = unregEvent;
    tp.register_for_channel = regChannel;
    tp.unregister_from_channel = unregChannel;

    if (noInput) return noInputTest(tp, telInit, telShutdown);
    if (gameplay) return gameplayTest(tp, telInit, telShutdown);

    // Painel: swap chain do "jogo" e um overlay que ja estava la antes do plugin.
    overlaytest::Game game;
    void *present = nullptr, *present1 = nullptr;
    int overlayFailures = 0;
    bool overlay = false;
    if (selftest) {
        overlay = game.create();
        if (!overlay) std::printf("[teste] PULADO: sem DirectX 11, o painel no jogo nao foi testado\n");
    }
    if (overlay) {
        present = game.slot(overlaytest::kSlotPresent);
        present1 = game.slot(overlaytest::kSlotPresent1);
        unsigned char code[16];
        std::memcpy(code, present, sizeof(code));
        // No TruckersMP nada e desviado.
        wchar_t self[MAX_PATH];
        GetModuleFileNameW(nullptr, self, MAX_PATH);
        std::wstring mp(self);
        mp = mp.substr(0, mp.find_last_of(L"\\/")) + L"\\core_ets2mp.dll";
        HMODULE fakeTmp = LoadLibraryW(mp.c_str());
        const bool started = telInit(SCS_TELEMETRY_VERSION_1_01, &tp) == SCS_RESULT_ok;
        Sleep(900);
        overlayFailures +=
            expect(fakeTmp && started && logged("desligado no TruckersMP") &&
                       !logged("Painel no jogo: instalado") && std::memcmp(code, present, sizeof(code)) == 0,
                   "sem desvio MP");
        telShutdown();
        if (fakeTmp) FreeLibrary(fakeTmp);
        clearLog();
        overlayFailures +=
            expect(MH_Initialize() == MH_OK &&
                       MH_CreateHook(present, reinterpret_cast<void *>(&overlaytest::earlierOverlay),
                                     reinterpret_cast<void **>(&overlaytest::g_seen.next)) == MH_OK &&
                       MH_EnableHook(present) == MH_OK,
                   "outro overlay");
    }

    if (inInit(SCS_INPUT_VERSION_1_00, &ip) != SCS_RESULT_ok) std::printf("scs_input_init falhou\n");

    if (telInit(SCS_TELEMETRY_VERSION_1_01, &tp) != SCS_RESULT_ok) {
        std::printf("scs_telemetry_init falhou\n");
        return 1;
    }

    // Composicao: rodotrem
    std::vector<scs_named_value_t> truckAttrs = {strAttr("brand", "Scania"), strAttr("name", "S 730"),
                                                 scs_named_value_t{}};
    scs_telemetry_configuration_t truckCfg{SCS_TELEMETRY_CONFIG_truck, truckAttrs.data()};
    fireEvent(SCS_TELEMETRY_EVENT_configuration, &truckCfg);
    sendTrailerConfig(0, "scs.grain.3axle", "Graneleira 3 eixos", -5.5f);
    sendTrailerConfig(1, "scs.dolly.2axle", "Dolly 2 eixos", -1.8f);
    sendTrailerConfig(2, "scs.grain.2axle", "Graneleira 2 eixos", -5.0f);
    setCoupled(true);

    if (g_device && g_device->input_active_callback)
        g_device->input_active_callback(1, g_device->callback_context);
    fireEvent(SCS_TELEMETRY_EVENT_started, nullptr);

    bool held = false;
    if (selftest) {
        if (overlay) overlayFailures += overlayInstalled(game, present, present1);
        for (int f = 0; f < 10; ++f) frame(held);
        int failures = selfTest(held);
        telShutdown();
        inShutdown();
        if (overlay) {
            // Desligado, o desvio so repassa; um "sdk reinit" reaproveita o mesmo e o painel volta.
            game.frame();
            overlayFailures += expect(sceneryOnScreen(), "desligado");
            clearLog();
            const bool again = inInit(SCS_INPUT_VERSION_1_00, &ip) == SCS_RESULT_ok &&
                               telInit(SCS_TELEMETRY_VERSION_1_01, &tp) == SCS_RESULT_ok;
            overlayFailures += expect(
                again && logged("desvio ja instalado") && framesUntil(game, panelOnScreen), "sdk reinit");
            telShutdown();
            inShutdown();
        }
        FreeLibrary(dll);
        std::printf("[teste] painel: %d falha(s)\n", overlayFailures);
        failures += overlayFailures;
        return failures == 0 ? 0 : 1;
    }
    std::printf("[jogo] rodando %d s a 60 fps (Ctrl+C para sair)\n", seconds);
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(seconds) * 1000;
    while (GetTickCount64() < end) {
        scs_telemetry_frame_start_t fs{};
        fireEvent(SCS_TELEMETRY_EVENT_frame_start, &fs);
        pumpInput(held);
        scs_value_t speed{};
        speed.type = SCS_VALUE_TYPE_float;
        speed.value_float.value = 0.f;
        fireChannel(SCS_TELEMETRY_TRUCK_CHANNEL_speed, speed);
        fireEvent(SCS_TELEMETRY_EVENT_frame_end, nullptr);
        Sleep(16);
    }

    fireEvent(SCS_TELEMETRY_EVENT_paused, nullptr);
    telShutdown();
    inShutdown();
    FreeLibrary(dll);
    std::printf("[jogo] encerrado\n");
    return 0;
}

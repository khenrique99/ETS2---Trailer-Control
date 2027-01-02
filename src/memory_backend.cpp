#include "memory_backend.h"

#include "domain/loose_trailers.h"
#include "log.h"
#include "trailer_registry.h"

#include <MinHook.h>
#include <intrin.h>
#include <windows.h>

#include <psapi.h> // exige windows.h antes

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

namespace tc {

// ---------------------------------------------------------------------------------------------
// Tabela por versao do jogo. Enderecos sao RVAs (relativos a base do eurotrucks2.exe).
// Fontes: docs/re/structures-1.62.3.3.md e docs/re/structures-1.62.4.2.md
// ---------------------------------------------------------------------------------------------
struct MemoryBackend::Layout {
    const char *exeVersion;

    std::uint32_t rvaGameGlobal;      // ponteiro global para o objeto "game"
    std::uint32_t offGameActor;       // game -> ator do jogador
    std::uint32_t offActorTruck;      // ator -> caminhao
    std::uint32_t offTruckFirstTrailer; // caminhao -> 1o reboque fisico
    std::uint32_t offTrailerNext;     // reboque -> reboque de tras (owner_ptr, nunca escrever)
    std::uint32_t offTrailerMaster;   // reboque -> mestre fisico (0 = solto)
    std::uint32_t offHoseCount;       // veiculo -> quantidade de mangueiras (cabos) que ele segura
    std::uint32_t offBoxMin;          // reboque -> float: borda traseira da caixa (usado no comprimento)
    std::uint32_t offBoxMax;          // reboque -> float: borda dianteira da caixa
    std::uint32_t offTrailerData;     // reboque -> dados do modelo
    std::uint32_t offDataHookZ;       // dados -> z do engate dianteiro (local)

    std::uint32_t vtSlotConnect;      // vtable do reboque: engatar(this, master, pos, ...)
    std::uint32_t vtSlotDisconnect;   // vtable do reboque: desengatar(this)
    std::uint32_t rvaConnect;         // alvo esperado de vtSlotConnect
    std::uint32_t rvaDisconnect;      // alvo esperado de vtSlotDisconnect
    std::uint32_t rvaReconnectSlave;  // void f(reboque_mestre): engata o reboque de tras nele
    std::uint32_t rvaSlaveHookPos;    // float* f(reboque, float out[3]): engate traseiro (local)
    std::uint32_t rvaClearHoses;      // void f(frente, tras): remove as mangueiras da frente e apaga as visuais
    std::uint32_t rvaBuildHoses;      // void f(frente, tras): cria as mangueiras frente -> tras (tras = 0: repouso)
    std::uint32_t rvaChainLength;     // float f(reboque): comprimento da cadeia a partir dele (camera, IA...)

    // Primeiros bytes de cada funcao, conferidos antes de ativar.
    unsigned char sigConnect[16];
    unsigned char sigDisconnect[16];
    unsigned char sigReconnectSlave[16];
    unsigned char sigSlaveHookPos[16];
    unsigned char sigClearHoses[16];
    unsigned char sigBuildHoses[16];
    unsigned char sigChainLength[16];

    // Pes de apoio. rvaSetLegs == 0: versao sem este mapa, os pes nao sao mexidos.
    std::uint32_t offStaticLegs;  // reboque -> byte: o modelo troca pecas brace_on/brace_off
    std::uint32_t offSupportBody; // reboque -> corpo fisico do apoio (0 = nao tem)
    std::uint32_t offSupportOn;   // reboque -> byte: apoio fisico ligado
    std::uint32_t vtSlotLegs;     // vtable do reboque: void f(this, bool baixado), so troca as pecas
    std::uint32_t rvaStaticLegs;  // alvo esperado de vtSlotLegs
    std::uint32_t rvaSetLegs;     // void f(reboque, bool baixado, float velocidade): anima os pes
    unsigned char sigStaticLegs[16];
    unsigned char sigSetLegs[16];

    // Cameras do caminhao. offTruckCameras == 0: versao sem este mapa, as cameras nao sao avisadas.
    std::uint32_t offTruckCameras;        // caminhao -> vetor de ponteiros de camera
    std::uint32_t truckCameraCount;       // entradas do vetor
    std::uint32_t vtSlotCameraSetTrailer; // vtable da camera: void f(this, reboque)
    std::uint32_t rvaCameraList;          // instrucao do jogo que le o vetor (so para conferir o offset)
    unsigned char sigCameraList[16];

    // Traseira do conjunto, ponto que a camera externa (tecla 2) enquadra. rvaTailPlacement == 0: sem mapa.
    std::uint32_t rvaTailPlacement;    // void f(reboque, saida[8 floats]): vai ate o fim da corrente
    std::uint32_t rvaCameraTailReturn; // instrucao seguinte a chamada feita pela camera
    std::uint32_t vtSlotPlacement;     // vtable do reboque: void f(this, saida[8 floats])
    std::uint32_t rvaTranslate;        // void f(posicao, deslocamento[3]): desloca no eixo do objeto
    unsigned char sigTailPlacement[16];
    unsigned char sigTranslate[16];

    // Guardas para o reboque solto, que o jogo mantem na corrente (docs/re/structures-1.62.4.2.md).
    // rvaJointAngle == 0: versao sem este mapa, e sem ele nao ha desengate interno. As guardas tambem
    // desviam rvaReconnectSlave e rvaBuildHoses.
    std::uint32_t rvaJointAngle;   // void f(reboque, reboque de tras): usa a junta sem conferir se existe
    std::uint32_t offTrailerJoint; // reboque -> junta fisica com o da frente (0 = solto)
    unsigned char sigJointAngle[16];
    std::uint32_t rvaTrailerCleanup; // limpeza do reboque antes de ser destruido (vtable +8)
    unsigned char sigTrailerCleanup[16];
    // bool f(controlador, destino, bool, bool, bool): teleporta o caminhao e leva a corrente junto.
    std::uint32_t rvaTeleport;
    std::uint32_t rvaMoveTrailer; // void f(reboque, destino): o teleporte move cada reboque com esta
    unsigned char sigTeleport[16];
    unsigned char sigMoveTrailer[16];
};

namespace {

const MemoryBackend::Layout *knownLayouts();

// ---- acesso protegido a memoria (SEH; sem objetos C++ nestas funcoes) ----

bool safeReadPtr(std::uintptr_t addr, std::uintptr_t &out) {
    __try {
        out = *reinterpret_cast<const std::uintptr_t *>(addr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeCompare(std::uintptr_t addr, const unsigned char *expected, size_t n) {
    __try {
        return std::memcmp(reinterpret_cast<const void *>(addr), expected, n) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

using ThisCall = void(__fastcall *)(std::uintptr_t self);
using HookPosCall = float *(__fastcall *)(std::uintptr_t self, float *out);

bool safeCall(std::uintptr_t fn, std::uintptr_t self) {
    __try {
        reinterpret_cast<ThisCall>(fn)(self);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

using StaticLegsCall = void(__fastcall *)(std::uintptr_t self, bool down);
using SetLegsCall = void(__fastcall *)(std::uintptr_t self, bool down, float speed);

// Velocidade que o jogo passa ao animar os pes no engate e desengate do cavalo.
constexpr float kLegSpeed = 1.0f / 3.0f;

using CameraTrailerCall = void(__fastcall *)(std::uintptr_t camera, std::uintptr_t trailer);

bool safeCameraSetTrailer(std::uintptr_t fn, std::uintptr_t camera, std::uintptr_t trailer) {
    __try {
        reinterpret_cast<CameraTrailerCall>(fn)(camera, trailer);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeStaticLegs(std::uintptr_t fn, std::uintptr_t self, bool down) {
    __try {
        reinterpret_cast<StaticLegsCall>(fn)(self, down);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeSetLegs(std::uintptr_t fn, std::uintptr_t self, bool down) {
    __try {
        reinterpret_cast<SetLegsCall>(fn)(self, down, kLegSpeed);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeReadByte(std::uintptr_t addr, std::uint8_t &out) {
    __try {
        out = *reinterpret_cast<const std::uint8_t *>(addr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeReadInt(std::uintptr_t addr, std::int32_t &out) {
    __try {
        out = *reinterpret_cast<const std::int32_t *>(addr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeWriteByte(std::uintptr_t addr, std::uint8_t value) {
    __try {
        *reinterpret_cast<std::uint8_t *>(addr) = value;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

using PairCall = void(__fastcall *)(std::uintptr_t front, std::uintptr_t rear);

bool safeCallPair(std::uintptr_t fn, std::uintptr_t front, std::uintptr_t rear) {
    __try {
        reinterpret_cast<PairCall>(fn)(front, rear);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeHookPos(std::uintptr_t fn, std::uintptr_t self, float *out) {
    __try {
        reinterpret_cast<HookPosCall>(fn)(self, out);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool safeWritePtr(std::uintptr_t addr, std::uintptr_t value) {
    __try {
        *reinterpret_cast<std::uintptr_t *>(addr) = value;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// So aceita ponteiros alinhados dentro do espaco de usuario x64.
bool plausible(std::uintptr_t p) {
    return p >= 0x10000 && p < 0x00007FFFFFFFFFFFull && (p & 7) == 0;
}

std::string readExeVersion() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    DWORD dummy = 0;
    const DWORD size = GetFileVersionInfoSizeW(path, &dummy);
    if (size == 0) return {};
    std::vector<unsigned char> data(size);
    if (!GetFileVersionInfoW(path, 0, size, data.data())) return {};
    VS_FIXEDFILEINFO *fi = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(data.data(), L"\\", reinterpret_cast<void **>(&fi), &len) || !fi) return {};
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS),
                  HIWORD(fi->dwFileVersionLS), LOWORD(fi->dwFileVersionLS));
    return buf;
}

struct Vec3 {
    double x, y, z;
};

// Local -> mundo usando a orientacao do SDK (heading/pitch/roll em fracoes de volta).
// Convencao SCS: local X direita, Y cima, Z para tras; heading anti-horario visto de cima.
Vec3 toWorld(const TrailerPlacement &p, double lx, double ly, double lz) {
    const double tau = 6.283185307179586;
    const double h = p.heading * tau, pi = p.pitch * tau, r = p.roll * tau;
    // roll (eixo Z)
    double x = lx * std::cos(r) - ly * std::sin(r);
    double y = lx * std::sin(r) + ly * std::cos(r);
    double z = lz;
    // pitch (eixo X)
    const double y2 = y * std::cos(pi) - z * std::sin(pi);
    const double z2 = y * std::sin(pi) + z * std::cos(pi);
    y = y2;
    z = z2;
    // heading (eixo Y)
    const double x3 = x * std::cos(h) + z * std::sin(h);
    const double z3 = -x * std::sin(h) + z * std::cos(h);
    return {p.x + x3, p.y + y, p.z + z3};
}

// ---- desvio do comprimento da cadeia (FUN_140775120) ----
// Estado do desvio. O jogo chama a funcao de qualquer thread, por isso so leitura depois de instalado.
const MemoryBackend::Layout *g_chainLayout = nullptr;
std::uintptr_t g_chainBase = 0;

float readFloat(std::uintptr_t addr) { return *reinterpret_cast<const float *>(addr); }
std::uintptr_t readPtr(std::uintptr_t addr) { return *reinterpret_cast<const std::uintptr_t *>(addr); }

// Mesma conta do original (docs/re/structures-1.62.3.3.md, "Camera e comprimento da cadeia"), com uma
// diferenca: para no primeiro reboque sem mestre (+0x1050 == 0), isto e, solto por nos. Sem isso a
// camera continua recuada pelo comprimento de reboques que ja nao estao engatados.
float chainLengthHookBody(std::uintptr_t trailer) {
    const MemoryBackend::Layout *l = g_chainLayout;
    const auto hookPos = reinterpret_cast<HookPosCall>(g_chainBase + l->rvaSlaveHookPos);
    float sum = readFloat(trailer + l->offBoxMax) - readFloat(trailer + l->offBoxMin);
    std::uintptr_t cur = readPtr(trailer + l->offTrailerNext);
    for (int guard = 0; cur != 0 && guard < 64; ++guard) {
        if (readPtr(cur + l->offTrailerMaster) == 0) break;
        float hook[3] = {};
        hookPos(trailer, hook);
        const float front = readFloat(cur + l->offBoxMax);
        const float back = readFloat(cur + l->offBoxMin);
        const float dataZ = readFloat(readPtr(cur + l->offTrailerData) + l->offDataHookZ);
        sum = (((front - back) + sum) - (readFloat(trailer + l->offBoxMax) - hook[2])) - (dataZ - back);
        trailer = cur;
        cur = readPtr(cur + l->offTrailerNext);
    }
    return sum;
}

float __fastcall chainLengthHook(std::uintptr_t trailer) {
    __try {
        return chainLengthHookBody(trailer);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0.0f;
    }
}

using PlacementCall = void(__fastcall *)(std::uintptr_t self, float *out);
using TranslateCall = void(__fastcall *)(float *placement, const float *offset);

// Mesma conta do original: posicao do ultimo reboque deslocada ate a borda dianteira da caixa dele
// (docs/re/structures-1.62.4.2.md, "Cameras com reboque solto"). O original segue a corrente mesmo com
// o reboque solto; com coupledOnly ela termina no ultimo engatado.
void tailPlacementBody(std::uintptr_t trailer, float *out, bool coupledOnly) {
    const MemoryBackend::Layout *l = g_chainLayout;
    for (int guard = 0; guard < 64; ++guard) {
        const std::uintptr_t next = readPtr(trailer + l->offTrailerNext);
        if (next == 0 || (coupledOnly && readPtr(next + l->offTrailerMaster) == 0)) break;
        trailer = next;
    }
    alignas(16) float placement[8] = {};
    const std::uintptr_t fn = readPtr(readPtr(trailer) + l->vtSlotPlacement);
    reinterpret_cast<PlacementCall>(fn)(trailer, placement);
    const float offset[4] = {0.0f, 0.0f, readFloat(trailer + l->offBoxMax), 0.0f};
    reinterpret_cast<TranslateCall>(g_chainBase + l->rvaTranslate)(placement, offset);
    std::memcpy(out, placement, sizeof(placement));
}

// So a chamada da camera ignora os reboques soltos; o resto do jogo continua vendo a corrente inteira.
float *__fastcall tailPlacementHook(std::uintptr_t trailer, float *out) {
    const bool camera = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) ==
                        g_chainBase + g_chainLayout->rvaCameraTailReturn;
    __try {
        tailPlacementBody(trailer, out, camera);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        std::memset(out, 0, 8 * sizeof(float));
    }
    return out;
}

// mov rax, imm64 ; jmp rax  (a funcao original e substituida por inteiro)
bool writeCode(std::uintptr_t addr, const unsigned char *bytes, std::size_t size) {
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void *>(addr), size, PAGE_EXECUTE_READWRITE, &oldProtect))
        return false;
    std::memcpy(reinterpret_cast<void *>(addr), bytes, size);
    DWORD ignored = 0;
    VirtualProtect(reinterpret_cast<void *>(addr), size, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void *>(addr), size);
    return true;
}

bool writeJump(std::uintptr_t addr, std::uintptr_t target) {
    unsigned char patch[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    std::memcpy(patch + 2, &target, sizeof(target));
    return writeCode(addr, patch, sizeof(patch));
}

// Os hooks devolvem o rax do original: nenhum chamador o perde se a rotina devolver algo.
using PairHookCall = std::uintptr_t(__fastcall *)(std::uintptr_t first, std::uintptr_t second);
using SingleHookCall = std::uintptr_t(__fastcall *)(std::uintptr_t self);

PairHookCall g_jointAngle = nullptr;
PairHookCall g_buildHoses = nullptr;
SingleHookCall g_reconnect = nullptr;
SingleHookCall g_trailerCleanup = nullptr;
std::uint32_t g_jointOffset = 0;
std::uint32_t g_nextOffset = 0;
std::uint32_t g_masterOffset = 0;

// Reboques que o plugin soltou e que o jogo continua vendo na corrente.
LooseTrailers g_loose;

// Quando o angulo entre os dois passa do limite o jogo mexe na junta do de tras sem conferir se ela
// existe: no solto ela foi destruida, e o jogo fechava.
std::uintptr_t __fastcall jointAngleHook(std::uintptr_t front, std::uintptr_t rear) {
    std::uintptr_t joint = 0;
    if (rear != 0 && safeReadPtr(rear + g_jointOffset, joint) && joint == 0) return 0;
    return g_jointAngle(front, rear);
}

// Ao engatar um reboque o jogo religa o de tras, sem olhar a distancia: puxaria o solto de longe.
std::uintptr_t __fastcall reconnectHook(std::uintptr_t master) {
    std::uintptr_t next = 0;
    if (safeReadPtr(master + g_nextOffset, next) && g_loose.contains(next)) return 0;
    return g_reconnect(master);
}

// O jogo recria os cabos par a par pela corrente inteira; ate o solto eles esticariam sem limite.
std::uintptr_t __fastcall buildHosesHook(std::uintptr_t front, std::uintptr_t rear) {
    return g_buildHoses(front, g_loose.contains(rear) ? 0 : rear);
}

// Um reboque novo pode nascer no mesmo endereco: o que esta sendo desfeito sai da lista.
std::uintptr_t __fastcall trailerCleanupHook(std::uintptr_t self) {
    g_loose.forget(self);
    return g_trailerCleanup(self);
}

// Os tres ultimos argumentos sao bool no jogo; repassados como vieram (o 5o vem da pilha).
using TeleportCall = std::uintptr_t(__fastcall *)(std::uintptr_t controller, std::uintptr_t destination,
                                                  std::uintptr_t flag3, std::uintptr_t flag4,
                                                  std::uintptr_t flag5);
TeleportCall g_teleport = nullptr;
PairHookCall g_moveTrailer = nullptr;

// O teleporte leva ao destino todos os reboques da corrente e engata o 1o, que religa os de tras. Com o
// religamento do solto bloqueado, ele ficava no destino, em cima dos outros.
std::uintptr_t __fastcall teleportHook(std::uintptr_t controller, std::uintptr_t destination,
                                       std::uintptr_t flag3, std::uintptr_t flag4, std::uintptr_t flag5) {
    // Backend desligado: nao daria para levantar os pes depois, entao o solto continua protegido.
    if (!MemoryBackend::instance().available()) {
        return g_teleport(controller, destination, flag3, flag4, flag5);
    }
    g_loose.beginTeleport();
    const std::uintptr_t result = g_teleport(controller, destination, flag3, flag4, flag5);
    g_loose.endTeleport([](std::uintptr_t trailer) {
        std::uintptr_t master = 0;
        return safeReadPtr(trailer + g_masterOffset, master) && master != 0;
    });
    return result;
}

std::uintptr_t __fastcall moveTrailerHook(std::uintptr_t trailer, std::uintptr_t destination) {
    g_loose.onMove(trailer);
    return g_moveTrailer(trailer, destination);
}

} // namespace

MemoryBackend &MemoryBackend::instance() {
    static MemoryBackend inst;
    return inst;
}

std::uintptr_t MemoryBackend::findPattern(const std::string &pattern) {
    std::vector<int> bytes;
    std::istringstream ss(pattern);
    std::string tok;
    while (ss >> tok) {
        if (tok == "?" || tok == "??") bytes.push_back(-1);
        else bytes.push_back(static_cast<int>(std::strtoul(tok.c_str(), nullptr, 16)));
    }
    if (bytes.empty()) return 0;

    HMODULE game = GetModuleHandleW(nullptr);
    MODULEINFO info{};
    if (!GetModuleInformation(GetCurrentProcess(), game, &info, sizeof(info))) return 0;

    const auto *base = static_cast<const std::uint8_t *>(info.lpBaseOfDll);
    const size_t size = info.SizeOfImage;
    const size_t n = bytes.size();

    std::uintptr_t found = 0;
    int matches = 0;
    for (size_t i = 0; i + n <= size; ++i) {
        size_t k = 0;
        for (; k < n; ++k) {
            if (bytes[k] != -1 && base[i + k] != static_cast<std::uint8_t>(bytes[k])) break;
        }
        if (k == n) {
            if (++matches == 1) found = reinterpret_cast<std::uintptr_t>(base + i);
            else break;
        }
    }
    if (matches > 1) {
        log::warn("Assinatura ambigua (mais de 1 ocorrencia): %s", pattern.c_str());
        return 0;
    }
    return found;
}

bool MemoryBackend::initialize(bool enabled, const std::string &expectedVersion, double maxAttachDistanceM) {
    // Recarregar o .ini chama isto de novo: devolve os bytes originais antes de conferir as assinaturas.
    removeChainHook();
    ready_ = false;
    layout_ = nullptr;
    maxAttachDistanceM_ = maxAttachDistanceM;
    base_ = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    exeVersion_ = readExeVersion();

    if (!enabled) {
        statusText_ = "desativado no .ini ([memoria] habilitado = 0)";
        log::info("Backend de memoria desativado (articulacoes internas indisponiveis).");
        return false;
    }
    if (!expectedVersion.empty() && expectedVersion != exeVersion_) {
        statusText_ = "versao do jogo " + exeVersion_ + " diferente da exigida no .ini (" + expectedVersion + ")";
        log::warn("Backend de memoria: %s. Desativado.", statusText_.c_str());
        return false;
    }
    // No TruckersMP nada do codigo do jogo e tocado (risco de banimento), nem as guardas.
    if (GetModuleHandleW(L"core_ets2mp.dll") || GetModuleHandleW(L"core_atsmp.dll")) {
        statusText_ = "desativado no TruckersMP";
        log::warn("Backend de memoria desligado: TruckersMP.");
        return false;
    }
    for (const Layout *l = knownLayouts(); l->exeVersion; ++l) {
        if (exeVersion_ == l->exeVersion) layout_ = l;
    }
    if (!layout_) {
        statusText_ = exeVersion_.empty() ? "versao do jogo desconhecida (este processo nao e o eurotrucks2.exe?)"
                                          : "versao do jogo " + exeVersion_ + " ainda nao suportada";
        log::warn("Backend de memoria: %s. Desativado.", statusText_.c_str());
        return false;
    }

    const struct {
        std::uint32_t rva;
        const unsigned char *sig;
        const char *what;
    } checks[] = {
        {layout_->rvaConnect, layout_->sigConnect, "engatar"},
        {layout_->rvaDisconnect, layout_->sigDisconnect, "desengatar"},
        {layout_->rvaReconnectSlave, layout_->sigReconnectSlave, "reconectar"},
        {layout_->rvaSlaveHookPos, layout_->sigSlaveHookPos, "posicao do engate"},
        {layout_->rvaClearHoses, layout_->sigClearHoses, "remover mangueiras"},
        {layout_->rvaBuildHoses, layout_->sigBuildHoses, "criar mangueiras"},
        {layout_->rvaChainLength, layout_->sigChainLength, "comprimento da cadeia"},
    };
    for (const auto &c : checks) {
        // Desviadas pelas guardas: os bytes originais ja foram conferidos quando elas entraram.
        const bool guarded = guardTargets_[0] != nullptr &&
                             (c.rva == layout_->rvaReconnectSlave || c.rva == layout_->rvaBuildHoses);
        if (!guarded && !safeCompare(base_ + c.rva, c.sig, 16)) {
            statusText_ = std::string("bytes da funcao '") + c.what + "' nao conferem (exe modificado?)";
            log::warn("Backend de memoria: %s. Desativado.", statusText_.c_str());
            return false;
        }
    }

    if (layout_->rvaSetLegs != 0 &&
        (!safeCompare(base_ + layout_->rvaSetLegs, layout_->sigSetLegs, 16) ||
         !safeCompare(base_ + layout_->rvaStaticLegs, layout_->sigStaticLegs, 16))) {
        statusText_ = "bytes da funcao 'pes de apoio' nao conferem (exe modificado?)";
        log::warn("Backend de memoria: %s. Desativado.", statusText_.c_str());
        return false;
    }

    if (layout_->offTruckCameras != 0 &&
        !safeCompare(base_ + layout_->rvaCameraList, layout_->sigCameraList, 16)) {
        statusText_ = "bytes da leitura das cameras nao conferem (exe modificado?)";
        log::warn("Backend de memoria: %s. Desativado.", statusText_.c_str());
        return false;
    }

    // Sem as guardas, desengatar uma articulacao interna derruba o jogo ao manobrar.
    if (!installGuards()) {
        statusText_ = "sem protecao contra queda do jogo nesta versao";
        log::warn("Backend de memoria: %s. Desativado.", statusText_.c_str());
        return false;
    }

    statusText_ = "ativo (" + exeVersion_ + ")";
    log::info("Backend de memoria ativo para %s (base %p).", exeVersion_.c_str(),
              reinterpret_cast<void *>(base_));
    ready_ = true;
    syncChainHook();
    return true;
}

// O desvio so existe enquanto o backend estiver ativo e em single-player/Convoy liberado.
void MemoryBackend::syncChainHook() {
    if (available()) installChainHook();
    else removeChainHook();
}

bool MemoryBackend::installChainHook() {
    if (chainHookInstalled_) return true;
    if (!layout_) return false;
    const std::uintptr_t fn = base_ + layout_->rvaChainLength;
    if (!safeCompare(fn, layout_->sigChainLength, 16)) {
        log::warn("Backend de memoria: bytes de 'comprimento da cadeia' nao conferem; camera nao sera ajustada.");
        return false;
    }
    g_chainLayout = layout_;
    g_chainBase = base_;
    if (!writeJump(fn, reinterpret_cast<std::uintptr_t>(&chainLengthHook))) {
        log::warn("Backend de memoria: nao consegui liberar a escrita em 'comprimento da cadeia'.");
        return false;
    }
    chainHookInstalled_ = true;
    log::info("Backend de memoria: comprimento da cadeia ajustado (camera ignora reboques soltos).");
    installTailHook();
    return true;
}

// Sem este desvio a camera externa continua enquadrando o ultimo reboque, mesmo solto.
void MemoryBackend::installTailHook() {
    if (tailHookInstalled_ || layout_->rvaTailPlacement == 0) return;
    const std::uintptr_t fn = base_ + layout_->rvaTailPlacement;
    // A chamada da camera (e8 rel32) precisa apontar para a rotina que vai ser desviada.
    const std::uintptr_t call = base_ + layout_->rvaCameraTailReturn - 5;
    std::uint8_t opcode = 0;
    std::int32_t rel = 0;
    const bool callOk = safeReadByte(call, opcode) && opcode == 0xe8 && safeReadInt(call + 1, rel) &&
                        base_ + layout_->rvaCameraTailReturn + rel == fn;
    if (!callOk || !safeCompare(fn, layout_->sigTailPlacement, 16) ||
        !safeCompare(base_ + layout_->rvaTranslate, layout_->sigTranslate, 16) ||
        !writeJump(fn, reinterpret_cast<std::uintptr_t>(&tailPlacementHook))) {
        log::warn(
            "Backend de memoria: 'traseira do conjunto' nao confere; camera externa nao sera ajustada.");
        return;
    }
    tailHookInstalled_ = true;
    log::info("Backend de memoria: camera externa ajustada para o ultimo reboque engatado.");
}

void MemoryBackend::removeChainHook() {
    if (!layout_) return;
    if (tailHookInstalled_ && writeCode(base_ + layout_->rvaTailPlacement, layout_->sigTailPlacement, 12)) {
        tailHookInstalled_ = false;
    }
    if (chainHookInstalled_ && writeCode(base_ + layout_->rvaChainLength, layout_->sigChainLength, 12)) {
        chainHookInstalled_ = false;
        log::info("Backend de memoria: comprimento da cadeia restaurado.");
    }
}

// Ficam instaladas enquanto o plugin estiver carregado, inclusive com o backend desligado ou em
// multiplayer: um reboque ja solto continua solto. Por isso os enderecos ficam aqui, e nao em layout_.
bool MemoryBackend::installGuards() {
    if (guardTargets_[0] != nullptr) return true;
    if (layout_->rvaJointAngle == 0) return false;
    struct Guard {
        std::uint32_t rva;
        const unsigned char *sig;
        void *detour;
        void **original;
    };
    const Guard guards[] = {
        {layout_->rvaJointAngle, layout_->sigJointAngle, reinterpret_cast<void *>(&jointAngleHook),
         reinterpret_cast<void **>(&g_jointAngle)},
        {layout_->rvaReconnectSlave, layout_->sigReconnectSlave, reinterpret_cast<void *>(&reconnectHook),
         reinterpret_cast<void **>(&g_reconnect)},
        {layout_->rvaBuildHoses, layout_->sigBuildHoses, reinterpret_cast<void *>(&buildHosesHook),
         reinterpret_cast<void **>(&g_buildHoses)},
        {layout_->rvaTrailerCleanup, layout_->sigTrailerCleanup,
         reinterpret_cast<void *>(&trailerCleanupHook), reinterpret_cast<void **>(&g_trailerCleanup)},
        {layout_->rvaTeleport, layout_->sigTeleport, reinterpret_cast<void *>(&teleportHook),
         reinterpret_cast<void **>(&g_teleport)},
        {layout_->rvaMoveTrailer, layout_->sigMoveTrailer, reinterpret_cast<void *>(&moveTrailerHook),
         reinterpret_cast<void **>(&g_moveTrailer)},
    };
    static_assert(sizeof(guards) / sizeof(guards[0]) == kGuardCount);
    for (const Guard &g : guards) {
        if (!safeCompare(base_ + g.rva, g.sig, 16)) return false;
    }
    const MH_STATUS init = MH_Initialize();
    if (init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED) return false;
    g_jointOffset = layout_->offTrailerJoint;
    g_nextOffset = layout_->offTrailerNext;
    g_masterOffset = layout_->offTrailerMaster;

    for (int i = 0; i < kGuardCount; ++i) {
        void *target = reinterpret_cast<void *>(base_ + guards[i].rva);
        const MH_STATUS created = MH_CreateHook(target, guards[i].detour, guards[i].original);
        if ((created != MH_OK && created != MH_ERROR_ALREADY_CREATED) || MH_EnableHook(target) != MH_OK) {
            removeGuards();
            return false;
        }
        guardTargets_[i] = target;
    }
    log::info("Backend de memoria: guardas contra queda com reboque solto instaladas.");
    return true;
}

void MemoryBackend::removeGuards() {
    for (void *&target : guardTargets_) {
        if (target && MH_DisableHook(target) == MH_OK) target = nullptr;
    }
}

void MemoryBackend::shutdown() {
    ready_ = false;
    removeChainHook();
    removeGuards();
}

std::uintptr_t MemoryBackend::trailerObject(int chainIndex) const {
    if (!ready_ || chainIndex < 0 || chainIndex >= kMaxTrailers) return 0;
    std::uintptr_t game = 0, actor = 0, truck = 0, t = 0;
    if (!safeReadPtr(base_ + layout_->rvaGameGlobal, game) || !plausible(game)) return 0;
    if (!safeReadPtr(game + layout_->offGameActor, actor) || !plausible(actor)) return 0;
    if (!safeReadPtr(actor + layout_->offActorTruck, truck) || !plausible(truck)) return 0;
    if (!safeReadPtr(truck + layout_->offTruckFirstTrailer, t) || !plausible(t)) return 0;
    for (int i = 0; i < chainIndex; ++i) {
        if (!safeReadPtr(t + layout_->offTrailerNext, t) || !plausible(t)) return 0;
    }
    // Confere a vtable: so aceita objetos cujas rotinas de engate sao as esperadas.
    std::uintptr_t vt = 0, fnDisconnect = 0;
    if (!safeReadPtr(t, vt) || !plausible(vt)) return 0;
    if (!safeReadPtr(vt + layout_->vtSlotDisconnect, fnDisconnect)) return 0;
    if (fnDisconnect != base_ + layout_->rvaDisconnect) return 0;
    return t;
}

void MemoryBackend::setMultiplayer(const std::string &why) {
    if (why == multiplayer_) return;
    multiplayer_ = why;
    if (why == "TruckersMP") removeGuards(); // carregado depois da inicializacao: nenhum desvio fica
    if (why.empty()) log::info("Backend de memoria: single-player, liberado de novo.");
    else log::warn("Backend de memoria desligado: %s.", why.c_str());
    syncChainHook();
}

std::string MemoryBackend::statusText() const {
    if (!multiplayer_.empty()) return "desligado no multiplayer (" + multiplayer_ + ")";
    return statusText_;
}

bool MemoryBackend::probeCoupled(int jointIndex, bool &coupled) const {
    if (!available() || jointIndex < 1) return false;
    const std::uintptr_t slave = trailerObject(jointIndex);
    if (!slave) return false;
    std::uintptr_t master = 0;
    if (!safeReadPtr(slave + layout_->offTrailerMaster, master)) return false;
    coupled = master != 0;
    return true;
}

std::string MemoryBackend::diagnose() const {
    if (!multiplayer_.empty()) return "desligado no multiplayer (" + multiplayer_ + ")";
    log::info("=== Diagnostico de memoria ===");
    log::info("exe %s, base %p, backend: %s", exeVersion_.c_str(), reinterpret_cast<void *>(base_),
              statusText().c_str());
    const Layout *l = layout_;
    if (!l) {
        for (const Layout *k = knownLayouts(); k->exeVersion; ++k) {
            if (exeVersion_ == k->exeVersion) l = k;
        }
    }
    if (!l) {
        log::info("Sem tabela de enderecos para esta versao; nada a ler.");
        return "sem tabela para a versao " + exeVersion_;
    }
    auto hex = [](std::uintptr_t v) {
        char b[32];
        std::snprintf(b, sizeof(b), "%p", reinterpret_cast<void *>(v));
        return std::string(b);
    };
    std::uintptr_t game = 0, actor = 0, truck = 0, t = 0;
    const bool okGame = safeReadPtr(base_ + l->rvaGameGlobal, game) && plausible(game);
    log::info("game   = %s %s", hex(game).c_str(), okGame ? "" : "(INVALIDO)");
    if (!okGame) return "ponteiro global do jogo invalido";
    const bool okActor = safeReadPtr(game + l->offGameActor, actor) && plausible(actor);
    log::info("ator   = %s %s", hex(actor).c_str(), okActor ? "" : "(INVALIDO - fora da cabine?)");
    if (!okActor) return "ator do jogador nao encontrado";
    const bool okTruck = safeReadPtr(actor + l->offActorTruck, truck) && plausible(truck);
    log::info("truck  = %s %s", hex(truck).c_str(), okTruck ? "" : "(INVALIDO)");
    if (!okTruck) return "caminhao nao encontrado";
    std::uintptr_t state = 0;
    safeReadPtr(truck + 0x14b8, state);
    log::info("estado do engate (truck+0x14b8) = %u", static_cast<unsigned>(state & 0xffffffffu));

    int count = 0, okVt = 0;
    bool okFirst = safeReadPtr(truck + l->offTruckFirstTrailer, t) && plausible(t);
    for (int i = 0; okFirst && i < kMaxTrailers; ++i) {
        std::uintptr_t vt = 0, c = 0, d = 0, master = 0, next = 0;
        safeReadPtr(t, vt);
        safeReadPtr(vt + l->vtSlotConnect, c);
        const bool vtOk = plausible(vt) && safeReadPtr(vt + l->vtSlotDisconnect, d) &&
                          d == base_ + l->rvaDisconnect;
        safeReadPtr(t + l->offTrailerMaster, master);
        log::info("reboque %d = %s vtable %s (rva %llx) conectar %s (rva %llx), desconectar %s (rva %llx) %s, mestre %s",
                  i, hex(t).c_str(), hex(vt).c_str(),
                  static_cast<unsigned long long>(vt - base_),
                  hex(c).c_str(), static_cast<unsigned long long>(c ? c - base_ : 0),
                  hex(d).c_str(), static_cast<unsigned long long>(d ? d - base_ : 0),
                  vtOk ? "OK" : "NAO CONFERE", hex(master).c_str());
        ++count;
        if (vtOk) ++okVt;
        if (!safeReadPtr(t + l->offTrailerNext, next) || !plausible(next)) break;
        t = next;
    }
    if (!okFirst) log::info("nenhum reboque ligado ao caminhao (truck+0x1580 vazio)");
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%d reboque(s) na cadeia, %d com vtable conferida", count, okVt);
    log::info("=== %s ===", buf);
    return buf;
}

bool MemoryBackend::hookDistance(int jointIndex, std::uintptr_t master, double &meters) const {
    if (!registry_) return false;
    TrailerPlacement pm, ps;
    float slaveHook[3];
    if (!registry_->trailerGeometry(jointIndex - 1, pm, nullptr)) return false;
    if (!registry_->trailerGeometry(jointIndex, ps, slaveHook)) return false;
    float masterHook[3] = {};
    if (!safeHookPos(base_ + layout_->rvaSlaveHookPos, master, masterHook)) return false;
    const Vec3 a = toWorld(pm, masterHook[0], masterHook[1], masterHook[2]);
    const Vec3 b = toWorld(ps, slaveHook[0], slaveHook[1], slaveHook[2]);
    meters = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    return std::isfinite(meters);
}

bool MemoryBackend::hasHoses(std::uintptr_t vehicle) const {
    std::uintptr_t count = 0;
    return safeReadPtr(vehicle + layout_->offHoseCount, count) && count != 0 && count < 64;
}

bool MemoryBackend::isCoupled(std::uintptr_t trailer) const {
    std::uintptr_t master = 0;
    return safeReadPtr(trailer + layout_->offTrailerMaster, master) && master != 0;
}

// Trecho da cadeia a partir de `first` (inclusive) ate o ultimo reboque; devolve quantos.
int MemoryBackend::chainFrom(std::uintptr_t first, std::uintptr_t *out, int max) const {
    int n = 0;
    std::uintptr_t t = first;
    while (n < max && plausible(t)) {
        out[n++] = t;
        if (!safeReadPtr(t + layout_->offTrailerNext, t)) break;
    }
    return n;
}

// Mesma sequencia que o jogo faz ao soltar/engatar o reboque do cavalo (FUN_1405dbd20 /
// FUN_1405db530): apaga as mangueiras da frente e recria as dos pares que continuam
// ligados. So refaz onde ja havia mangueira, assim respeita a opcao de cabos do jogo.
void MemoryBackend::rebuildHoses(std::uintptr_t master, std::uintptr_t slave, bool masterHadHoses,
                                 bool pairConnected) {
    std::uintptr_t chain[kMaxTrailers];
    const int n = chainFrom(slave, chain, kMaxTrailers);
    if (n == 0) return;
    bool downstream[kMaxTrailers] = {};
    bool rearCoupled[kMaxTrailers] = {};
    bool any = masterHadHoses;
    for (int i = 0; i + 1 < n; ++i) {
        downstream[i] = hasHoses(chain[i]);
        // Par que ja estava solto antes (outra articulacao desengatada): a mangueira fica em repouso,
        // nunca ligada ao reboque distante - esticada por dezenas de metros ela derruba o jogo.
        rearCoupled[i] = isCoupled(chain[i + 1]);
        any = any || downstream[i];
    }
    if (!any) return;

    // Apaga: cabos fisicos da frente + visual "cables_off" do reboque e dos de tras.
    if (!safeCallPair(base_ + layout_->rvaClearHoses, master, slave)) {
        log::error("Backend de memoria: excecao ao remover as mangueiras.");
        return;
    }
    bool ok = true;
    for (int i = 0; i + 1 < n; ++i) {
        if (downstream[i]) {
            ok = safeCallPair(base_ + layout_->rvaBuildHoses, chain[i], rearCoupled[i] ? chain[i + 1] : 0) && ok;
        }
    }
    if (masterHadHoses) {
        // Engatado: mangueira do mestre vai para o reboque. Solto: pendura na posicao de repouso.
        ok = safeCallPair(base_ + layout_->rvaBuildHoses, master, pairConnected ? slave : 0) && ok;
    }
    if (!ok) log::error("Backend de memoria: excecao ao recriar as mangueiras.");
}

// Mesma ordem do jogo ao soltar/engatar o reboque do cavalo: liga (ou desliga) o apoio fisico e depois
// mexe nos pes. Modelos com pecas brace_on/brace_off so trocam a peca; os demais tem animacao.
void MemoryBackend::setLegs(std::uintptr_t trailer, bool down) const {
    if (layout_->rvaSetLegs == 0) {
        log::info("Backend de memoria: pes de apoio nao mapeados nesta versao.");
        return;
    }
    // So a classe de reboque do jogo tem estes campos e rotinas: confere antes de escrever qualquer byte.
    std::uintptr_t vt = 0, fnParts = 0;
    if (!safeReadPtr(trailer, vt) || !safeReadPtr(vt + layout_->vtSlotLegs, fnParts) ||
        fnParts != base_ + layout_->rvaStaticLegs) {
        log::warn("Backend de memoria: classe de reboque desconhecida; pes de apoio nao mexidos.");
        return;
    }
    std::uintptr_t body = 0;
    bool ok = safeReadPtr(trailer + layout_->offSupportBody, body);
    if (ok && body != 0) ok = safeWriteByte(trailer + layout_->offSupportOn, down ? 1 : 0);

    std::uint8_t staticLegs = 0;
    ok = safeReadByte(trailer + layout_->offStaticLegs, staticLegs) && ok;
    if (staticLegs != 0) {
        ok = safeStaticLegs(fnParts, trailer, down) && ok;
    } else {
        ok = safeSetLegs(base_ + layout_->rvaSetLegs, trailer, down) && ok;
    }
    if (!ok) log::warn("Backend de memoria: nao consegui %s os pes de apoio.", down ? "baixar" : "levantar");
}

// O jogo so recalcula o enquadramento quando avisa as cameras de que o reboque mudou, o que ele faz no
// cavalo mas nunca numa articulacao interna. Repete o aviso com o mesmo primeiro reboque: a conta
// passa pelo comprimento da cadeia, que ja ignora os soltos.
void MemoryBackend::refreshCameras() const {
    if (layout_->offTruckCameras == 0) {
        log::info("Backend de memoria: cameras nao mapeadas nesta versao.");
        return;
    }
    std::uintptr_t game = 0, actor = 0, truck = 0, first = 0;
    if (!safeReadPtr(base_ + layout_->rvaGameGlobal, game) || !plausible(game) ||
        !safeReadPtr(game + layout_->offGameActor, actor) || !plausible(actor) ||
        !safeReadPtr(actor + layout_->offActorTruck, truck) || !plausible(truck) ||
        !safeReadPtr(truck + layout_->offTruckFirstTrailer, first) || !plausible(first)) {
        return;
    }
    MODULEINFO image{};
    if (!GetModuleInformation(GetCurrentProcess(), GetModuleHandleW(nullptr), &image, sizeof(image))) return;

    int told = 0, failed = 0;
    for (std::uint32_t i = 0; i < layout_->truckCameraCount; ++i) {
        std::uintptr_t camera = 0, vt = 0, fn = 0;
        std::uint8_t refFlags = 0;
        if (!safeReadPtr(truck + layout_->offTruckCameras + i * sizeof(std::uintptr_t), camera) ||
            !plausible(camera)) {
            continue;
        }
        // Bit 31 do contador de referencias: o proprio jogo pula a camera sem ele.
        if (!safeReadByte(camera + 0x0b, refFlags) || (refFlags & 0x80) == 0) continue;
        if (!safeReadPtr(camera, vt) || !plausible(vt) ||
            !safeReadPtr(vt + layout_->vtSlotCameraSetTrailer, fn) || fn < base_ ||
            fn >= base_ + image.SizeOfImage) {
            continue;
        }
        if (safeCameraSetTrailer(fn, camera, first))
            ++told;
        else
            ++failed;
    }
    if (failed != 0) log::warn("Backend de memoria: %d camera(s) recusaram o aviso de reboque.", failed);
    log::info("Backend de memoria: %d camera(s) avisadas da mudanca de reboques.", told);
}

CouplingResult MemoryBackend::detach(const Joint &joint) {
    lastError_.clear();
    if (!available()) return CouplingResult::Unavailable;
    if (joint.index < 1) return CouplingResult::NotSupported;

    const std::uintptr_t slave = trailerObject(joint.index);
    if (!slave) {
        lastError_ = "reboque da articulacao nao encontrado na memoria";
        return CouplingResult::Unavailable;
    }
    std::uintptr_t master = 0, vt = 0, fn = 0;
    if (!safeReadPtr(slave + layout_->offTrailerMaster, master) || master == 0) {
        lastError_ = "articulacao ja esta solta";
        return CouplingResult::NotSupported;
    }
    safeReadPtr(slave, vt);
    safeReadPtr(vt + layout_->vtSlotDisconnect, fn);
    if (!safeCall(fn, slave)) {
        lastError_ = "excecao ao chamar a rotina de desengate";
        log::error("Backend de memoria: excecao ao desengatar articulacao %d.", joint.index);
        return CouplingResult::Unavailable;
    }
    g_loose.add(slave);
    setLegs(slave, true);
    // Sem isto as mangueiras continuam presas ao reboque solto e esticam quando o caminhao se afasta.
    const std::uintptr_t front = trailerObject(joint.index - 1);
    if (front) {
        const bool had = hasHoses(front);
        hosesWereOn_[joint.index] = had;
        rebuildHoses(front, slave, had, false);
    }
    refreshCameras();
    log::info("Backend de memoria: articulacao %d desengatada (reboque %p).", joint.index,
              reinterpret_cast<void *>(slave));
    return CouplingResult::Requested;
}

CouplingResult MemoryBackend::attach(const Joint &joint) {
    lastError_.clear();
    if (!available()) return CouplingResult::Unavailable;
    if (joint.index < 1) return CouplingResult::NotSupported;

    const std::uintptr_t master = trailerObject(joint.index - 1);
    const std::uintptr_t slave = trailerObject(joint.index);
    if (!master || !slave) {
        lastError_ = "reboques da articulacao nao encontrados na memoria";
        return CouplingResult::Unavailable;
    }
    std::uintptr_t current = 0;
    if (safeReadPtr(slave + layout_->offTrailerMaster, current) && current != 0) {
        lastError_ = "articulacao ja esta engatada";
        return CouplingResult::NotSupported;
    }
    if (maxAttachDistanceM_ > 0.0) {
        double d = 0.0;
        if (!hookDistance(joint.index, master, d)) {
            lastError_ = "nao deu para medir a distancia entre os engates (use distancia_max_engate_m = 0 "
                         "para ignorar)";
            return CouplingResult::NotSupported;
        }
        if (d > maxAttachDistanceM_) {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "engates a %.2f m (maximo %.2f m) - aproxime os reboques", d,
                          maxAttachDistanceM_);
            lastError_ = buf;
            return CouplingResult::NotSupported;
        }
    }
    // A rotina de engate do jogo tambem prende o reboque de tras do que engata, e assim por diante.
    // Se uma articulacao mais a frente continua solta (reboque longe), isso a engataria a forca;
    // corta o elo so durante a chamada e devolve em seguida.
    std::uintptr_t chain[kMaxTrailers];
    const int n = chainFrom(slave, chain, kMaxTrailers);
    std::uintptr_t cutSlot = 0, cutValue = 0;
    for (int i = 0; i + 1 < n; ++i) {
        if (!isCoupled(chain[i + 1])) {
            cutSlot = chain[i] + layout_->offTrailerNext;
            if (!safeReadPtr(cutSlot, cutValue) || !safeWritePtr(cutSlot, 0)) cutSlot = 0;
            break;
        }
    }
    g_loose.remove(slave); // a guarda deixa religar este
    const bool called = safeCall(base_ + layout_->rvaReconnectSlave, master);
    if (cutSlot != 0 && !safeWritePtr(cutSlot, cutValue)) {
        log::error("Backend de memoria: nao consegui devolver o elo do reboque de tras (articulacao %d).",
                   joint.index);
    }
    if (!isCoupled(slave)) g_loose.add(slave);
    if (!called) {
        lastError_ = "excecao ao chamar a rotina de engate";
        log::error("Backend de memoria: excecao ao engatar articulacao %d.", joint.index);
        return CouplingResult::Unavailable;
    }
    // Se o jogo nao engatou de fato, o reboque continua apoiado e a mangueira em repouso.
    const bool coupled = isCoupled(slave);
    if (coupled) setLegs(slave, false);
    rebuildHoses(master, slave, hosesWereOn_[joint.index] || hasHoses(master), coupled);
    refreshCameras();
    log::info("Backend de memoria: articulacao %d engatada.", joint.index);
    return CouplingResult::Requested;
}

// So leitura de estado e listas dentro do desvio; o que escreve na memoria do jogo fica para ca, na
// thread do jogo (frame_start). As mangueiras de quem engatou o proprio teleporte ja refez.
void MemoryBackend::finishTeleport() {
    const std::vector<std::uintptr_t> moved = g_loose.takeReleased();
    if (moved.empty() || !available()) return;
    int coupled = 0;
    for (int i = 1; i < kMaxTrailers; ++i) {
        const std::uintptr_t trailer = trailerObject(i);
        if (!trailer) break;
        if (std::find(moved.begin(), moved.end(), trailer) == moved.end()) continue;
        if (isCoupled(trailer)) {
            setLegs(trailer, false);
            ++coupled;
        } else if (const std::uintptr_t front = trailerObject(i - 1)) {
            // Movido e nao engatado: o jogo pode ter ligado a mangueira ate ele antes de voltar a lista.
            rebuildHoses(front, trailer, hasHoses(front), false);
        }
    }
    refreshCameras();
    log::info("Backend de memoria: teleporte: %d de %d reboque(s) solto(s) engatado(s) de novo.", coupled,
              static_cast<int>(moved.size()));
}

namespace {

const MemoryBackend::Layout kLayouts[] = {
    {
        "1.62.3.3",
        0x3714fb0, // DAT_143714fb0
        0x31b0,    // game -> ator (FUN_1404db5a0 / FUN_1416ec770)
        0x18,      // ator -> caminhao
        0x1580,    // caminhao -> 1o reboque
        0x1058,    // reboque -> reboque de tras
        0x1050,    // reboque -> mestre
        0xea0,     // veiculo -> contagem do array de mangueiras (+0xe90)
        0x20,      // reboque -> borda traseira da caixa (FUN_140775120)
        0x2c,      // reboque -> borda dianteira da caixa
        0x200,     // reboque -> dados do modelo
        0x748,     // dados -> z do engate dianteiro
        0x310,
        0x318,
        0x774710, // FUN_140774710 engatar
        0x775290, // FUN_140775290 desengatar
        0x775050, // FUN_140775050 reconectar reboque de tras
        0x774ef0, // FUN_140774ef0 posicao do engate traseiro
        0x866440, // FUN_140866440 remover mangueiras
        0x865600, // FUN_140865600 criar mangueiras
        0x775120, // FUN_140775120 comprimento da cadeia
        {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56},
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b, 0x05, 0x0f, 0xfd, 0xf9},
        {0x40, 0x53, 0x48, 0x83, 0xec, 0x60, 0x48, 0x83, 0xb9, 0x58, 0x10, 0x00, 0x00, 0x00, 0x48, 0x8b},
        {0x4c, 0x8b, 0xdc, 0x49, 0x89, 0x5b, 0x10, 0x49, 0x89, 0x73, 0x18, 0x57, 0x48, 0x81, 0xec, 0xb0},
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x40, 0x48},
        {0x48, 0x89, 0x4c, 0x24, 0x08, 0x55, 0x53, 0x41, 0x55, 0x41, 0x56, 0x48, 0x8d, 0xac, 0x24, 0x78},
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x70, 0x48, 0x8b, 0x99, 0x58, 0x10, 0x00},
    },
    {
        "1.62.4.2",
        0x3717168, // ponteiro global do "game"
        0x31b0,    // game -> ator
        0x18,      // ator -> caminhao
        0x1580,    // caminhao -> 1o reboque
        0x1058,    // reboque -> reboque de tras
        0x1050,    // reboque -> mestre
        0xea0,     // veiculo -> contagem do array de mangueiras (+0xe90)
        0x20,      // reboque -> borda traseira da caixa
        0x2c,      // reboque -> borda dianteira da caixa
        0x200,     // reboque -> dados do modelo
        0x748,     // dados -> z do engate dianteiro
        0x310,
        0x318,
        0x774a50, // engatar
        0x7755d0, // desengatar
        0x775390, // reconectar reboque de tras
        0x775230, // posicao do engate traseiro
        0x866bf0, // remover mangueiras
        0x865db0, // criar mangueiras
        0x775460, // comprimento da cadeia
        {0x48, 0x8b, 0xc4, 0x48, 0x89, 0x58, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56},
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x30, 0x48, 0x8b, 0x05, 0x87, 0x1b, 0xfa},
        {0x40, 0x53, 0x48, 0x83, 0xec, 0x60, 0x48, 0x83, 0xb9, 0x58, 0x10, 0x00, 0x00, 0x00, 0x48, 0x8b},
        {0x4c, 0x8b, 0xdc, 0x49, 0x89, 0x5b, 0x10, 0x49, 0x89, 0x73, 0x18, 0x57, 0x48, 0x81, 0xec, 0xb0},
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x40, 0x48},
        {0x48, 0x89, 0x4c, 0x24, 0x08, 0x55, 0x53, 0x41, 0x55, 0x41, 0x56, 0x48, 0x8d, 0xac, 0x24, 0x78},
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x70, 0x48, 0x8b, 0x99, 0x58, 0x10, 0x00},
        0x1140,   // reboque -> pes por pecas do modelo
        0x1158,   // reboque -> corpo do apoio
        0x1168,   // reboque -> apoio ligado
        0x328,    // vtable: trocar pecas brace_on/brace_off
        0x62bde0, // trocar pecas (classe do reboque do jogo, vtable 0x22d6d08)
        0x62bf20, // baixar/levantar os pes com animacao
        {0x40, 0x53, 0x4c, 0x8b, 0x91, 0x60, 0x01, 0x00, 0x00, 0x0f, 0xb6, 0xda, 0x48, 0x8b, 0x81, 0x68},
        {0x40, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x30, 0x4c, 0x8d, 0xb9, 0x30, 0x12, 0x00},
        0x1090,   // caminhao -> cameras
        12,       // quantidade
        0xf8,     // vtable da camera: definir reboque
        0x642465, // leitura do vetor de cameras
        {0x48, 0x8b, 0x86, 0x90, 0x10, 0x00, 0x00, 0x48, 0x89, 0x44, 0x24, 0x20, 0x48, 0x8b, 0x86, 0x98},
        0x777090,  // traseira do conjunto
        0xa421dd,  // retorno na camera externa
        0xf8,      // vtable do reboque: posicao
        0x13d19a0, // deslocar posicao
        {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x50, 0x48, 0x8b, 0xf9, 0x48, 0x8b, 0xda},
        {0x48, 0x8b, 0xc4, 0x55, 0x48, 0x8d, 0x68, 0xa1, 0x48, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00, 0xf3},
        0x864750, // angulo entre dois reboques
        0xfb0,    // reboque -> junta fisica
        {0x48, 0x85, 0xd2, 0x0f, 0x84, 0x00, 0x02, 0x00, 0x00, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48},
        0x770480, // limpeza do reboque antes da destruicao
        {0x48, 0x89, 0x5c, 0x24, 0x10, 0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57},
        0x5dce30, // teleporte do jogador
        0x771da0, // mover reboque no teleporte
        {0x44, 0x88, 0x4c, 0x24, 0x20, 0x44, 0x88, 0x44, 0x24, 0x18, 0x55, 0x53, 0x41, 0x54, 0x41, 0x55},
        {0x48, 0x89, 0x6c, 0x24, 0x18, 0x48, 0x89, 0x7c, 0x24, 0x20, 0x41, 0x56, 0x48, 0x81, 0xec, 0xd0},
    },
    {nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {}, {}, {}, {}, {}, {}, {}},
};

const MemoryBackend::Layout *knownLayouts() { return kLayouts; }

} // namespace

} // namespace tc

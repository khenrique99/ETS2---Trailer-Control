#pragma once
#include "trailer_registry.h" // kMaxTrailers

#include <array>
#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

namespace tc {

// Reboques que o plugin soltou e que o jogo continua vendo na corrente, identificados pelo endereco do
// objeto. As guardas consultam de qualquer thread do jogo: sem lock e sem alocacao, fora takeReleased.
class LooseTrailers {
public:
    void add(std::uintptr_t trailer);
    void remove(std::uintptr_t trailer);
    bool contains(std::uintptr_t trailer) const;
    // O objeto vai ser destruido e o endereco pode voltar a ser usado: sai de tudo.
    void forget(std::uintptr_t trailer);

    // Teleporte: o jogo leva os reboques ao destino e religa a corrente. So quem ele mover pode ser
    // religado; o que ficar onde estava continua solto, para nao ser puxado de longe.
    void beginTeleport();
    // O jogo vai mover este reboque. So conta dentro do teleporte, na thread que o comecou.
    void onMove(std::uintptr_t trailer);
    // Quem foi movido e nao engatou volta a ser solto.
    template <class IsCoupled> void endTeleport(IsCoupled isCoupled) {
        teleportThread_.store(std::thread::id{});
        for (const auto &slot : released_) {
            const std::uintptr_t trailer = slot.load();
            if (trailer != 0 && !isCoupled(trailer)) add(trailer);
        }
    }
    // Reboques soltos que o teleporte moveu, para ajustar pes, mangueiras e cameras. Esvazia a lista.
    std::vector<std::uintptr_t> takeReleased();

private:
    using Slots = std::array<std::atomic<std::uintptr_t>, kMaxTrailers>;

    Slots loose_{};
    Slots released_{};
    std::atomic<std::thread::id> teleportThread_{std::thread::id{}};
};

} // namespace tc

#include "domain/loose_trailers.h"

namespace tc {

namespace {

using Slots = std::array<std::atomic<std::uintptr_t>, kMaxTrailers>;

void erase(Slots &slots, std::uintptr_t trailer) {
    for (auto &slot : slots) {
        std::uintptr_t expected = trailer;
        slot.compare_exchange_strong(expected, 0);
    }
}

// Sem repetir; lista cheia (mais reboques do que o jogo aceita) ignora.
void insert(Slots &slots, std::uintptr_t trailer) {
    if (trailer == 0) return;
    erase(slots, trailer);
    for (auto &slot : slots) {
        std::uintptr_t expected = 0;
        if (slot.compare_exchange_strong(expected, trailer)) return;
    }
}

} // namespace

void LooseTrailers::add(std::uintptr_t trailer) {
    insert(loose_, trailer);
}

void LooseTrailers::remove(std::uintptr_t trailer) {
    erase(loose_, trailer);
}

bool LooseTrailers::contains(std::uintptr_t trailer) const {
    for (const auto &slot : loose_) {
        if (trailer != 0 && slot.load() == trailer) return true;
    }
    return false;
}

void LooseTrailers::forget(std::uintptr_t trailer) {
    erase(loose_, trailer);
    erase(released_, trailer);
}

void LooseTrailers::beginTeleport() {
    teleportThread_.store(std::this_thread::get_id());
}

void LooseTrailers::onMove(std::uintptr_t trailer) {
    if (teleportThread_.load() != std::this_thread::get_id() || !contains(trailer)) return;
    erase(loose_, trailer);
    insert(released_, trailer);
}

std::vector<std::uintptr_t> LooseTrailers::takeReleased() {
    std::vector<std::uintptr_t> trailers;
    for (auto &slot : released_) {
        const std::uintptr_t trailer = slot.exchange(0);
        if (trailer != 0) trailers.push_back(trailer);
    }
    return trailers;
}

} // namespace tc

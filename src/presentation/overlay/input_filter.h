#pragma once
// O que o jogo ainda pode receber do mouse/teclado. Sem Windows: testado em tests.cpp.
//  - com o painel aberto, so os "soltou" (keepReleases) e o movimento vai para o painel (track);
//  - aberto ou fechado, a tecla do atalho com o modificador nao chega ao jogo (KeyGuard): o "A" do
//    Ctrl + A nao abre a janela do caminhao; o "A" sozinho passa.

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace tc::input {

// Formato padrao do DirectInput: cada evento comeca pelo deslocamento e pelo valor (DIDEVICEOBJECTDATA).
constexpr std::uint32_t kFirstMouseButton = 12; // DIMOFS_BUTTON0; antes disso sao os eixos (X, Y, roda)

// Deixa so os "soltou" de botoes e teclas, para nada ficar preso no jogo; movimento e apertos saem.
// Devolve quantos eventos sobraram, juntos no comeco do vetor.
inline std::size_t keepReleases(void *events, std::size_t stride, std::size_t count, bool mouse) {
    auto *bytes = static_cast<unsigned char *>(events);
    std::size_t kept = 0;
    for (std::size_t i = 0; i < count; ++i) {
        std::uint32_t offset = 0, value = 0;
        std::memcpy(&offset, bytes + i * stride, sizeof(offset));
        std::memcpy(&value, bytes + i * stride + sizeof(offset), sizeof(value));
        const bool button = !mouse || offset >= kFirstMouseButton;
        if (!button || (value & 0x80) != 0) continue;
        if (kept != i) std::memmove(bytes + kept * stride, bytes + i * stride, stride);
        ++kept;
    }
    return kept;
}

// O que o mouse fez, para o painel mover o proprio ponteiro (o jogo prende o cursor do Windows no centro).
struct MouseMotion {
    std::int32_t dx = 0, dy = 0, wheel = 0; // wheel: 120 por dente, como no Windows
    std::vector<bool> clicks;               // cada vez que o botao principal mudou (true = apertou), na ordem
};

inline void press(MouseMotion &motion, bool &held, bool down) {
    if (down == held) return;
    held = down;
    motion.clicks.push_back(down);
}

// Soma os eventos do formato padrao (mesmos deslocamentos de keepReleases). 'button' = deslocamento do botao
// principal (12, ou 13 com os botoes invertidos no Windows).
inline void track(MouseMotion &motion, bool &held, const void *events, std::size_t stride, std::size_t count,
                  std::uint32_t button) {
    const auto *bytes = static_cast<const unsigned char *>(events);
    for (std::size_t i = 0; i < count; ++i) {
        std::uint32_t offset = 0;
        std::int32_t value = 0;
        std::memcpy(&offset, bytes + i * stride, sizeof(offset));
        std::memcpy(&value, bytes + i * stride + sizeof(offset), sizeof(value));
        if (offset == 0)
            motion.dx += value;
        else if (offset == 4)
            motion.dy += value;
        else if (offset == 8)
            motion.wheel += value;
        else if (offset == button)
            press(motion, held, (value & 0x80) != 0);
    }
}

// ---- teclado (codigos DIK do DirectInput = posicao fisica da tecla)

constexpr std::size_t kKeyCount = 256;
constexpr std::uint8_t kKeyLeftCtrl = 0x1D, kKeyRightCtrl = 0x9D, kKeyLeftShift = 0x2A, kKeyRightShift = 0x36,
                       kKeyLeftAlt = 0x38, kKeyRightAlt = 0xB8;

// Codigo DIK a partir do que o Windows devolve para a tecla virtual (MAPVK_VK_TO_VSC_EX). Setas e o bloco
// Insert..PgDn chegam sem o prefixo E0, com o codigo do teclado numerico: quem poe o E0 e a tecla virtual.
inline std::uint8_t dikCode(int virtualKey, std::uint32_t scan) {
    const bool navigation = (virtualKey >= 0x21 && virtualKey <= 0x28) || // PgUp..Down (VK_PRIOR..VK_DOWN)
                            virtualKey == 0x2D || virtualKey == 0x2E;     // VK_INSERT, VK_DELETE
    if ((scan & 0xFF) == 0) return 0;
    const bool extended = navigation || (scan >> 8) != 0;
    return static_cast<std::uint8_t>((scan & 0x7F) | (extended ? 0x80 : 0));
}

// A tecla do atalho (e a gemea no teclado numerico). 0 = nenhuma.
struct GuardedCombo {
    std::uint8_t key = 0, twin = 0;
    bool ctrl = false, shift = false, alt = false;
};

// Modificadores apertados agora, um por tecla fisica (mesma ordem de kModifierKeys).
constexpr std::array<std::uint8_t, 6> kModifierKeys{kKeyLeftCtrl,   kKeyRightCtrl, kKeyLeftShift,
                                                    kKeyRightShift, kKeyLeftAlt,   kKeyRightAlt};
using Modifiers = std::array<bool, kModifierKeys.size()>;

// Esconde do jogo a tecla do atalho (quando apertada com o modificador) e as teclas seguradas por hold()
// ate serem soltas (ex.: o Esc que fechou o painel). Os "soltou" sempre passam.
class KeyGuard {
public:
    // Atalho sem Ctrl/Alt nao e escondido: a tecla sozinha continua sendo do jogo.
    void setCombo(const GuardedCombo &combo) { combo_ = combo; }
    void hold(std::uint8_t key) { held_[key] = true; }

    // Estado imediato do teclado (GetDeviceState, 256 bytes).
    void filterState(unsigned char *keys) {
        Modifiers now{};
        for (std::size_t i = 0; i < now.size(); ++i)
            now[i] = (keys[kModifierKeys[i]] & 0x80) != 0;
        for (std::size_t key = 0; key < kKeyCount; ++key) {
            const bool down = (keys[key] & 0x80) != 0;
            if (down && (held_[key] || isCombo(key, now))) {
                held_[key] = true; // soltar o Ctrl antes do "A" nao deixa o "A" passar
                keys[key] = 0;
            } else if (!down) {
                held_[key] = false;
            }
        }
    }

    // Eventos (GetDeviceData). 'now' = modificadores no momento da leitura; consume = false em DIGDD_PEEK.
    // Devolve quantos eventos sobraram, juntos no comeco do vetor.
    std::size_t filterEvents(void *events, std::size_t stride, std::size_t count, const Modifiers &now,
                             bool consume) {
        auto *bytes = static_cast<unsigned char *>(events);
        Modifiers mods = stateAtStart(bytes, stride, count, now);
        std::array<bool, kKeyCount> held = held_;
        std::size_t kept = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t key = keyOf(bytes + i * stride);
            const bool down = isDown(bytes + i * stride);
            for (std::size_t m = 0; m < mods.size(); ++m)
                if (kModifierKeys[m] == key) mods[m] = down;
            if (!down)
                held[key] = false;
            else if (held[key] || isCombo(key, mods))
                continue;
            if (kept != i) std::memmove(bytes + kept * stride, bytes + i * stride, stride);
            ++kept;
        }
        if (consume) held_ = held;
        return kept;
    }

private:
    static std::uint8_t keyOf(const unsigned char *event) {
        std::uint32_t offset = 0;
        std::memcpy(&offset, event, sizeof(offset));
        return static_cast<std::uint8_t>(offset & 0xFF);
    }
    static bool isDown(const unsigned char *event) {
        std::uint32_t value = 0;
        std::memcpy(&value, event + sizeof(std::uint32_t), sizeof(value));
        return (value & 0x80) != 0;
    }

    // A leitura pode trazer o Ctrl sendo solto depois do "A": o primeiro evento de cada modificador diz como
    // ele estava antes; sem evento, vale o estado de agora. Assim nada fica "preso" de uma leitura para
    // outra.
    static Modifiers stateAtStart(const unsigned char *bytes, std::size_t stride, std::size_t count,
                                  const Modifiers &now) {
        Modifiers start = now;
        for (std::size_t m = 0; m < start.size(); ++m) {
            for (std::size_t i = 0; i < count; ++i) {
                if (keyOf(bytes + i * stride) != kModifierKeys[m]) continue;
                start[m] = !isDown(bytes + i * stride);
                break;
            }
        }
        return start;
    }

    bool isCombo(std::size_t key, const Modifiers &mods) const {
        if (key == 0 || (key != combo_.key && key != combo_.twin)) return false;
        if (!combo_.ctrl && !combo_.alt) return false;
        const bool ctrl = mods[0] || mods[1], shift = mods[2] || mods[3], alt = mods[4] || mods[5];
        return ctrl == combo_.ctrl && shift == combo_.shift && alt == combo_.alt;
    }

    GuardedCombo combo_;
    std::array<bool, kKeyCount> held_{};
};

} // namespace tc::input

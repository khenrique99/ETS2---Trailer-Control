#pragma once
// Para onde vai o desvio que alguem gravou no comeco de uma funcao (so para o log). Reconhece os saltos que
// os ganchos costumam usar em x64. Sem Windows: testado em tests.cpp.

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace tc::hookplan {

struct Jump {
    enum class Kind {
        None,
        Direct,  // 'address' e o destino
        Indirect // 'address' guarda o destino (8 bytes)
    };
    Kind kind = Kind::None;
    std::uint64_t address = 0;
};

// code = os primeiros 'size' bytes que estao no endereco 'at'.
inline Jump decodeJump(const unsigned char *code, std::size_t size, std::uint64_t at) {
    auto relative = [&](std::size_t offset, std::size_t length) {
        std::int32_t rel = 0;
        std::memcpy(&rel, code + offset, sizeof(rel));
        return at + length + static_cast<std::uint64_t>(static_cast<std::int64_t>(rel));
    };
    if (size >= 5 && code[0] == 0xE9) return {Jump::Kind::Direct, relative(1, 5)};
    if (size >= 2 && code[0] == 0xEB) {
        const auto rel = static_cast<std::int8_t>(code[1]);
        return {Jump::Kind::Direct, at + 2 + static_cast<std::uint64_t>(static_cast<std::int64_t>(rel))};
    }
    if (size >= 6 && code[0] == 0xFF && code[1] == 0x25) return {Jump::Kind::Indirect, relative(2, 6)};
    if (size >= 12 && code[0] == 0x48 && code[1] == 0xB8 && code[10] == 0xFF && code[11] == 0xE0) {
        std::uint64_t target = 0; // mov rax, destino; jmp rax
        std::memcpy(&target, code + 2, sizeof(target));
        return {Jump::Kind::Direct, target};
    }
    return {};
}

} // namespace tc::hookplan

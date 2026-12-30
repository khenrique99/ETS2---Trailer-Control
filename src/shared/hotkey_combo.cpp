#include "shared/hotkey_combo.h"

#include <windows.h>

#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>

namespace tc::hotkey {

namespace {

int keyNameToVk(const std::string &upper) {
    static const std::map<std::string, int> named = {
        {"LEFT", VK_LEFT},         {"RIGHT", VK_RIGHT},    {"UP", VK_UP},           {"DOWN", VK_DOWN},
        {"HOME", VK_HOME},         {"END", VK_END},        {"INSERT", VK_INSERT},   {"DELETE", VK_DELETE},
        {"PGUP", VK_PRIOR},        {"PGDN", VK_NEXT},      {"SPACE", VK_SPACE},     {"ENTER", VK_RETURN},
        {"TAB", VK_TAB},           {"BACKSPACE", VK_BACK}, {"MINUS", VK_OEM_MINUS}, {"-", VK_OEM_MINUS},
        {"NUMMINUS", VK_SUBTRACT}, {"PLUS", VK_OEM_PLUS},  {"NUMPLUS", VK_ADD},
    };
    if (auto it = named.find(upper); it != named.end()) return it->second;
    if (upper.size() == 1) {
        const char c = upper[0];
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c;
    }
    if (upper.size() >= 2 && upper[0] == 'F') {
        const int n = std::atoi(upper.c_str() + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (upper.rfind("NUMPAD", 0) == 0 && upper.size() == 7) {
        const int n = upper[6] - '0';
        if (n >= 0 && n <= 9) return VK_NUMPAD0 + n;
    }
    return 0;
}

std::string normalized(const std::string &part) {
    const auto b = part.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    std::string out = part.substr(b, part.find_last_not_of(" \t\r\n") - b + 1);
    for (char &c : out)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

} // namespace

bool parse(const std::string &text, Combo &out) {
    Combo c;
    std::stringstream ss(text);
    std::string part;
    while (std::getline(ss, part, '+')) {
        const std::string p = normalized(part);
        if (p == "CTRL")
            c.ctrl = true;
        else if (p == "SHIFT")
            c.shift = true;
        else if (p == "ALT")
            c.alt = true;
        else
            c.vk = keyNameToVk(p);
    }
    if (!c.vk) return false;
    out = c;
    return true;
}

} // namespace tc::hotkey

#pragma once
#include <cstring>

// Only the explicit private host mode takes over from sv_password. The
// normal L4D2 password dialog can stall after OK (Source-1-Games #3416).
namespace campaign {
class Invite {
    char code[21]{};
public:
    bool arm(const char* value) {
        if (!value) return false;
        const auto n = std::strlen(value);
        if ((n != 16 && n != 20) || std::strspn(value, "0123456789abcdef") != n)
            return false;
        std::memcpy(code, value, n+1);
        return true;
    }
    bool armed() const { return code[0] != 0; }
    const char* lock() const { return code; }
    bool accepts(const char* value) const {
        if (!armed() || !value || std::strlen(value) != std::strlen(code)) return false;
        unsigned mismatch = 0;
        for (unsigned i = 0; code[i]; ++i) mismatch |= code[i] ^ value[i];
        return mismatch == 0;
    }
};
}

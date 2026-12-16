#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <cstring>
#include "campaign.hpp"

namespace steam550 {
// Steam Win32 client 26770911 and SRCDS 26770943 (2.2.4.3) share these
// engine, server and cvar binaries. Fail closed after a game update.
constexpr char engineHash[] = "D451800729322F25BFC65D58A408EDB4F4243A8EA8C26FABCCBBA4BC7ECC1DB3";
constexpr char serverHash[] = "6C543884961F87B8A86CEBFC980EABC8501B63387397F1EE583D9E32CECC9950";
constexpr char cvarHash[]   = "37D0C98DDFE7FA199D741DFC24526EB435F71F66D2D0E3D0500C4C1BE33CB6C5";
constexpr char clientHash[] = "4D01ED9FB856D57CE549B8587C386F361083EE581B001295FAC0EFF4C835D52D";
constexpr char vguiHash[]   = "3188733E5CB87A2C72E616160E7C5298DA065DCAA3248021F4ABD5694EB701C1";
constexpr char dedicatedHash[] = "CAE991B4CCF7AA94DF2B057DBC252FDB5FBE6ABDE90FCE051744AA1F2175F6B4";
constexpr char srcdsHash[] = "ACF716595C71B47913E86E5E33F07DEEB9EC6C8E08265CC6F18E9AE371230CD7";
constexpr char steamApiHash[] = "25A1975363E587F7C64EEE7CF2FDCB02EB7511E178F1AE0B38783322A2BD6339";

inline bool verified(HMODULE module, const char* expected) {
    wchar_t path[MAX_PATH];
    if (!module) return false;
    const auto n = GetModuleFileNameW(module, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return false;

    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    BYTE buffer[32768], digest[32];
    while (ok) {
        DWORD bytes = 0;
        ok = ReadFile(file, buffer, sizeof buffer, &bytes, nullptr) != FALSE;
        if (!ok || !bytes) break;
        ok = BCryptHashData(hash, buffer, bytes, 0) == 0;
    }
    ok = ok && BCryptFinishHash(hash, digest, sizeof digest, 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(file);
    if (!ok) return false;
    constexpr char digits[] = "0123456789ABCDEF";
    for (int i = 0; i != 32; ++i) {
        if (digits[digest[i] >> 4] != expected[i*2] ||
            digits[digest[i] & 15] != expected[i*2+1]) return false;
    }
    return true;
}

inline int requestedPlayers(bool& hudOnly, bool& privateHost) {
    hudOnly = false;
    int count = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return 0;
    int players = campaign::defaultPlayers;
    bool feature = false, localPlugins = false;
    for (int i = 1; i < count; ++i) {
        if (!wcscmp(args[i], L"-campaign6")) feature = true;
        if (!wcscmp(args[i], L"-insecure")) localPlugins = true;
        if (!wcscmp(args[i], L"-c6private")) privateHost = true;
        if (!wcscmp(args[i], L"-c6hudonly")) hudOnly = true;
        if (!wcscmp(args[i], L"-c6players")) {
            players = campaign::parsePlayers(i + 1 < count ? args[++i] : nullptr);
            if (!players) break;
        }
    }
    LocalFree(args);
    return feature && localPlugins ? players : 0;
}
} // namespace steam550

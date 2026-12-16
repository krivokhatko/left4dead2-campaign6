#pragma once
#include "build.hpp"

namespace srcds {
// On Windows SRCDS 26770943 with the desktop Steam client running,
// the game-server pipe can close while the server process's separate
// client context survives into DLL teardown. The stock server then aborts
// in Steam's crashhandler.dll. Use the Steamworks API while it is still
// loaded, not from DllMain. This never runs in the player's process.
class SteamExit {
    using Pipe = int (__cdecl*)();
    using Shutdown = void (__cdecl*)();
    HMODULE api = nullptr;
    Pipe server = nullptr, client = nullptr;
    Shutdown release = nullptr;

    template<class T>
    bool get(const char* name, T& function) {
        const auto p = GetProcAddress(api,name);
        std::memcpy(&function,&p,sizeof p);
        return p != nullptr;
    }
public:
    bool started = false;

    bool bind() {
        started = false;
        api = GetModuleHandleW(L"steam_api.dll");
        return steam550::verified(api,steam550::steamApiHash) &&
            get("SteamGameServer_GetHSteamPipe",server) &&
            get("SteamAPI_GetHSteamPipe",client) &&
            get("SteamAPI_Shutdown",release);
    }
    bool finish(bool mapEnded) {
        if (!started || !mapEnded || api != GetModuleHandleW(L"steam_api.dll")) return false;
        started = false;
        // SRCDS owns normal game-server shutdown. Don't call it twice or
        // tear down a client while the game server is still using Steam.
        if (server() != 0 || client() == 0) return false;
        release();
        return client() == 0;
    }
};
} // namespace srcds

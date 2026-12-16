#pragma once
#include "campaign.hpp"
#include "source.hpp"
#include <array>
#ifndef __linux__
#include <intrin.h>
#endif

namespace campaign6 {
// RestoreTransitionedSurvivorBots iterates the saved bots but stops spawning
// them once CCSTeam::GetNumPlayers reaches four. Change only this comparison
// on the survivor team. The Director remains responsible for identity, gear,
// health, death, placement and handoff to a connecting player.
class Checkpoint {
    using Table = source::Table;
    using GetTeam = Table* (*)(int);
#ifdef __linux__
    static constexpr int prefix = 2, methods = 222, index = 213;
    static constexpr unsigned getTeam = 0x829e90, teamTable = 0xc5f248;
    static constexpr unsigned countMethod = 0x829370, restoreCaller = 0x8e7eda;
    static constexpr unsigned directorPointer = 0xff0f08, inTransition = 0x862880;
    using Transition = bool (*)(void*);
    using Count = int (*)(void*);
#else
    static constexpr int prefix = 1, methods = 221, index = 212;
    static constexpr unsigned getTeam = 0x1eb1c0, teamTable = 0x6630cc;
    static constexpr unsigned countMethod = 0x1eaf80, restoreCaller = 0x2b9e40;
    static constexpr unsigned directorPointer = 0x83b1b8, inTransition = 0x25bee0;
    using Transition = bool (__thiscall*)(void*);
    using Count = int (__thiscall*)(void*);
#endif
    // One plugin instance, one server and one survivor team per map.
    inline static Count originalCount = nullptr;
    inline static void* restoreSite = nullptr;
    inline static int capacity = 0;
    GetTeam team = nullptr;
    void** director = nullptr;
    Transition busy = nullptr;
    Table original = nullptr;
    std::array<void*,prefix+methods> local{};

    // The return address identifies the one check immediately after the
    // virtual call. Every other caller, including the HUD and team iteration,
    // must see the real number of players. Never change the team vector.
#ifdef __linux__
    __attribute__((noinline)) static int count(void* self) {
        auto* caller = __builtin_return_address(0);
#else
    __declspec(noinline) static int __fastcall count(void* self) {
        auto* caller = _ReturnAddress();
#endif
        return campaign::checkpointCount(originalCount(self), capacity, caller == restoreSite);
    }
public:
    bool bind(unsigned char* server) {
        team = reinterpret_cast<GetTeam>(server + getTeam);
        director = reinterpret_cast<void**>(server + directorPointer);
        busy = reinterpret_cast<Transition>(server + inTransition);
        original = reinterpret_cast<Table>(server + teamTable);
        if (original[index] != server + countMethod) return false;
        originalCount = reinterpret_cast<Count>(original[index]);
        restoreSite = server + restoreCaller;
        return true;
    }
    bool transitioning() const {
        return !*director || busy(*director);
    }
    bool install(int players) {
        auto* survivor = team(2);
        if (!survivor || *survivor != original) return false;
        capacity = players;
        std::memcpy(local.data(), original-prefix, sizeof local);
        local[prefix+index] = reinterpret_cast<void*>(&count);
        *survivor = local.data()+prefix;
        return true;
    }
    void restore() {
        // Re-query the team: shutdown can already have destroyed the entity.
        auto* survivor = team(2);
        if (survivor && *survivor == local.data()+prefix) *survivor = original;
    }
};
} // namespace campaign6

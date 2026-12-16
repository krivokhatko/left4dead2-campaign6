#pragma once
#include <cstring>
#include <cwchar>

namespace campaign {
constexpr int vanilla = 4;
constexpr int defaultPlayers = 6;

inline int parsePlayers(const wchar_t* value) {
    if (value && !std::wcscmp(value, L"3")) return 3;
    if (value && !std::wcscmp(value, L"5")) return 5;
    if (value && !std::wcscmp(value, L"6")) return 6;
    return 0;
}

inline bool supported(const char* mode) {
    return mode && std::strcmp(mode, "coop") == 0;
}

// Only the saved-bot loop tests "team size < 4" instead of survivor_limit.
// Stop at the requested size for a trio, or allow extra records for larger teams.
inline int checkpointCount(int count, int capacity, bool restoringBot) {
    if (!restoringBot) return count;
    if (count < vanilla && count >= capacity) return vanilla;
    if (count >= vanilla && count < capacity) return vanilla - 1;
    return count;
}

// Only the listen host owns a local slot. On SRCDS, even the first client
// can arrive as a spectator or reconnect to a vacated bot.
inline bool remotePlayer(bool dedicated, int slot, bool bot) {
    return !bot && (dedicated || slot != 1);
}

struct Roster {
    int humans = 0;
    int survivors = 0;
    int bots = 0;
    int alive = 0;
    int liveBots = 0;
    unsigned characters = 0;
    unsigned repeated = 0;
    bool changing = false;

    void player(bool fake, int team, bool dead, int character = -1) {
        if (!fake) ++humans;
        if (team != 2) return;
        ++survivors;           // A dead player still owns their slot.
        if (fake) ++bots;
        if (!dead) ++alive;
        if (fake && !dead) ++liveBots;
        if (character >= 0 && character < 8) {
            const auto bit = 1u << character;
            repeated |= characters & bit;
            characters |= bit;
        } else changing = true;
    }
    bool operator==(const Roster& r) const {
        return humans == r.humans && survivors == r.survivors &&
               bots == r.bots && alive == r.alive && liveBots == r.liveBots &&
               characters == r.characters && repeated == r.repeated && changing == r.changing;
    }
};

// A missed takeover is not the same as a player who joined and went idle.
struct Arrival {
    int id = -1;
    int waited = 0;
    int liveBots = 0;
    bool played = false;

    const char* poll(int user, int team, const Roster& roster, bool canIssue = true) {
        if (id != user) *this = Arrival{user};
        if (team >= 2) played = true;
        if (played) return nullptr;
        // A rescue or a disconnect can make another bot available. Retry
        // only on a new opportunity, never continuously against the same bot.
        if (waited == 22 && roster.liveBots > liveBots) waited = 0;
        liveBots = roster.liveBots;
        if (!roster.bots || !canIssue || waited == 22) return nullptr;
        ++waited;
        if (waited == 8) return "jointeam 2";
        // L4D2 stages a takeover on the spectator team. spec_next is
        // the game's normal confirmation for a waiting human.
        if (waited == 14 || waited == 22)
            return team == 1 ? "spec_next" : "jointeam 2";
        return nullptr;
    }
};

// Only extend a settled stock team. Never queue two additions from one sample:
// team changes, chapter transitions and the director can also supply a bot.
class Fill {
    Roster previous{};
    int stable = 0;
    int attempts = 0;
    bool initial = true;
public:
    bool poll(Roster r, int capacity) {
        if (!(previous == r)) {
            if (r.survivors != previous.survivors || !r.alive || !r.humans) attempts = 0;
            if (r.survivors >= capacity ||
                (previous.survivors > vanilla && r.survivors < previous.survivors)) initial = false;
            previous = r;
            stable = 0;
        }
        if (r.changing || r.survivors < vanilla || r.survivors >= capacity ||
            r.survivors == r.bots || !r.alive || attempts >= 3) return false;
        // The Director's checkpoint restore has its own guard. On a fresh
        // healthy roster wait two samples per new slot; keep the longer
        // settling period for retries, disconnects and partial wipes.
        const bool quick = initial && !attempts && r.alive == r.survivors;
        if (++stable < (quick ? 2 : 6)) return false;
        stable = 0;
        ++attempts;
        return true;
    }
};
} // namespace campaign

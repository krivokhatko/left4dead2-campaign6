#pragma once
#include "campaign.hpp"
#include "source.hpp"
#include <initializer_list>

namespace campaign {
// The four playable character numbers are relative to the campaign cast.
// On original campaigns, e.g. Louis is 2, but his alternate ID is 7.
// A repeated model is tolerable; a repeated ID confuses character lookups.
enum class Cast { Sequel, Original, Passing };
inline Cast castFor(const char* map) {
    if (!std::strncmp(map, "c6m", 3)) return Cast::Passing;
    for (auto prefix : {"c7m","c8m","c9m","c10m","c11m","c12m","c14m"})
        if (!std::strncmp(map, prefix, std::strlen(prefix))) return Cast::Original;
    return Cast::Sequel;
}

struct Identity {
    int id;
    const char *name, *model;
};

inline Identity identity(Cast cast, int id) {
    static constexpr Identity sequel[] = {
        {0,"Nick","models/survivors/survivor_gambler.mdl"},
        {1,"Rochelle","models/survivors/survivor_producer.mdl"},
        {2,"Coach","models/survivors/survivor_coach.mdl"},
        {3,"Ellis","models/survivors/survivor_mechanic.mdl"}
    };
    static constexpr Identity original[] = {
        {0,"Bill","models/survivors/survivor_namvet.mdl"},
        {1,"Zoey","models/survivors/survivor_teenangst.mdl"},
        {2,"Louis","models/survivors/survivor_manager.mdl"},
        {3,"Francis","models/survivors/survivor_biker.mdl"}
    };
    if (id >= 0 && id < vanilla)
        return cast == Cast::Original ? original[id] : sequel[id];
    if (cast != Cast::Passing) {
        if (id == 5) return {5,original[1].name,original[1].model};
        if (id == 7) return {7,original[2].name,original[2].model};
    }
    return {-1,nullptr,nullptr};
}

inline Identity choose(const Roster& roster, Cast cast) {
    // A disconnect can leave a hole anywhere, not necessarily at the end.
    for (int i = 0; i < vanilla; ++i)
        if (!(roster.characters & (1u << i))) return identity(cast,i);
    // The Passing addresses its own team-4 actors by name. Never put those
    // identities on team 2 there, even in the chapters before the finale.
    if (cast == Cast::Passing)
        return identity(cast, (roster.repeated & (1u << 1)) ? 3 : 1);
    return identity(cast, (roster.characters & (1u << 5)) ? 7 : 5);
}
} // namespace campaign

namespace campaign6 {
class Survivors {
    using Create = void* (*)(const char*);
    Create create = nullptr;
    void* entities = nullptr;
    source::ConVar* precache = nullptr;
    int previous = 1;
    // Pinned SurvivorBot methods and CTerrorPlayer::m_survivorCharacter.
    // SetCharacter's slot delta is NOT the same as JoinTeam's.
#ifdef __linux__
    static constexpr int fromEdict = 5, joinTeam = 563, setModel = 28, setCharacter = 584;
    static constexpr unsigned characterOffset = 0x2ba0;
#else
    static constexpr int fromEdict = 4, joinTeam = 562, setModel = 27, setCharacter = 582;
    static constexpr unsigned characterOffset = 0x2bb4;
#endif
public:
    bool bind(unsigned char* game, source::Factory factory, void* cvars) {
        entities = factory("ServerGameEnts001", nullptr);
        precache = source::find(cvars,"precache_all_survivors");
        if (!entities || !precache) return false;
#ifdef __linux__
        create = reinterpret_cast<Create>(game + 0x87d490);
        auto table = reinterpret_cast<source::Table>(game + 0xcf9de8);
        return table[joinTeam] == game + 0x9b9e40 && table[setModel] == game + 0x7b0a50 &&
               table[setCharacter] == game + 0x98a870;
#else
        create = reinterpret_cast<Create>(game + 0x25d050);
        auto table = reinterpret_cast<source::Table>(game + 0x6b0e94);
        return table[joinTeam] == game + 0x312890 && table[setModel] == game + 0x16e0f0 &&
               table[setCharacter] == game + 0x316600;
#endif
    }
    void prepare() {
        previous = precache->value;
        precache->set(1);
    }
    void restore() {
        if (precache && precache->value == 1) precache->set(previous);
        precache = nullptr;
    }
    unsigned char* entity(source::Edict* edict) const {
        return source::call<fromEdict,unsigned char*>(entities,edict);
    }
    int* characterField(source::Edict* edict) const {
        auto* player = entity(edict);
        return player ? reinterpret_cast<int*>(player + characterOffset) : nullptr;
    }
    int character(source::Edict* edict) const {
        const auto* id = characterField(edict);
        return id ? *id : -1;
    }
    void assign(void* player, const campaign::Identity& who) const {
        source::call<setModel,void>(player,who.model);
        source::call<setCharacter,void>(player,who.id);
    }
    void replace(source::Edict* edict, const campaign::Identity& who) const {
        if (auto* player = source::call<fromEdict,void*>(entities,edict)) assign(player,who);
    }
    bool add(const campaign::Identity& who) const {
        using source::call;
        auto* bot = create(who.name);
        if (!bot || !call<joinTeam,bool>(bot, 2, who.id, false)) return false;
        // JoinTeam chooses randomly from 0..3 when the cast is full, even
        // with an explicit preference.
        assign(bot,who);
        return true;
    }
};
} // namespace campaign6

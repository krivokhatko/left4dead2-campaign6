#pragma once
#include "survivors.hpp"
#include <array>

namespace campaign6 {
// Death models carry a character number, not a player handle. In original
// campaigns GetPlayerByCharacter converts even the *extra* 5/7 to 1/2.
// In The Passing two teammates really do share the same number.
inline int revivalKey(campaign::Cast cast, int id) {
    if (cast == campaign::Cast::Original) {
        if (id == 5) return 1;
        if (id == 7) return 2;
    }
    if (cast == campaign::Cast::Passing && (id == 1 || id == 3)) return id;
    return -1;
}

// Make just the selected body owner match the game's lookup for the
// duration of one synchronous item method. No model, network notification
// or team change. Never assign a scripted Passing actor (5, 6, 7).
class RevivalLookup {
    struct Change { int* field; int before; };
    Change changes[32]{};
    int count = 0;
public:
    RevivalLookup() = default;
    RevivalLookup(const RevivalLookup&) = delete;
    RevivalLookup& operator=(const RevivalLookup&) = delete;
    void select(int* field, bool owner, int key, int id) {
        if (!field || key < 0 || (!owner && *field != key)) return;
        const int value = owner ? key : (id == key ? 4 : id);
        if (*field == value) return;
        changes[count++] = {field,*field};
        *field = value;
    }
    ~RevivalLookup() {
        while (count) {
            const auto& change = changes[--count];
            *change.field = change.before;
        }
    }
};

class Defib {
    using Table = source::Table;
    using Cast = campaign::Cast;
#ifdef __linux__
    static constexpr int delta = 1, prefix = 2, methods = 458;
    static constexpr int start = 451, check = 455, finish = 456;
    static constexpr unsigned itemTable = 0xc2dfc8, bodyTable = 0xd0b728;
    static constexpr unsigned startRva = 0x5318c0, checkRva = 0x531e30, finishRva = 0x531a30;
    static constexpr unsigned teleportRva = 0x613980, handleRva = 0x3d05d0;
#define C6_ITEM_SELF void* item
#define C6_ITEM_METHOD
#define C6_ITEM_CALLBACK
#else
    static constexpr int delta = 0, prefix = 1, methods = 456;
    static constexpr int start = 449, check = 453, finish = 454;
    static constexpr unsigned itemTable = 0x6c4514, bodyTable = 0x69596c;
    static constexpr unsigned startRva = 0x3d30c0, checkRva = 0x3d31b0, finishRva = 0x3d3290;
    static constexpr unsigned teleportRva = 0x71e00, handleRva = 0x2c080;
#define C6_ITEM_SELF void* item, void*
#define C6_ITEM_METHOD __thiscall
#define C6_ITEM_CALLBACK __fastcall
#endif
    using Start = void (C6_ITEM_METHOD *)(void*,int,void*,void*,float);
    using Check = bool (C6_ITEM_METHOD *)(void*,void*,void*,int);
    using Finish = void (C6_ITEM_METHOD *)(void*,void*,void*);
    static constexpr int teleport = 118+delta, handle = 2+delta;
    static constexpr unsigned typeOffset = 0x17d8; // m_nCharacterType
    inline static Defib* active = nullptr;
    Cast cast = Cast::Sequel;
    void *tools = nullptr, *players = nullptr;
    const Survivors* survivors = nullptr;
    source::Edict* edicts = nullptr;
    int clients = 0;
    Table original = nullptr, body = nullptr;
    std::array<void*,prefix+methods> local{};
    // Do not index these by the dead player's slot: after a handoff that
    // slot can belong to a new bot while the first body still exists.
    struct Claim { unsigned ref; int user; };
    std::array<Claim,32> claims{};
    bool installed = false;

    static int character(void* entity) {
        return *reinterpret_cast<int*>(static_cast<unsigned char*>(entity)+typeOffset);
    }
    int owner(unsigned ref) const {
        for (const auto& claim : claims) if (claim.user && claim.ref == ref) return claim.user;
        return 0;
    }
    // Do not follow a stale slot, or let it resolve to the living twin.
    bool prepare(void* target, RevivalLookup& lookup) const {
        if (!target || *static_cast<Table*>(target) != body) return true;
        const int id = character(target), key = revivalKey(cast,id);
        if (key < 0) return true;
        const int user = owner(source::reference(target));
        if (!user) return false;
        bool found = false;
        for (int i = 1; i <= clients; ++i) {
            auto* info = survivor(i);
            if (!info) continue;
            const bool selected = source::call<1,int>(info) == user;
            auto* field = survivors->characterField(edicts+i);
            if (selected) {
                if (!field || *field != id || !source::call<12,bool>(info)) return false;
                found = true;
            }
            lookup.select(field,selected,key,id);
        }
        return found;
    }
    static void C6_ITEM_CALLBACK begin(C6_ITEM_SELF, int action, void* player, void* target, float duration) {
        RevivalLookup lookup;
        if (active->prepare(target,lookup))
            reinterpret_cast<Start>(active->original[start])(item,action,player,target,duration);
    }
    static bool C6_ITEM_CALLBACK continuing(C6_ITEM_SELF, void* player, void* target, int buttons) {
        RevivalLookup lookup;
        return active->prepare(target,lookup) &&
               reinterpret_cast<Check>(active->original[check])(item,player,target,buttons);
    }
    static void C6_ITEM_CALLBACK complete(C6_ITEM_SELF, void* player, void* target) {
        RevivalLookup lookup;
        if (active->prepare(target,lookup))
            reinterpret_cast<Finish>(active->original[finish])(item,player,target);
    }
#undef C6_ITEM_CALLBACK
#undef C6_ITEM_METHOD
#undef C6_ITEM_SELF

    void* survivor(int i) const {
        if (!edicts[i].occupied()) return nullptr;
        auto* info = source::call<0,void*>(players,edicts+i);
        return info && source::call<3,int>(info) == 2 ? info : nullptr;
    }
    void* first() const { return source::call<7+delta,void*>(tools); }
    void* next(void* entity) const { return source::call<8+delta,void*>(tools,entity); }
public:
    bool bind(unsigned char* server, void* serverTools) {
        tools = serverTools;
        original = reinterpret_cast<Table>(server+itemTable);
        body = reinterpret_cast<Table>(server+bodyTable);
        if (!tools || body[teleport] != server+teleportRva || body[handle] != server+handleRva ||
            original[start] != server+startRva || original[check] != server+checkRva ||
            original[finish] != server+finishRva) return false;
        std::memcpy(local.data(), original-prefix, sizeof local);
        local[prefix+start] = reinterpret_cast<void*>(&begin);
        local[prefix+check] = reinterpret_cast<void*>(&continuing);
        local[prefix+finish] = reinterpret_cast<void*>(&complete);
        return true;
    }
    void activate(Cast level, const Survivors& team, void* manager, source::Edict* list, int count) {
        if (level == Cast::Sequel) return;
        cast = level;
        players = manager;
        survivors = &team;
        edicts = list;
        clients = count;
        active = this;
    }
    void transfer(int from, int to) {
        for (auto& claim : claims) if (claim.user == from) claim.user = to;
    }
    void death(int user) {
        if (!active || user <= 0) return;
        for (int i = 1; i <= clients; ++i) {
            auto* info = survivor(i);
            if (!info || source::call<1,int>(info) != user) continue;
            const int id = survivors->character(edicts+i);
            if (revivalKey(cast,id) < 0) return;
            // The game creates the body BEFORE firing player_death. Resolve
            // it synchronously, even when two deaths occur in the same tick.
            void* fresh = nullptr;
            for (void* e = first(); e; e = next(e)) {
                if (*static_cast<Table*>(e) != body || character(e) != id || owner(source::reference(e))) continue;
                if (fresh) return; // ambiguous: never guess by proximity
                fresh = e;
            }
            if (!fresh) return;
            Claim* free = nullptr;
            for (auto& claim : claims) if (!claim.user) { free = &claim; break; }
            if (!free) return;
            *free = {source::reference(fresh),user};
            // Creation also copied the first matching character's location.
            source::Point origin{}, current{}, still{};
            auto* player = survivors->entity(edicts+i);
            if (player && origin.read(tools,player) && current.read(tools,fresh) &&
                origin.distanceSquared(current) > 1)
                source::call<teleport,void>(fresh, &origin, static_cast<void*>(nullptr), &still);
            refresh();
            return;
        }
    }
    void refresh() {
        if (!active) return;
        bool pending = false;
        for (const auto& claim : claims) if (claim.user) pending = true;
        if (!pending) return;
        std::array<bool,32> seen{};
        for (void* e = first(); e; e = next(e)) {
            auto& table = *static_cast<Table*>(e);
            if (table == original) {
                table = local.data()+prefix;
                installed = true;
            } else if (table == body) {
                const auto ref = source::reference(e);
                for (std::size_t i = 0; i < claims.size(); ++i)
                    if (claims[i].ref == ref) seen[i] = true;
            }
        }
        for (std::size_t i = 0; i < claims.size(); ++i) if (!seen[i]) claims[i] = {};
    }
    void restore() {
        if (!active) return;
        if (installed) {
            for (void* e = first(); e; e = next(e)) {
                auto& table = *static_cast<Table*>(e);
                if (table == local.data()+prefix) table = original;
            }
        }
        installed = false;
        claims = {};
        active = nullptr;
    }
};
} // namespace campaign6

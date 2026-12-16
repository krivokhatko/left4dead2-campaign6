#pragma once
#include "source.hpp"
#include "survivors.hpp"
#include <cstdio>
#include <cstring>

namespace finale {
// nullptr = not a stock finale. Only an explicitly empty prefix means
// unnamed Campaign seats. Crash Course also has four unnamed START points.
inline const char* groupFor(const char* name) {
    static constexpr struct { const char *map, *prefix; } stock[] = {
        {"c1m4_atrium", "train_survivor_pos"},
        {"c2m5_concert", "rescue_"},
        {"c3m4_plantation", "boat_survivor_pos"},
        {"c4m5_milltown_escape", ""},
        {"c5m5_bridge", "survivor_pos"},
        {"c6m3_port", "train_survivor_pos"},
        {"c7m3_port", "survivor_positions"},
        {"c8m5_rooftop", "helicopter_survivor_pos"},
        {"c9m2_lots", "truck_teleports"},
        {"c10m5_houseboat", "survivor"},
        {"c11m5_runway", "survivorPos_"},
        {"c12m5_cornfield", "survivorPos_rescue"},
        {"c13m4_cutthroatcreek", "survivor_pos"},
        {"c14m2_lighthouse", ""}
    };
    for (const auto& entry : stock)
        if (!std::strcmp(name, entry.map)) return entry.prefix;
    return nullptr;
}

inline bool matches(const char* group, const char* name, const char* mode) {
    if (!group || (*mode && std::strcmp(mode,"coop"))) return false;
    return *group ? !std::strncmp(name,group,std::strlen(group)) : !*name;
}

using source::Point;

// Divide the four seats into the two shortest pairs. This gives distinct
// midpoints both for rectangular cabins and the single row in Blood Harvest.
inline int partner(const Point (&p)[4]) {
    int best = 1;
    float cost = p[0].distanceSquared(p[1]) + p[2].distanceSquared(p[3]);
    for (int i = 2; i <= 3; ++i) {
        float candidate = p[0].distanceSquared(p[i]) + p[1].distanceSquared(p[5-i]);
        if (candidate < cost) {
            cost = candidate;
            best = i;
        }
    }
    return best;
}

// An existing extra is not a stock anchor. A partial spawn (or removal)
// must not lock the group at five or turn three originals plus one extra
// into a new four-point layout.
struct Group {
    void* anchors[6]{};
    int stock = 0;
    bool fifth = false, sixth = false, ambiguous = false;

    void original(void* seat) {
        if (stock < 4) anchors[stock] = seat;
        ++stock;
    }
    void extra(const char* order, void* seat = nullptr) {
        if (!std::strcmp(order,"5") && !fifth) { fifth = true; anchors[4] = seat; }
        else if (!std::strcmp(order,"6") && !sixth) { sixth = true; anchors[5] = seat; }
        else ambiguous = true;
    }
    int count() const { return ambiguous ? -1 : stock + fifth + sixth; }
    bool needsSeats(int capacity) const {
        return !ambiguous && stock == 4 && (capacity == 6 || (capacity == 5 && !sixth))
               && count() < capacity;
    }
};

// Preserve every distinct rescue assignment. The Director can also
// choose the same named point twice, or choose a START point (Crash
// Course). Never seat a player that it didn't already place in the outro.
struct Occupants {
    unsigned taken = 0;
    int count = 0, misplaced = 0;
    unsigned char* waiting[6]{};

    void record(int seat, unsigned char* player) {
        ++count;
        if (seat < 0 || (taken & (1u << seat))) {
            if (misplaced < 6) waiting[misplaced] = player;
            ++misplaced;
        } else taken |= 1u << seat;
    }
    bool canMove(int escaped, int capacity) const {
        return count == escaped && count <= capacity && capacity <= 6 && misplaced > 0;
    }
};

class Seats {
    // GCC emits an extra virtual destructor entry for CServerTools and
    // CBaseEntity. The SetKeyValue overload order also differs from MSVC.
#ifdef __linux__
    static constexpr int delta = 1, setString = 12;
    static constexpr unsigned positionOffset = 0xc19028;
    static constexpr unsigned assigned = 0x33a4, setPosition = 0x99fa70;
    using Position = void (*)(void*,void*);
#else
    static constexpr int delta = 0, setString = 13;
    static constexpr unsigned positionOffset = 0x68bf3c;
    static constexpr unsigned assigned = 0x33b8, setPosition = 0x317210;
    using Position = void (__thiscall*)(void*,void*);
#endif
    Position position = nullptr;
    void* tools = nullptr;
    void* positionTable = nullptr;
    const char* group = nullptr;
    Group find() const {
        using source::call;
        Group seats;
        for (auto* e = call<7+delta,void*>(tools); e; e = call<8+delta,void*>(tools, e)) {
            if (*static_cast<void**>(e) != positionTable) continue;
            char name[128]{};
            call<10+delta,bool>(tools,e,"targetname",name,int(sizeof name));
            if (!std::strcmp(name,"campaign6_rescue")) {
                char order[16]{};
                call<10+delta,bool>(tools,e,"Order",order,int(sizeof order));
                seats.extra(order,e);
            } else {
                char mode[64]{};
                call<10+delta,bool>(tools,e,"GameMode",mode,int(sizeof mode));
                if (matches(group,name,mode)) seats.original(e);
            }
        }
        return seats;
    }
    void add(void* anchor, Point p, const char* order) const {
        using source::call;
        auto* seat = call<14+delta,void*>(tools, "info_survivor_position");
        if (!seat) return;
        char origin[96];
        std::snprintf(origin, sizeof origin, "%.2f %.2f %.2f", p.x, p.y, p.z);
        call<setString,bool>(tools, seat, "origin", origin);
        call<setString,bool>(tools, seat, "Order", order);
        call<setString,bool>(tools, seat, "targetname", "campaign6_rescue");
        call<15+delta,void>(tools, seat); // DispatchSpawn
        // CBaseEntity::SetParent maintains the world offset even as the
        // map moves an existing rescue point with a vehicle or attachment.
        call<37+delta,void>(seat, anchor, -1);
    }
public:
    bool level(const char* map) {
        group = groupFor(map);
        return group != nullptr;
    }
    void bind(void* serverTools, unsigned char* server) {
        tools = serverTools;
        positionTable = server + positionOffset; // CSurvivorPosition
        position = reinterpret_cast<Position>(server + setPosition);
    }
    // Called once on the frame after finale_vehicle_leaving. On No Mercy
    // the two Zoeys and two Louises otherwise share two named positions.
    // Never infer an escape from team membership or move a left-behind bot.
    int reseat(unsigned char* const* team, int count, int escaped, int capacity) const {
        if (!tools || !group || escaped < 2 || escaped > capacity) return 0;
        const auto seats = find();
        if (seats.stock != 4 || !seats.fifth || seats.count() != capacity) return 0;
        Occupants occupants;
        for (auto* e = source::call<7+delta,void*>(tools); e; e = source::call<8+delta,void*>(tools,e)) {
            if (*static_cast<void**>(e) != positionTable) continue;
            const auto ref = source::reference(e);
            int seat = -1;
            for (int j = 0; j < capacity; ++j)
                if (seats.anchors[j] == e) seat = j;
            for (int i = 0; i < count; ++i) {
                if (*reinterpret_cast<const unsigned*>(team[i]+assigned) == ref)
                    occupants.record(seat,team[i]);
            }
        }
        if (!occupants.canMove(escaped,capacity)) return 0;
        int moved = 0;
        for (int j = 0; j < capacity && moved < occupants.misplaced; ++j)
            if (!(occupants.taken & (1u << j)))
                position(occupants.waiting[moved++],seats.anchors[j]);
        return moved;
    }
    // Wait until the map has removed non-Campaign spawn groups. Never
    // change an unexpected layout, and never create another pair on top.
    int extend(int capacity) const {
        if (!tools || !group) return -1;
        const auto seats = find();
        if (!seats.needsSeats(capacity)) return seats.count();
        Point p[4]{};
        for (int i = 0; i < 4; ++i)
            if (!p[i].read(tools,seats.anchors[i])) return -1;
        const int b = partner(p);
        const int c = b == 1 ? 2 : 1;
        const int d = 6-b-c;
        if (!seats.fifth) add(seats.anchors[0], p[0].midpoint(p[b]), "5");
        if (capacity == 6 && !seats.sixth) add(seats.anchors[c], p[c].midpoint(p[d]), "6");
        return find().count();
    }
};
} // namespace finale

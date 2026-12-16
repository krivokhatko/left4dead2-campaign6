#pragma once
#include "tick.hpp"
#include <array>

namespace hud {
// Additional native survivor rows for the L4D2 Tab scoreboard.
inline BYTE* survivorPanel(BYTE* base, BYTE* parent, int i, unsigned style) {
    using Allocate = void* (__cdecl*)(int);
    using Construct = BYTE* (__thiscall*)(void*,void*,const char*,const char*);
    auto* mem = reinterpret_cast<Allocate>(base+0x11d0)(0x1e8);
    if (!mem) return nullptr;
    // The constructor retains the resource name. Use the game's own string.
    return reinterpret_cast<Construct>(base+0x2e4580)(mem,parent,
        i ? "Survivor6" : "Survivor5",reinterpret_cast<const char*>(base+style));
}

// L4D2 builds just one KeyValues record per character. Match their
// player indices, then create short-lived records for the missing players.
// Do not extend the game's four-element arrays or assume a bot sort order.
class Scoreboard {
    using PanelPtr = BYTE*;
    void *panels = nullptr, *vgui = nullptr;
    PanelPtr base = nullptr;
    std::array<Handle,2> extra{};
    int shown = 0;

    PanelPtr resolveRow(Handle h, unsigned table) const {
        if (!h) return nullptr;
        auto p = source::call<16,Panel>(vgui,h);
        if (!p) return nullptr;
        auto* panel = source::call<39,PanelPtr>(reinterpret_cast<void*>(p)); // VPanel::Client
        return panel && field<void*>(panel,0) == base+table ? panel : nullptr;
    }
    PanelPtr find() {
        using Viewport = void* (__cdecl*)();
        auto* view = reinterpret_cast<Viewport>(base+0x1e0630)();
        auto* p = view ? source::call<5,PanelPtr>(view,"scores") : nullptr;
        if (!p || field<void*>(p,0) != base+0x5d959c ||
            field<void*>(p,-0x17c) != base+0x5d95dc) return nullptr;
        return p-0x17c;
    }
    PanelPtr create(PanelPtr parent, int i, int w, int h) {
        auto* row = survivorPanel(base,parent,i,0x5d9b0c);
        if (!row) return nullptr;
        auto p = source::call<0,Panel>(row);
        extra[i] = source::call<15,Handle>(vgui,p);
        source::call<4,void>(panels,p,w,h);
        source::call<8,void>(panels,p,1);
        source::call<66,void>(row,true,true);
        return row;
    }
    bool populate(PanelPtr row, int id) const {
        using Entity = PanelPtr (__cdecl*)(int);
        using Allocate = void* (__cdecl*)(int);
        using Init = void* (__thiscall*)(void*,const char*,void*,void*);
        using Set = void (__thiscall*)(void*,const char*,int);
        using SetText = void (__thiscall*)(void*,const char*,const char*);
        using Release = void (__thiscall*)(void*);
        using Value = int (__thiscall*)(void*,int);
        using Buffer = float (__thiscall*)(void*);
        auto* resource = field<PanelPtr>(base,0x72e700);
        auto* player = reinterpret_cast<Entity>(base+0x1acd50)(id);
        if (!resource || !player || !source::call<143,bool>(player) ||
            source::call<79,int>(player) != 2) return false;
        // The row understands all eight portraits. Masking to two bits
        // turns Zoey and Louis into Rochelle and Ellis on sequel maps.
        const int character = field<int>(player,0x1c8c);
        if (character < 0 || character > 7) return false;
        auto* stats = resource+0x638;
        auto* mem = reinterpret_cast<Allocate>(base+0x3d5120)(0x2c);
        if (!mem) return false;
        auto* kv = reinterpret_cast<Init>(base+0x3d51a0)(mem,"data",nullptr,nullptr);
        auto set = reinterpret_cast<Set>(base+0x3d6040);
        const bool alive = !field<BYTE>(player,0x147);
        set(kv,"playerIndex",id);
        set(kv,"isScoreboard",1);
        set(kv,"character",character);
        set(kv,"health",source::call<14,int>(stats,id));
        set(kv,"healthbuffer",int(reinterpret_cast<Buffer>(base+0x252310)(player)));
        set(kv,"maxhealth",reinterpret_cast<Value>(base+0x261ff0)(resource,id));
        set(kv,"isGoingToDie",field<BYTE>(player,0x1fb4));
        set(kv,"isIncapacitated",alive && field<BYTE>(player,0x1ea9));
        set(kv,"isAlive",alive);
        set(kv,"firstAidSlot",reinterpret_cast<Value>(base+0x262070)(resource,id));
        set(kv,"pillsSlot",reinterpret_cast<Value>(base+0x262090)(resource,id));
        set(kv,"grenadeSlot",reinterpret_cast<Value>(base+0x262050)(resource,id));
        set(kv,"ping",source::call<10,int>(stats,id));
        auto* name = source::call<8,const char*>(stats,id);
        reinterpret_cast<SetText>(base+0x3d5f40)(kv,"name",name ? name : "");
        source::call<237,void>(row,kv);
        reinterpret_cast<Release>(base+0x3d6360)(kv);
        return field<int>(row,0x18c) == id;
    }
public:
    void init(BYTE* client, void* ipanel, void* ivgui) {
        base = client;
        panels = ipanel;
        vgui = ivgui;
    }
    void clear(bool remove) {
        for (auto& h : extra) {
            if (auto* row = resolveRow(h,0x5e18cc)) {
                source::call<33,void>(row,false);
                if (remove) source::call<23,void>(row);
            }
            if (remove) h = 0;
        }
        shown = 0;
    }
    void update(const Team& roster, int local, Print log) {
        auto* parent = find();
        if (!parent || !source::call<34,bool>(parent)) return;
        const int n = roster.count+1;
        auto** data = field<void**>(parent,0x2bc);
        if (!data || field<int>(parent,0x2c8) != 4) { clear(false); return; }
        using Read = int (__thiscall*)(void*,const char*,int);
        std::array<int,4> stock{};
        for (int i = 0; i < 4; ++i) {
            if (!data[i]) return;
            stock[i] = reinterpret_cast<Read>(base+0x3d5c00)(data[i],"playerIndex",0);
        }
        auto ids = roster.unlisted(local,stock);
        if (!ids[0]) { clear(false); return; }

        auto* third = field<PanelPtr>(parent,0x2ec);
        auto* fourth = field<PanelPtr>(parent,0x2f0);
        if (!third || !fourth || field<void*>(fourth,0) != base+0x5e18cc) return;
        const Panel last = source::call<0,Panel>(fourth);
        int x, y, w, h, prevX, prevY;
        source::call<3,void>(panels,source::call<0,Panel>(third),&prevX,&prevY);
        source::call<3,void>(panels,last,&x,&y);
        source::call<5,void>(panels,last,&w,&h);
        if (y <= prevY || w <= 0 || h <= 0) return;
        for (int i = 0; i < 2; ++i) {
            auto* row = resolveRow(extra[i],0x5e18cc);
            if (!ids[i]) {
                if (row) source::call<33,void>(row,false);
                continue;
            }
            if (!row) row = create(parent,i,w,h);
            if (!row) return;
            const Panel p = source::call<0,Panel>(row);
            source::call<4,void>(panels,p,w,h);
            source::call<2,void>(panels,p,x,y+(i+1)*(y-prevY));
            if (!populate(row,ids[i])) { clear(false); return; }
            source::call<33,void>(row,true);
        }
        if (shown != n) log("[Campaign6] Scoreboard: %d survivors\n",n);
        shown = n;
    }
};
} // namespace hud

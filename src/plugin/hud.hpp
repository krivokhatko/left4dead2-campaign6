#pragma once
#include "build.hpp"
#include "layout.hpp"
#include "tick.hpp"
#include "scoreboard.hpp"


namespace hud {
using source::call;
using source::ConVar;

class Display final : private Tick {
    Scoreboard scoreboard;
    BYTE* base = nullptr;
    std::array<BYTE*,2> extra{};
    ConVar *mode = nullptr, *net = nullptr;
    Print print = nullptr;
    Handle groupHandle = 0;
    std::array<Handle,2> extraHandle{};
    int graphWas = 0, graphSet = 0;
    int lastCount = 0, lastWidth = 0, lastHeight = 0;
    std::array<int,2> lastMissing{};
    std::array<int,4> lastIds{};
    bool busy = false;

    // client.dll, Steam build 26770911. gHUD[0] stores CHudElement
    // subobjects. Check both interfaces before using a VGUI object.
    BYTE* display() const {
        auto* hud = base + 0x757740;
        const int n = field<int>(hud, 0x28);
        auto** entries = field<BYTE**>(hud, 0x1c);
        for (int i = 0; entries && i < n && i < 512; ++i) {
            BYTE* e = entries[i];
            if (e && field<void*>(e,0) == base+0x5d380c &&
                field<void*>(e-0x17c,0) == base+0x5d385c) return e-0x17c;
        }
        return nullptr;
    }
    BYTE* teammate(BYTE* group, int i) const {
        auto* row = field<BYTE*>(group,0x1bc + 4*i);
        if (!row || field<void*>(row,0) != base+0x5d45c4 ||
            field<void*>(row,0x38) != base+0x5d420c) return nullptr;
        return row;
    }
    int local(int slot) const {
        using Local = BYTE* (__cdecl*)(int);
        auto* p = reinterpret_cast<Local>(base+0x634e0)(slot);
        return p ? call<8,int>(p+8) : 0;
    }
    Team team(void* engine) const {
        Team result;
        auto* pr = field<BYTE*>(base,0x72e700);
        // A physical split-screen viewport has its own separate HUD layout.
        if (!pr || !campaign::supported(mode->text) || call<131,bool>(engine)) return result;
        const int me = local(0);
        if (!me) return result;
        auto* players = pr+0x638;
        if (call<13,int>(players,me) != 2) return result;
        for (int i = 1; i <= 32; ++i) {
            if (i != me && call<4,bool>(players,i) &&
                call<13,int>(players,i) == 2) result.add(i);
        }
        return result;
    }
    void bind(int i, int player) {
        using Assign = void (__thiscall*)(void*,int,int);
        using Refresh = void (__thiscall*)(void*);
        reinterpret_cast<Assign>(base+0x2c9280)(extra[i],player ? 2 : 0,player ? player : -1);
        reinterpret_cast<Refresh>(base+0x2ca520)(extra[i]);
    }
    Panel create(int i, BYTE* group, Panel first) {
        // Same TeammatePanel factory as TeamDisplayHud.res. Let VGUI own
        // the child. Never index beyond the four stock panel pointers.
        using Factory = BYTE* (__cdecl*)();
        using Style = void (__thiscall*)(void*,int);
        auto* gui = reinterpret_cast<Factory>(base+0x2cae10)();
        if (!gui) return 0;
        extra[i] = gui-0x38;
        const auto p = call<0,Panel>(gui);
        extraHandle[i] = weak(p);
        call<42,void>(gui,group); // SetParent
        call<33,void>(gui,false);
        int w, h;
        call<5,void>(panels,first,&w,&h);
        call<4,void>(panels,p,w,h);
        call<66,void>(gui,true,true); // apply TeammatePanel.res before refresh
        reinterpret_cast<Style>(base+0x2c92c0)(extra[i],0);
        return p;
    }
    void graphHeight(int clearance) {
        // Only move the live net graph panel. Never change archived cvars.
        auto* graph = field<BYTE*>(base,0x7a21c8);
        if (!net || !graph || field<void*>(graph,0) != base+0x5885fc) return;
        int& height = *reinterpret_cast<int*>(graph+0xf220);
        if (graphSet && height != graphSet) graphSet = 0;
        const int normal = graphSet ? graphWas : height;
        if (net->value && clearance > normal && clearance > 0) {
            graphWas = normal;
            height = graphSet = clearance;
        } else if (graphSet) {
            height = normal;
            graphSet = 0;
        }
    }
    void reset() {
        graphHeight(0);
        if (!lastCount) return;
        scoreboard.clear(false);
        for (int i = 0; i < 2; ++i)
            if (extra[i] && resolve(extraHandle[i])) bind(i,0);
        lastMissing = {};
        auto* group = display();
        const auto p = resolve(groupHandle);
        if (group && p && call<0,Panel>(group) == p) {
            const auto stock = layout(lastWidth,lastHeight,3);
            call<2,void>(panels,p,0,lastHeight-stock.px(75));
            call<4,void>(panels,p,lastWidth,stock.px(100));
            for (int i = 0; i < 4; ++i) {
                if (auto* row = teammate(group,i))
                    call<2,void>(panels,call<0,Panel>(row+0x38),stock.px(140*i),0);
            }
        }
        lastCount = 0;
    }
    void update() {
        auto* engine = field<void*>(base,0x735e3c);
        if (!engine) return;
        auto roster = team(engine);
        if (roster.count < 4 || roster.count > 5) { reset(); return; }
        auto* group = display();
        if (!group) return;
        const auto p = call<0,Panel>(group);
        std::array<Panel,4> original{};
        std::array<int,4> players{};
        for (int i = 0; i < 4; ++i) {
            auto* row = teammate(group,i);
            if (!row) return;
            players[i] = field<int>(row,0x29c);
            original[i] = call<0,Panel>(row+0x38);
        }
        int w, h;
        call<5,void>(engine,&w,&h);
        if (w <= 0 || h <= 0) return;
        const auto bindings = roster.bindings(players);
        const auto& ids = bindings.stock;
        const auto& missing = bindings.extra;
        std::array<Panel,5> rows{};
        int stock = 0;
        for (int i = 0; i < 4; ++i) {
            if (ids[i]) rows[stock++] = original[i];
            // Keep stale panels outside the group until the game rebinds
            // them. Don't overwrite the game's player or visibility state.
            else call<2,void>(panels,original[i],-w,0);
        }
        for (int i = 0; i < 2; ++i) {
            if (extra[i] && !resolve(extraHandle[i])) extra[i] = nullptr;
            if (missing[i]) {
                rows[stock+i] = extra[i] ? resolve(extraHandle[i]) : create(i,group,rows[0]);
                if (rows[stock+i]) bind(i,missing[i]);
            } else if (extra[i] && lastMissing[i]) bind(i,0);
        }

        auto grid = layout(w,h,roster.count);
        const int lift = grid.lift(roster.count);
        call<2,void>(panels,p,0,h-grid.px(75)-lift);
        call<4,void>(panels,p,w,grid.px(100)+lift);
        for (int i = 0; i < roster.count; ++i)
            if (rows[i]) call<2,void>(panels,rows[i],grid.x(i),grid.y(i)+lift);
        graphHeight(grid.px(68)+(lift ? 4 : 24)+lift);
        scoreboard.update(roster,local(0),print);
        if (lastCount != roster.count || lastWidth != w || lastHeight != h ||
            lastMissing != missing || lastIds != ids || groupHandle != weak(p)) {
            print("[Campaign6] HUD %dx%d: %d teammates, %d columns, stock=%d,%d,%d,%d extra=%d,%d\n",
                  w,h,roster.count,grid.columns,ids[0],ids[1],ids[2],ids[3],missing[0],missing[1]);
            lastWidth = w;
            lastHeight = h;
            lastMissing = missing;
            lastCount = roster.count;
            lastIds = ids;
            groupHandle = weak(p);
        }
    }
    void OnTick() override {
        if (!busy && signal) {
            busy = true;
            update();
            busy = false;
        }
    }
public:
    bool load(void* cvars, ConVar* gameMode, Print log) {
        auto client = GetModuleHandleW(L"client.dll");
        if (!steam550::verified(client,steam550::clientHash) ||
            !steam550::verified(GetModuleHandleW(L"vgui2.dll"),steam550::vguiHash)) return false;
        base = reinterpret_cast<BYTE*>(client);
        mode = gameMode;
        print = log;
        net = source::find(cvars,"net_graph");
        if (!start(field<void*>(base,0x88b8f8),field<void*>(base,0x88b8fc))) return false;
        scoreboard.init(base,panels,vgui);
        return true;
    }
    void unload() {
        if (!signal) return;
        busy = true;
        reset();
        scoreboard.clear(true);
        for (int i = 0; i < 2; ++i) {
            if (extra[i] && resolve(extraHandle[i])) call<23,void>(extra[i]+0x38);
            extra[i] = nullptr;
        }
        stop();
        busy = false;
    }
};
} // namespace hud

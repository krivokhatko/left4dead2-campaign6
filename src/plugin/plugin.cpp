#ifdef __linux__
#include "linux_build.hpp"
#else
#include "build.hpp"
#endif
#include "source.hpp"
#include "campaign.hpp"
#include "invite.hpp"
#include "checkpoint.hpp"
#include "survivors.hpp"
#include "finale.hpp"
#include "defib.hpp"
#if defined(CAMPAIGN6_DEDICATED) && defined(_WIN32)
#include "dedicated.hpp"
#elif !defined(CAMPAIGN6_DEDICATED)
#include "hud.hpp"
#endif
#include <array>
#include <cstdio>

// Keep RTTI stable across checkouts: MSVC embeds a path-dependent hash
// in the type name for a class in an anonymous namespace.
namespace campaign6 {
using namespace source;

#ifdef CAMPAIGN6_DEDICATED
constexpr bool dedicated = true;
#else
constexpr bool dedicated = false;
#endif

using Msg = void (*)(const char*, ...);
Msg logMessage;

// Layout of the two host-side objects in the pinned Steam build.
// g_pGameRules is the same pointer returned by terror_gamerules_data.
// Keep the engine client pool (bots included); do NOT reduce that
// pool to six. m_numGameSlots only limits connecting humans.
#ifdef __linux__
using namespace linux_server;
constexpr int prefix = 2; // Itanium ABI: offset-to-top and typeinfo
template<int N>
int humanCapacity(void*) { return N; }
#else
constexpr int prefix = 1; // MSVC RTTI locator
constexpr unsigned rulesPointer = 0x7f7f6c;
constexpr unsigned rulesTable = 0x68ea2c;
constexpr unsigned humanLimitMethod = 0x2db160;
constexpr unsigned serverObject = 0x645558;
constexpr unsigned serverTable = 0x37af64;
constexpr unsigned slotOffset = 0x180;
constexpr int methodCount = 184;
constexpr int humanLimitIndex = 136;

// The zero-argument x86 __thiscall getter only takes ECX (this).
template<int N>
int __fastcall humanCapacity(void*) { return N; }
#endif

struct Rules {
    Table** current = nullptr;
    Table original = nullptr;
    Table* bound = nullptr;
    std::array<void*, methodCount+prefix> local{};

    bool bind(void* server) {
        auto* base = reinterpret_cast<unsigned char*>(server);
        current = reinterpret_cast<Table**>(base + rulesPointer);
        original = reinterpret_cast<Table>(base + rulesTable);
        return original[humanLimitIndex] == base + humanLimitMethod;
    }
    bool install(int capacity) {
        if (!*current || **current != original) return false;
        // Copy the ABI prefix and the complete table. Only this map's
        // rules instance uses our copy. Engine code pages stay untouched.
        std::memcpy(local.data(), original - prefix, sizeof(local));
        local[prefix + humanLimitIndex] = reinterpret_cast<void*>(
            capacity == 3 ? &humanCapacity<3> :
            capacity == 5 ? &humanCapacity<5> : &humanCapacity<6>);
        bound = *current;
        *bound = local.data()+prefix;
        return true;
    }
    void restore() {
        if (bound && *current == bound && *bound == local.data()+prefix) *bound = original;
        bound = nullptr;
    }
};

class Plugin final : public Callbacks, private EventListener {
    void *engine = nullptr, *players = nullptr, *clients = nullptr, *helpers = nullptr;
    void* events = nullptr;
    ConVar *mode = nullptr, *limit = nullptr, *visible = nullptr, *lobby = nullptr;
    ConVar *password = nullptr, *lan = nullptr;
    ConVar* hibernate = nullptr;
    bool laterChapter = false, holdingChapter = false;
    bool privateHost = false;
    campaign::Invite invite;
    int* slots = nullptr;
    int oldSlots = 0, oldLimit = 0, oldVisible = 0, oldLobby = 0;
    float oldMax = 0;
    Rules rules;
    Checkpoint checkpoint;
    Survivors survivors;
    Defib defib;
    campaign::Cast cast = campaign::Cast::Sequel;
#if defined(CAMPAIGN6_DEDICATED) && defined(_WIN32)
    srcds::SteamExit steamExit;
#elif !defined(CAMPAIGN6_DEDICATED)
    hud::Display display;
#endif
    finale::Seats seats;
    bool isFinale = false;
    int escaped = 0;
    std::uint64_t nextSeatCheck = 0;
    int seatCount = -2;
    Edict* edicts = nullptr;
    int maxClients = 0;
    int capacity = 0;
    bool hudOnly = false;
    bool active = false;
    std::uint64_t nextPoll = 0;
    campaign::Fill fill;
    campaign::Roster last;
    std::array<campaign::Arrival, 33> arrivals{};

    int humanLimit() const {
        return call<18,int>(clients); // IServerGameClients::GetMaxHumanPlayers
    }
    void activate() {
        if (hudOnly || active || !edicts || !campaign::supported(mode->text)) return;
        if (maxClients < capacity || maxClients > 32 || *slots < 0 || *slots > 32 ||
            !limit->hasMax || limit->maximum != 4 || humanLimit() != 4 || !rules.install(capacity)) {
            logMessage("[Campaign6] Incompatible map or settings; not activated.\n");
            return;
        }
        if (!checkpoint.install(capacity)) {
            rules.restore();
            logMessage("[Campaign6] Unexpected survivor team; not activated.\n");
            return;
        }
        oldSlots = *slots;
        oldLimit = limit->value;
        oldMax = limit->maximum;
        oldVisible = visible->value;
        oldLobby = lobby->value;
        active = true;
        if (events && (!listen(events, "player_bot_replace") || !listen(events, "bot_player_replace") ||
                       (cast != campaign::Cast::Sequel && !listen(events, "player_death")) ||
                       (isFinale && !listen(events, "finale_vehicle_leaving")))) {
            logMessage("[Campaign6] Cannot track survivor replacements.\n");
            deactivate();
            return;
        }
        if (events) defib.activate(cast,survivors,players,edicts,maxClients);
        limit->maximum = static_cast<float>(capacity);
        limit->set(capacity);
        visible->set(capacity);
        lobby->set(0);
        *slots = capacity;
        logMessage("[Campaign6] coop: humans=%d gameSlots=%d (was %d) survivor_limit=%d "
                   "visible=%d lobbyOnly=%d clientPool=%d\n",
                   humanLimit(), *slots, oldSlots, limit->value, visible->value, lobby->value, maxClients);
        if (humanLimit() != capacity || limit->value != capacity || lobby->value != 0) {
            logMessage("[Campaign6] Settings rejected; restoring stock rules.\n");
            deactivate();
        }
        if (active && privateHost) {
            // Keep the stock startup lock until the admission hook has its
            // own valid key. Restore it on pause, unload or map shutdown.
            if (lan->value || !invite.arm(password->text)) {
                logMessage("[Campaign6] Settings rejected: missing private host lock.\n");
                deactivate();
                return;
            }
            password->setString("");
            if (!password->text || *password->text) {
                logMessage("[Campaign6] Settings rejected: invite mode unavailable.\n");
                deactivate();
                return;
            }
            logMessage("[Campaign6] Host: lan=0 invite=1 gate=clientconnect\n");
        }
        last = {};
        fill = {};
        arrivals = {};
        nextPoll = 0;
        nextSeatCheck = 0;
        seatCount = -2;
        escaped = 0;
    }
    void releaseChapter() {
        if (!holdingChapter) return;
        holdingChapter = false;
        hibernate->set(1);
    }
    void deactivate() {
        if (!active) return;
        active = false;
        if (events) stopListening(events);
        defib.restore();
        if (invite.armed()) password->setString(invite.lock());
        releaseChapter();
        checkpoint.restore();
        rules.restore();
        if (*slots == capacity) *slots = oldSlots;
        limit->maximum = oldMax;
        limit->set(oldLimit);
        visible->set(oldVisible);
        lobby->set(oldLobby);
        logMessage("[Campaign6] Stock settings restored.\n");
    }
    void FireGameEvent(void* event) override {
        if (!active || !event || !campaign::supported(mode->text)) return;
        if (!std::strcmp(eventName(event),"finale_vehicle_leaving")) {
            escaped = eventInt(event,"survivorcount");
            return;
        }
        if (!std::strcmp(eventName(event),"player_death")) {
            defib.death(eventInt(event,"userid"));
            return;
        }
        const bool toBot = !std::strcmp(eventName(event),"player_bot_replace");
        const int human = eventInt(event,"player"), bot = eventInt(event,"bot");
        if (human <= 0 || bot <= 0 || human == bot) return;

        // The outgoing bot can already be spectating. Its user ID and
        // character are still available here, but not at the next poll.
        Edict *from = nullptr, *to = nullptr;
        for (int i = 1; i <= maxClients; ++i) {
            auto* e = &edicts[i];
            if (!e->occupied()) continue;
            auto* info = call<0,void*>(players,e);
            if (!info) continue;
            const int user = call<1,int>(info);
            if (user != human && user != bot) continue;
            const bool fake = call<11,bool>(info);
            if (fake != (user == bot)) continue;
            const int team = call<3,int>(info);
            if (fake == toBot) {
                if (team == 2) to = e;
            } else if (team == 2 || team == 1) from = e;
        }
        if (!from || !to) return;
        defib.transfer(toBot ? human : bot,toBot ? bot : human);
        const auto who = campaign::identity(cast,survivors.character(from));
        if (!who.model || survivors.character(to) == who.id || !call<9,bool>(engine,who.model)) return;
        survivors.replace(to,who);
        logMessage("[Campaign6] Restored %s on %s.\n", who.name, eventName(event));
    }
    campaign::Roster roster() {
        campaign::Roster r;
        struct Guest { int slot, user, team; };
        Guest guests[32]{};
        int count = 0;
        for (int i = 1; i <= maxClients; ++i) {
            auto* e = &edicts[i];
            if (!e->occupied()) continue;
            auto* info = call<0,void*>(players, e);
            if (!info || !call<7,bool>(info)) continue;
            const auto fake = call<11,bool>(info);
            const int team = call<3,int>(info);
            const int id = team == 2 && capacity > campaign::vanilla ? survivors.character(e) : -1;
            r.player(fake, team, call<12,bool>(info), id);
            if (campaign::remotePlayer(dedicated, i, fake))
                guests[count++] = {i,call<1,int>(info),team};
        }
        // A bot can be rescued or taken over later in the same enumeration.
        // Use the complete current sample and send at most one command.
        Edict* newcomer = nullptr;
        const char* command = nullptr;
        for (int i = 0; i < count; ++i) {
            const auto& g = guests[i];
            if (auto* step = arrivals[g.slot].poll(g.user,g.team,r,!newcomer)) {
                newcomer = &edicts[g.slot];
                command = step;
            }
        }
        if (newcomer) {
            // Let the game select an available bot and handle takeover.
            logMessage("[Campaign6] New arrival: %s\n", command);
            call<1,void>(helpers, newcomer, command);
            r.changing = true; // never add a bot from a pre-takeover sample
        }
        return r;
    }
public:
    bool Load(Factory engineFactory, Factory gameFactory) override {
#ifdef __linux__
        unsigned char *host = nullptr, *server = nullptr;
        capacity = linux_server::requestedPlayers(privateHost);
        if (!capacity || !engineFactory || !gameFactory ||
            !linux_server::bind(host, server, logMessage)) return false;
#else
        auto tier0 = GetModuleHandleW(L"tier0.dll");
        capacity = steam550::requestedPlayers(hudOnly, privateHost);
        if (!tier0 || !capacity || !engineFactory || !gameFactory) return false;
        const auto proc = GetProcAddress(tier0, "Msg");
        if (!proc) return false;
        std::memcpy(&logMessage, &proc, sizeof(proc));
        auto server = GetModuleHandleW(L"server.dll");
        auto host = GetModuleHandleW(L"engine.dll");
        if (!steam550::verified(server, steam550::serverHash) ||
            !steam550::verified(host, steam550::engineHash) ||
            !steam550::verified(GetModuleHandleW(L"vstdlib.dll"), steam550::cvarHash)) {
            logMessage("[Campaign6] Unsupported game build. No changes made.\n");
            return false;
        }

#ifdef CAMPAIGN6_DEDICATED
        if (hudOnly || !steam550::verified(GetModuleHandleW(nullptr), steam550::srcdsHash) ||
            !steam550::verified(GetModuleHandleW(L"dedicated.dll"), steam550::dedicatedHash) ||
            !steamExit.bind()) {
            logMessage("[Campaign6] Expected Windows SRCDS build 26770943. No changes made.\n");
            return false;
        }
#endif
#endif
        engine = engineFactory("VEngineServer022", nullptr);
        if (!engine || call<2,bool>(engine) != dedicated) { // IsDedicatedServer
            logMessage("[Campaign6] Wrong plugin for this host. No changes made.\n");
            return false;
        }
        auto* cvars = engineFactory("VEngineCvar007", nullptr);
        if (!cvars) return false;
        if (privateHost && !hudOnly) {
            password = find(cvars, "sv_password");
            lan = find(cvars, "sv_lan");
            if (!password || !lan) return false;
            if constexpr (dedicated) {
                hibernate = find(cvars, "sv_hibernate_when_empty");
                if (!hibernate) return false;
            }
        }
        mode = find(cvars, "mp_gamemode");
        if (!mode) return false;
#ifndef CAMPAIGN6_DEDICATED
        if (hudOnly) {
            // Do not bind server objects or change any server rules in guest mode.
            if (!display.load(cvars, mode, logMessage)) return false;
            logMessage("[Campaign6] Guest HUD only. Server settings unchanged.\n");
            return true;
        }
#endif
        auto* base = reinterpret_cast<unsigned char*>(host);
        auto* sv = base + serverObject;
        if (*reinterpret_cast<void**>(sv) != base + serverTable || !rules.bind(server) ||
            !checkpoint.bind(reinterpret_cast<unsigned char*>(server))) {
            logMessage("[Campaign6] Unexpected engine objects. No changes made.\n");
            return false;
        }
        auto* tools = gameFactory("VSERVERTOOLS001", nullptr);
        if (capacity > campaign::vanilla) {
            events = engineFactory("GAMEEVENTSMANAGER002", nullptr);
            if (!events || !survivors.bind(reinterpret_cast<unsigned char*>(server), gameFactory, cvars) ||
                !defib.bind(reinterpret_cast<unsigned char*>(server),tools)) {
                logMessage("[Campaign6] Unsupported survivor interfaces. No changes made.\n");
                return false;
            }
        }
        slots = reinterpret_cast<int*>(sv + slotOffset);
        helpers = engineFactory("ISERVERPLUGINHELPERS001", nullptr);
        players = gameFactory("PlayerInfoManager002", nullptr);
        clients = gameFactory("ServerGameClients003", nullptr);
        seats.bind(tools, reinterpret_cast<unsigned char*>(server));
        if (!helpers || !players || !clients) {
            logMessage("[Campaign6] Cannot obtain Source interfaces.\n");
            return false;
        }
        limit = find(cvars, "survivor_limit");
        visible = find(cvars, "sv_visiblemaxplayers");
        lobby = find(cvars, "sv_allow_lobby_connect_only");
        if (!limit || !visible || !lobby) {
            logMessage("[Campaign6] Missing required game variables.\n");
            return false;
        }
#ifdef CAMPAIGN6_DEDICATED
        logMessage("[Campaign6] Loaded for SRCDS build 26770943 (%d players).\n", capacity);
#else
        if (!display.load(cvars, mode, logMessage)) {
            logMessage("[Campaign6] Unsupported client HUD. No changes made.\n");
            return false;
        }
        logMessage("[Campaign6] Loaded for L4D2 build 26770911 (%d players).\n", capacity);
#endif
        if (capacity > campaign::vanilla) survivors.prepare();
        return true;
    }
    void Unload() override {
#if defined(CAMPAIGN6_DEDICATED) && defined(_WIN32)
        // Test *before* our fallback LevelShutdown: a manual plugin_unload
        // while the map is running must not touch the host's Steam context.
        if (steamExit.finish(!edicts && !active))
            logMessage("[Campaign6] Released residual SRCDS Steamworks context.\n");
#elif !defined(CAMPAIGN6_DEDICATED)
        display.unload();
#endif
        LevelShutdown();
        survivors.restore();
    }
    void Pause() override { deactivate(); }
    void UnPause() override { activate(); }
    const char* GetPluginDescription() override {
        return "Campaign6 - L4D2 Campaign (3/5/6 survivors)";
    }
    void LevelInit(const char* name) override {
        if (hudOnly) return;
        isFinale = seats.level(name);
        cast = campaign::castFor(name);
        const auto* chapter = std::strchr(name, 'm');
        laterChapter = chapter && chapter[1] >= '2' && chapter[1] <= '5';
        logMessage("[Campaign6] Level: %s\n", name);
    }
    void ServerActivate(Edict* list, int, int count) override {
        if (hudOnly) return;
#if defined(CAMPAIGN6_DEDICATED) && defined(_WIN32)
        steamExit.started = true;
#endif
        edicts = list;
        maxClients = count;
        activate();
    }
    int ClientConnect(bool* allow, Edict* entity, const char*, const char* address,
                      char* reject, int size) override {
        if (hudOnly || !privateHost) return 0;
        const int slot = edicts && entity ? int(entity - edicts) : -1;
        // Engine-supplied transport address, never a client-supplied name.
        if constexpr (!dedicated) {
            if (slot == 1 && address && !std::strcmp(address, "loopback")) return 0;
        }
        const char* key = active && slot > 0 && slot <= maxClients
            ? call<56,const char*>(engine, slot, "c6invite") : nullptr; // GetClientConVarValue
        if (invite.accepts(key)) return 0;
        // An invalid connection wakes SRCDS. Going straight back to sleep
        // resets co-op to chapter one before the host can join. Keep the
        // selected chapter until a real player arrives or the map ends.
        if (active && hibernate && laterChapter && hibernate->value == 1) {
            holdingChapter = true;
            hibernate->set(0);
            logMessage("[Campaign6] Holding chapter after rejected invite.\n");
        }
        *allow = false;
        if (reject && size > 0) std::snprintf(reject, size, "Bad password: invalid Campaign6 invite.");
        return 2; // PLUGIN_STOP: no game admission
    }
    void GameFrame(bool simulating) override {
        if (!active || !simulating) return;
        if (escaped) {
            unsigned char* team[32]{};
            int count = 0;
            for (int i = 1; i <= maxClients; ++i) {
                if (!edicts[i].occupied()) continue;
                auto* info = call<0,void*>(players,edicts+i);
                if (!info || call<3,int>(info) != 2 || call<12,bool>(info)) continue;
                if (auto* p = survivors.entity(edicts+i)) team[count++] = p;
            }
            const int moved = seats.reseat(team,count,escaped,capacity);
            logMessage("[Campaign6] Evacuated %d survivors; corrected %d positions.\n",escaped,moved);
            escaped = 0;
        }
        if (GetTickCount64() < nextPoll) return;
        nextPoll = GetTickCount64() + 250;
        if (!campaign::supported(mode->text)) {
            deactivate();
            return;
        }
        // A dedicated host can reset the limit to four on hibernation,
        // including after a rejected connection, without another map load.
        if (*slots != capacity) *slots = capacity;
        limit->set(capacity);
        visible->set(capacity);
        lobby->set(0);
        // Leave room for saved players and placeholders while the Director
        // waits for the other clients. Don't take over or fill their slots.
        if (checkpoint.transitioning()) return;
        defib.refresh();
        const auto r = roster();
        if (r.humans) releaseChapter();
        // Death Toll creates the boat and its seats late, not at map load.
        // The director can also replace map entities after a team wipe.
        if (isFinale && capacity > campaign::vanilla && nextPoll >= nextSeatCheck) {
            const int count = seats.extend(capacity);
            if (count != seatCount)
                logMessage("[Campaign6] Rescue positions: %d\n", count);
            seatCount = count;
            nextSeatCheck = nextPoll + (count == capacity ? 5000 : 1000);
        }
        if (!(r == last)) {
            if (capacity > campaign::vanilla)
                logMessage("[Campaign6] %d humans, %d survivors (%d bots, %d alive) characters=0x%02x\n",
                           r.humans, r.survivors, r.bots, r.alive, r.characters);
            else
                logMessage("[Campaign6] %d humans, %d survivors (%d bots, %d alive)\n",
                           r.humans, r.survivors, r.bots, r.alive);
            last = r;
        }
        if (!fill.poll(r, capacity)) return;
        const auto who = campaign::choose(r, cast);
        // Loading an unprecached model here is fatal. Do not assume the
        // precache setting actually took effect on this map.
        if (!call<9,bool>(engine, who.model)) {
            logMessage("[Campaign6] Missing precached model for %s; skipping fill.\n", who.name);
            return;
        }
        logMessage("[Campaign6] Adding %s (limit %d)\n", who.name, limit->value);
        if (!survivors.add(who)) logMessage("[Campaign6] Survivor join failed.\n");
    }
    void LevelShutdown() override {
        deactivate();
        edicts = nullptr;
    }
};
Plugin plugin;
} // namespace campaign6

#ifdef __linux__
extern "C" __attribute__((visibility("default")))
#else
extern "C" __declspec(dllexport)
#endif
void* CreateInterface(const char* name, int* result) {
    const bool valid = name && std::strcmp(name, "ISERVERPLUGINCALLBACKS002") == 0;
    if (result) *result = valid ? 0 : 1;
    return valid ? static_cast<source::Callbacks*>(&campaign6::plugin) : nullptr;
}

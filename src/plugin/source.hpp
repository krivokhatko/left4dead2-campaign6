#pragma once
#include <cstdio>
#include <cstddef>
#include <cstdint>

// Small x86 ABI view of L4D2. Slot numbers are zero-based; no game SDK
// libraries, copied engine code, SourceMod or Metamod are linked.
namespace source {
static_assert(sizeof(void*) == 4, "Steam L4D2 requires a 32-bit plugin");
#ifdef __linux__
using Factory = void* (*)(const char*, int*);
#else
using Factory = void* (__cdecl*)(const char*, int*);
#endif
using Table = void**;

template<int slot, class R, class... Args>
R call(void* instance, Args... args) {
#ifdef __linux__
    using Method = R(*)(void*, Args...);
#else
    using Method = R(__thiscall*)(void*, Args...);
#endif
    return reinterpret_cast<Method>((*static_cast<Table*>(instance))[slot])(instance, args...);
}

// CBaseEntity::GetRefEHandle: both entity index and serial number.
inline unsigned reference(void* entity) {
#ifdef __linux__
    return *call<3,const unsigned*>(entity);
#else
    return *call<2,const unsigned*>(entity);
#endif
}

struct Point {
    float x, y, z;
    bool read(void* tools, void* entity) {
        char origin[96]{};
#ifdef __linux__
        if (!source::call<11,bool>(tools,entity,"origin",origin,int(sizeof origin))) return false;
        return std::sscanf(origin, "%f %f %f", &x,&y,&z) == 3;
#else
        if (!source::call<10,bool>(tools,entity,"origin",origin,int(sizeof origin))) return false;
        return sscanf_s(origin, "%f %f %f", &x,&y,&z) == 3;
#endif
    }
    float distanceSquared(Point p) const {
        return (x-p.x)*(x-p.x) + (y-p.y)*(y-p.y) + (z-p.z)*(z-p.z);
    }
    Point midpoint(Point p) const {
        return {(x+p.x)*0.5f, (y+p.y)*0.5f, (z+p.z)*0.5f};
    }
};

struct Edict {
    int flags, serial;
    void *networkable, *entity;
    bool occupied() const { return entity && !(flags & 2); }
};
static_assert(sizeof(Edict) == 16);

struct ConVar {
    void *base, *next;
    int registered;
    const char *name, *help;
    int flags;
    void* iConVar;
    ConVar* parent;
    const char *initial, *text;
    int length;
    float real;
    int value;
    int hasMin;
    float minimum;
    int hasMax;
    float maximum;
    void setString(const char* s) {
#ifdef __linux__
        call<0, void>(&iConVar, s);
#else
        call<3, void>(&iConVar, s);
#endif
    }
    void set(int n) {
        // GCC preserves declaration order, MSVC reverses the four overloads (including Color).
#ifdef __linux__
        if (n != value) call<2, void>(&iConVar, n);
#else
        if (n != value) call<1, void>(&iConVar, n);
#endif
    }
};
static_assert(offsetof(ConVar, value) == 48 && offsetof(ConVar, maximum) == 64);

inline ConVar* find(void* cvars, const char* name) {
    auto* var = call<12, ConVar*>(cvars, name); // ICvar::FindVar
    return var ? var->parent : nullptr;
}

// GAMEEVENTSMANAGER002 and IGameEvent both have a virtual destructor.
// GCC gives it a second slot. Subscribe on the server side only.
class EventListener {
#ifdef __linux__
    static constexpr int delta = 1;
#else
    static constexpr int delta = 0;
#endif
public:
    virtual ~EventListener() = default;
    virtual void FireGameEvent(void* event) = 0;
    virtual int GetEventDebugID() { return 42; }
protected:
    bool listen(void* manager, const char* name) {
        return call<3+delta,bool>(manager,this,name,true);
    }
    void stopListening(void* manager) { call<5+delta,void>(manager,this); }
    static const char* eventName(void* event) { return call<1+delta,const char*>(event); }
    static int eventInt(void* event, const char* key) { return call<6+delta,int>(event,key,0); }
};

// ISERVERPLUGINCALLBACKS002, with default no-ops for unused notifications.
// The interface has no virtual destructor: the engine borrows a singleton.
class Callbacks {
public:
    virtual bool Load(Factory, Factory) = 0;
    virtual void Unload() = 0;
    virtual void Pause() = 0;
    virtual void UnPause() = 0;
    virtual const char* GetPluginDescription() = 0;
    virtual void LevelInit(const char*) {}
    virtual void ServerActivate(Edict*, int, int) = 0;
    virtual void GameFrame(bool) = 0;
    virtual void LevelShutdown() = 0;
    virtual void ClientActive(Edict*) {}
    virtual void ClientDisconnect(Edict*) {}
    virtual void ClientPutInServer(Edict*, const char*) {}
    virtual void SetCommandClient(int) {}
    virtual void ClientSettingsChanged(Edict*) {}
    virtual int ClientConnect(bool*, Edict*, const char*, const char*, char*, int) { return 0; }
    virtual int ClientCommand(Edict*, const void*) { return 0; }
    virtual int NetworkIDValidated(const char*, const char*) { return 0; }
    virtual void OnQueryCvarValueFinished(int, Edict*, int, const char*, const char*) {}
};
} // namespace source

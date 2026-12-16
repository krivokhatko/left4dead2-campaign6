#pragma once
#include "source.hpp"
#include "build.hpp"

namespace hud {
using Panel = unsigned;
using Handle = unsigned;
using Print = void (__cdecl*)(const char*, ...);

template<class T> T field(BYTE* object, int offset) {
    return *reinterpret_cast<T*>(object + offset);
}

// A non-rendering IClientPanel for IVGui tick messages. Server GameFrame
// stops when the local client joins a friend's server. This doesn't.
class Tick {
protected:
    void* panels = nullptr;
    void* vgui = nullptr;
    Panel signal = 0;
    Handle handle = 0;

    Handle weak(Panel p) const { return source::call<15,Handle>(vgui, p); }
    Panel resolve(Handle h) const { return source::call<16,Panel>(vgui, h); }

    bool start(void* ipanel, void* ivgui) {
        if (!ipanel || !ivgui || signal) return false;
        panels = ipanel;
        vgui = ivgui;
        signal = source::call<10,Panel>(vgui);
        if (!signal) return false;
        source::call<1,void>(panels, signal, this);
        handle = weak(signal);
        source::call<14,void>(panels, signal, false);
        source::call<18,void>(vgui, signal, 50);
        return true;
    }
    void stop() {
        if (signal && resolve(handle) == signal) {
            source::call<19,void>(vgui, signal);
            source::call<11,void>(vgui, signal);
        }
        signal = 0;
    }
private:
    // IClientPanel ABI order; no virtual destructor.
    virtual Panel GetVPanel() { return signal; }
    virtual void Think() {}
    virtual void PerformApplySchemeSettings() {}
    virtual void PaintTraverse(bool,bool) {}
    virtual void Repaint() {}
    virtual Panel IsWithinTraverse(int,int,bool) { return 0; }
    virtual void GetInset(int& a,int& b,int& c,int& d) { a=b=c=d=0; }
    virtual void GetClipRect(int& a,int& b,int& c,int& d) { a=b=c=d=0; }
    virtual void OnChildAdded(Panel) {}
    virtual void OnSizeChanged(int,int) {}
    virtual void InternalFocusChanged(bool) {}
    virtual bool RequestInfo(void*) { return false; }
    virtual void RequestFocus(int) {}
    virtual bool RequestFocusPrev(Panel) { return false; }
    virtual bool RequestFocusNext(Panel) { return false; }
    virtual void OnMessage(const void*,Panel) {}
    virtual Panel GetCurrentKeyFocus() { return 0; }
    virtual int GetTabPosition() { return 0; }
    virtual const char* Name() { return "Campaign6Tick"; }
    virtual const char* ClassName() { return "Campaign6Tick"; }
    virtual unsigned GetScheme() { return 1; }
    virtual bool IsProportional() { return false; }
    virtual bool IsAutoDeleteSet() { return false; }
    virtual void DeletePanel() {}
    virtual void* QueryInterface(int) { return nullptr; }
    virtual void* GetPanel() { return nullptr; }
    virtual const char* GetModuleName() { return "Campaign6"; }
    // Retail L4D2 delivers signals directly, not through OnMessage.
    virtual void OnTick() = 0;
};
} // namespace hud

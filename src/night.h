#pragma once
#include "boot.h"
#include "shared.h"
// As in aaayd's SensusAndroidAutoPlus (src/car.c). QtArbiter gives the car's day/night
// signal to the app with the window. GetInfo has it even before the first infoUpdated:
// that notification waits for eight other kinds of car data as well.
namespace night {
using shared::Light; using shared::Dark;
enum : unsigned { Auto=0 };
// As for autostart-try, the length is the setting. No file means Auto.
static unsigned choice(const wchar_t *base) {
    unsigned n=0;
    return boot::there(boot::in(base,L"theme"),&n) && n<=Dark ? n : Auto;
}
// Only until the first signal. The stored value can stay at day all evening.
static unsigned stored() {
    HANDLE lib=LoadLibraryW(L"AppSettingLib.dll");
    if(!lib) return Light;
    auto make=(void*(*)(void*))GetProcAddressW(lib,L"??0APS_UserDataSetting@@QAA@XZ");
    auto get=(unsigned char(*)(void*))GetProcAddressW(lib,L"?GetNightMode@APS_UserDataSetting@@QAAEXZ");
    auto drop=(void(*)(void*))GetProcAddressW(lib,L"??1APS_UserDataSetting@@UAA@XZ");
    if(!make || !get || !drop) return Light;
    unsigned room[64]={};
    make(room);
    const unsigned mode=get(room)==1 ? Dark : Light;
    drop(room);
    return mode;
}
// Start with the car can run before the window opens. Never replace a live reading.
static inline void prime(const wchar_t *base) {
    if(shared::theme()) return;
    const unsigned mode=choice(base);
    unsigned empty=0;
    __atomic_compare_exchange_n(&shared::area->theme,&empty,mode ? mode : stored(),false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
}
struct Signal {
    unsigned current,pending,since;
    // Take the first reading at once. A brief shadow must not flip the screen twice.
    void sample(unsigned value,unsigned t) {
        if(value!=Light && value!=Dark) { pending=0; return; }
        if(!current || value==current) { current=value; pending=0; return; }
        if(value!=pending) { pending=value; since=t; }
        else if(t-since>=3000) { current=value; pending=0; }
    }
};
static Signal car;
static void *signals;
static unsigned *(*getInfo)(void*,unsigned*);
static unsigned selected,fallback,last;
static void publish() {
    const unsigned mode=selected ? selected : car.current ? car.current : fallback;
    if(shared::area && mode!=shared::theme()) {
        __atomic_store_n(&shared::area->theme,mode,__ATOMIC_RELEASE);
        ihu_log(L"[theme] %s (%s)",mode==Dark ? L"dark" : L"light",selected ? L"manual" : car.current ? L"car" : L"stored");
    }
}
static inline bool selectMode(const wchar_t *base,unsigned mode) {
    if(mode==selected) return true;
    if(mode>Dark) return false;
    const wchar_t *file=boot::in(base,L"theme");
    if(!(mode ? boot::put(file,mode) : DeleteFileW(file))) return false;
    selected=mode;
    publish();
    return true;
}
static void poll(unsigned t) {
    if(!signals || t-last<1000) return;
    if(t-last>2000) car.pending=0;
    last=t;
    unsigned info[64]={};                                 // QVICIF_CarSignal_Info is 0x28 bytes on IHU 3.2. Leave room for other builds.
    getInfo(signals,info);
    car.sample(info[0],t);
    publish();
}
static inline void begin(const wchar_t *base) {
    selected=choice(base);
    fallback=shared::area && !selected ? shared::theme() : 0;
    if(!fallback) fallback=stored();
    HANDLE q=LoadLibraryW(L"QtVictoriaIF.dll");
    if(q) {
        auto get=(void*(*)())GetProcAddressW(q,L"?GetInstance@QVICIFCarSignal@@SAPAV1@XZ");
        auto init=(void(*)(void*))GetProcAddressW(q,L"?Initialize@QVICIFCarSignal@@QAAXXZ");
        getInfo=(unsigned*(*)(void*,unsigned*))GetProcAddressW(q,L"?GetInfo@QVICIFCarSignal@@QBA?AUQVICIF_CarSignal_Info@@XZ");
        if(get && init && getInfo && (signals=get())) init(signals);
    }
    if(!signals) { ihu_log(L"[theme] no day/night signal from the car"); publish(); return; }
    const unsigned now=GetTickCount();
    last=now-1000;
    poll(now);
}
}

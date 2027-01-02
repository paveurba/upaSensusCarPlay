// The car's signal, the stored value and the driver's choice can all disagree.
#include <ihu/ihu.h>
#include "../src/night.h"

static unsigned signal_,reads,bytes,clock_=0xfffff000u;
static bool ready,locked,missing;
static void *instance() { return &signal_; }
static void init(void *self) { assert(self==instance()); ready=true; }
static unsigned *info(void *self,unsigned *out) {
    assert(ready && self==instance());
    ++reads; memset(out,0,40); out[0]=signal_; return out;
}
static void *make(void *p) { return p; }
static void drop(void*) {}
static unsigned char stored(void*) { return 1; }
void ihu_log(const wchar_t*,...) {}
DWORD GetTickCount() { return clock_; }
HANDLE LoadLibraryW(const wchar_t*) { return missing ? 0 : (HANDLE)1; }
void *GetProcAddressW(HANDLE,const wchar_t *name) {
    const std::wstring n=name;
    if(n==L"?GetInstance@QVICIFCarSignal@@SAPAV1@XZ") return (void*)instance;
    if(n==L"?Initialize@QVICIFCarSignal@@QAAXXZ") return (void*)init;
    if(n==L"?GetInfo@QVICIFCarSignal@@QBA?AUQVICIF_CarSignal_Info@@XZ") return (void*)info;
    if(n==L"??0APS_UserDataSetting@@QAA@XZ") return (void*)make;
    if(n==L"??1APS_UserDataSetting@@UAA@XZ") return (void*)drop;
    if(n==L"?GetNightMode@APS_UserDataSetting@@QAAEXZ") return (void*)stored;
    return 0;
}
int wsprintfW(wchar_t *out,const wchar_t*,...) { *out=0; return 0; }
HANDLE CreateFileW(const wchar_t*,DWORD access,DWORD,void*,DWORD,DWORD,HANDLE) {
    return (access==GENERIC_WRITE ? locked : !bytes) ? INVALID_HANDLE_VALUE : (HANDLE)1;
}
DWORD GetFileSize(HANDLE,DWORD*) { return bytes; }
BOOL WriteFile(HANDLE,const void*,DWORD n,DWORD *done,void*) { bytes=*done=n; return 1; }
BOOL FlushFileBuffers(HANDLE) { return 1; }
BOOL CloseHandle(HANDLE) { return 1; }
BOOL DeleteFileW(const wchar_t*) { if(locked) return 0; bytes=0; return 1; }

int main() {
    using namespace night;
    static shared::Area area;
    shared::area=&area;
    const wchar_t *base=L"";
    missing=true; begin(base); assert(shared::theme()==Light && !reads);
    assert(selectMode(base,Dark) && shared::theme()==Dark);
    assert(selectMode(base,Auto) && shared::theme()==Light);
    missing=false; area.theme=0;
    bytes=99; assert(choice(base)==Auto);
    prime(base); assert(shared::theme()==Dark);            // started with the car, before Qt
    begin(base); assert(reads==1 && shared::theme()==Dark);
    auto sample=[](unsigned value,unsigned ms=1000) { signal_=value; clock_+=ms; poll(clock_); return shared::theme(); };
    assert(sample(Light,20)==Dark && reads==1);
    assert(sample(Light)==Light);                          // the first real reading beats the stored value
    assert(sample(Dark)==Light && sample(Dark)==Light && sample(Light)==Light);
    clock_=0xfffff000u;
    assert(sample(Dark)==Light && sample(0)==Light && sample(Dark)==Light);
    assert(sample(Dark)==Light && sample(Dark)==Light && sample(Dark)==Dark);
    assert(sample(0)==Dark && sample(3)==Dark);
    assert(selectMode(base,Light) && shared::theme()==Light && choice(base)==Light);
    locked=true; assert(!selectMode(base,Auto) && !selectMode(base,Dark) && selected==Light); locked=false;
    assert(sample(Dark)==Light && selectMode(base,Auto) && shared::theme()==Dark && !bytes);
    assert(selectMode(base,Dark) && choice(base)==Dark && !selectMode(base,3));
    assert(sample(Light)==Dark && sample(Light,5000)==Dark && sample(Light)==Dark && sample(Light)==Dark);
    assert(car.current==Dark && sample(Light)==Dark && car.current==Light);
    assert(selectMode(base,Auto) && shared::theme()==Light);
    prime(base); assert(shared::theme()==Light);          // a late receiver must not overwrite the window
    assert(selectMode(base,Light)); area.theme=0; prime(base); assert(shared::theme()==Light);
    puts("OK");
}

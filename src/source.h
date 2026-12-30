#pragma once
// Puts the source of the car's internet back to its own SIM. The wireless test of 1.0.14 and 1.0.15 switched it to the radio's
// side, in the hope that the phone then gets from the hotspot to the radio. It does not: the radio loses its default route and
// reaches the hotspot no more (logi47). Nothing switches it any longer. A test cut short in one of those versions may have left it
// switched, and a file as a mark; a start that finds the file puts it back.
// Through IPI_Unknown::RequestTelematicsCommand, command 0x30f (CurrentInternetSource), as WLAN.exe does it.
#include "status.h"
namespace source {
using u8=unsigned char; using U=unsigned;
enum : U { Command=0x30f, SIM=2 };
static struct {
    void *(*instance)(); void (*make)(void*);
    int (*request)(const void*,int,U,U,U,U,const u8*); const void *telematics;
} api;
alignas(8) static U face[512];
static bool tried,able;
static bool load() {
    if(tried) return able;
    tried=true;
    HANDLE i=LoadLibraryW(L"IPILib.dll");
    const struct { void *to; const wchar_t *name; } all[]={
        {&api.instance,L"?GetInstance@IPI_ExternalInterface@@KAPAV1@XZ"},{&api.make,L"??_FIPI_ExternalInterface@@QAAXXZ"},
        {&api.request,L"?RequestTelematicsCommand@IPI_Unknown@@SA?AW4IPI_RESULT@@ABVNString@@HKKKKPAE@Z"},{&api.telematics,L"?IPI_APLNAME_TELEMATICS@@3VNString@@B"}};
    for(auto &a:all) { void *p=i ? (void*)GetProcAddressW(i,a.name) : 0; if(!p) { ihu_log(L"[source] the radio has no %s",a.name); return false; } memcpy(a.to,&p,sizeof p); }
    if(!api.instance()) api.make(face);                   // a singleton: made once, by whoever is first
    able=api.instance()!=0;
    return able;
}
static void repair(const wchar_t *base) {
    wchar_t file[320]; check::path(file,base,L"internet-source");
    HANDLE f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
    if(f==INVALID_HANDLE_VALUE) return;
    CloseHandle(f);
    const u8 v[4]={SIM,0,0,0};
    const int e=load() ? api.request(api.telematics,(int)Command,0,0,2,4,v) : -1;
    if(!e) DeleteFileW(file);
    ihu_log(L"[source] an earlier test had switched the car's internet; put back to the SIM: %d (0 is good)",e);
}
}

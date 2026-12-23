#ifndef R5K_QOL_BUILD_115_H
#define R5K_QOL_BUILD_115_H
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include "../enemy_autopause/sdk/include/dk2ml.h"

// In symtest the resolved image is synthetic; the local updater verifies
// the complete EXE/PDB hash pair separately from native symbol and byte guards.
typedef struct {
    unsigned camera, client, input, renderer, timestamp, image_size;
} Qol115Profile;
static const Qol115Profile qol115={0x1a67e0,0x110ede0,0x10e4870,0x110edd0,0x6b2bada8,0x1586000};

static inline bool qol115_symbol_tuple(const Qol115Profile *p,uintptr_t camera,uintptr_t client,uintptr_t input,uintptr_t renderer,uintptr_t *base){
    if(camera<p->camera)return false;
    uintptr_t image=camera-p->camera;
    if(!image||client!=image+p->client||input!=image+p->input||renderer!=image+p->renderer)return false;
    *base=image;
    return true;
}
static inline bool qol115_mapped_identity(uintptr_t image,const Qol115Profile *p){
    IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS64 nt; SIZE_T actual=0;
    HANDLE process=GetCurrentProcess();
    return ReadProcessMemory(process,(void*)image,&dos,sizeof dos,&actual)&&actual==sizeof dos&&
        dos.e_magic==IMAGE_DOS_SIGNATURE&&dos.e_lfanew>=(LONG)sizeof dos&&dos.e_lfanew<0x1000&&
        ReadProcessMemory(process,(void*)(image+dos.e_lfanew),&nt,sizeof nt,&actual)&&actual==sizeof nt&&
        nt.Signature==IMAGE_NT_SIGNATURE&&nt.FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64&&
        nt.OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC&&nt.FileHeader.TimeDateStamp==p->timestamp&&
        nt.OptionalHeader.SizeOfImage==p->image_size;
}
static inline bool qol_select_115(const DK2ML_API *loader,uintptr_t *base){
    if(!loader||!base||loader->GetGameVersion()!=116)return false;
    uintptr_t camera=(uintptr_t)loader->ResolveSymbol("GameClient::UpdateCamera");
    uintptr_t client=(uintptr_t)loader->ResolveSymbol("g_pGameClient");
    uintptr_t input=(uintptr_t)loader->ResolveSymbol("g_pGameInput");
    uintptr_t renderer=(uintptr_t)loader->ResolveSymbol("g_pRenderer");
    uintptr_t candidate=0;
    if(!qol115_symbol_tuple(&qol115,camera,client,input,renderer,&candidate)){
        loader->Log("QOL: native symbol tuple does not match DK2 1.16.");
        return false;
    }
    // Do not mistake a different live game image for symtest's synthetic base.
    HMODULE game=GetModuleHandleW(L"DoorKickers2.exe");
    if((game&&(uintptr_t)game!=candidate)||
       ((game||candidate==(uintptr_t)GetModuleHandleW(NULL))&&!qol115_mapped_identity(candidate,&qol115))){
        loader->Log("QOL: mapped executable identity rejected.");return false;
    }
    *base=candidate;return true;
}
#endif

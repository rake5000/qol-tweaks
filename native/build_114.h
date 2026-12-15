#ifndef R5K_QOL_BUILD_114_H
#define R5K_QOL_BUILD_114_H
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include "../enemy_autopause/sdk/include/dk2ml.h"

// DK2 114 has two exact executable profiles; DK2 115 has its own.
// In symtest the resolved image is synthetic; the local updater verifies
// the complete EXE/PDB hash pair separately from native symbol and byte guards.
typedef struct {
    unsigned camera, client, input, renderer, timestamp, image_size;
} Qol114Profile;
static const Qol114Profile qol114_a={0x1924d0,0x105d400,0x1032ea0,0x105d3f0,0x6b0f18c3,0x14c6000};
static const Qol114Profile qol114_b={0x187f60,0x1039c60,0x100f700,0x1039c50,0x6b0fe9fc,0x14a5000};
#define QOL_NATIVE_VERSION(v) ((v)==114||(v)==115)
static const Qol114Profile qol115={0x19ed10,0x10ec2b0,0x10c1d40,0x10ec2a0,0x6b212e63,0x155d000};
static bool qol_build_114b,qol_build_115;
#define QOL_PROFILE(a,b,c) (qol_build_115?(c):qol_build_114b?(b):(a))
#define QOL114(a,b) (qol_build_114b?(b):(a))

static inline bool qol114_symbol_tuple(const Qol114Profile *p,uintptr_t camera,uintptr_t client,uintptr_t input,uintptr_t renderer,uintptr_t *base){
    if(camera<p->camera)return false;
    uintptr_t image=camera-p->camera;
    if(!image||client!=image+p->client||input!=image+p->input||renderer!=image+p->renderer)return false;
    *base=image;
    return true;
}
static inline bool qol114_mapped_identity(uintptr_t image,const Qol114Profile *p){
    IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS64 nt; SIZE_T actual=0;
    HANDLE process=GetCurrentProcess();
    return ReadProcessMemory(process,(void*)image,&dos,sizeof dos,&actual)&&actual==sizeof dos&&
        dos.e_magic==IMAGE_DOS_SIGNATURE&&dos.e_lfanew>=(LONG)sizeof dos&&dos.e_lfanew<0x1000&&
        ReadProcessMemory(process,(void*)(image+dos.e_lfanew),&nt,sizeof nt,&actual)&&actual==sizeof nt&&
        nt.Signature==IMAGE_NT_SIGNATURE&&nt.FileHeader.Machine==IMAGE_FILE_MACHINE_AMD64&&
        nt.OptionalHeader.Magic==IMAGE_NT_OPTIONAL_HDR64_MAGIC&&nt.FileHeader.TimeDateStamp==p->timestamp&&
        nt.OptionalHeader.SizeOfImage==p->image_size;
}
static inline bool qol_select_114(const DK2ML_API *loader,uintptr_t *base){
    if(!loader||!base||!QOL_NATIVE_VERSION(loader->GetGameVersion()))return false;
    const unsigned version=loader->GetGameVersion();
    uintptr_t camera=(uintptr_t)loader->ResolveSymbol("GameClient::UpdateCamera");
    uintptr_t client=(uintptr_t)loader->ResolveSymbol("g_pGameClient");
    uintptr_t input=(uintptr_t)loader->ResolveSymbol("g_pGameInput");
    uintptr_t renderer=(uintptr_t)loader->ResolveSymbol("g_pRenderer");
    uintptr_t a=0,b=0,c=0;
    bool ma=version==114&&qol114_symbol_tuple(&qol114_a,camera,client,input,renderer,&a);
    bool mb=version==114&&qol114_symbol_tuple(&qol114_b,camera,client,input,renderer,&b);
    bool mc=version==115&&qol114_symbol_tuple(&qol115,camera,client,input,renderer,&c);
    if((unsigned)ma+(unsigned)mb+(unsigned)mc!=1){loader->Log("QOL: unsupported or ambiguous native symbol tuple.");return false;}
    uintptr_t candidate=mc?c:mb?b:a;
    const Qol114Profile *profile=mc?&qol115:mb?&qol114_b:&qol114_a;
    // Do not mistake a different live game image for symtest's synthetic base.
    HMODULE game=GetModuleHandleW(L"DoorKickers2.exe");
    if((game&&(uintptr_t)game!=candidate)||
       ((game||candidate==(uintptr_t)GetModuleHandleW(NULL))&&!qol114_mapped_identity(candidate,profile))){
        loader->Log("QOL: mapped executable identity rejected.");return false;
    }
    qol_build_114b=mb;qol_build_115=mc;*base=candidate;return true;
}
#endif

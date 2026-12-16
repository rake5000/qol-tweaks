#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../native/build_114.h"
#include "qol_ui.h"

// DK2 115 Workshop upload boundary, verified against the executable/PDB and
// SteamUGC v020 in workshop-description(1).md (2026-12-16).
enum { WORKSHOP_SETTER=0x2906cc, WORKSHOP_MOD_RETURN=0x136c4f };
static const DK2ML_API *workshop_api;
static uintptr_t workshop_base;
static bool workshop_installed,workshop_attempted,workshop_saved;
static wchar_t workshop_config[MAX_PATH];
// Referenced by the frameless Win64 bridge; never modify the caller's stack.
bool workshop_preserve_description;
uintptr_t workshop_mod_return;
extern void workshop_description_bridge(void);

typedef struct {unsigned rva;unsigned size;unsigned char bytes[24];} WorkshopGuard;
static const WorkshopGuard workshop_guards[]={
 {0x135283,4,{0x49,0x8b,0x7d,0x08}},
 {0x13528a,7,{0x48,0x89,0xbd,0x00,0x1b,0x00,0x00}},
 {0x1361ce,7,{0x4c,0x8b,0xa5,0x00,0x1b,0x00,0x00}},
 {0x136bd9,10,{0x4d,0x85,0xe4,0x75,0x1a,0xe8,0xed,0x96,0x15,0x00}},
 {0x136be3,4,{0x49,0x89,0x45,0x08}},
 {0x136c4a,7,{0xe8,0xd1,0x97,0x15,0x00,0x84,0xc0}},
 {0x49a59,5,{0xe8,0xc2,0x69,0x24,0x00}},
 {0x290452,3,{0x4d,0x8b,0xe9}},
 {0x29067f,6,{0xff,0x90,0x68,0x01,0x00,0x00}},
 {0x2906a9,6,{0xff,0x90,0x70,0x01,0x00,0x00}},
 {0x2906af,13,{0x48,0x8d,0x0d,0xca,0xb0,0x60,0x00,0xff,0x15,0xbc,0x87,0x4d,0x00}},
 {0x2906bc,16,{0x48,0x8b,0x15,0xed,0x4a,0x60,0x00,0x4d,0x8b,0xc5,0x48,0x8b,0x08,0x48,0x8b,0x01}},
 {WORKSHOP_SETTER,6,{0xff,0x90,0x78,0x01,0x00,0x00}},
 {0x2906d2,13,{0x48,0x8d,0x0d,0xa7,0xb0,0x60,0x00,0xff,0x15,0x99,0x87,0x4d,0x00}},
 {0x2906f3,6,{0xff,0x90,0x80,0x01,0x00,0x00}},
 {0x2908dd,6,{0xff,0x90,0x10,0x02,0x00,0x00}}
};
static bool workshop_match(uintptr_t address,const void *expected,size_t size){
 unsigned char actual[24];SIZE_T got=0;
 return size<=sizeof actual&&ReadProcessMemory(GetCurrentProcess(),(void*)address,actual,size,&got)&&got==size&&!memcmp(actual,expected,size);
}
// Verify the five register pushes and 30h local allocation underpinning
// the outer return address at relay RSP+60h. Decode only these instructions.
static bool workshop_frame_guard(uintptr_t base){
 unsigned char bytes[16];SIZE_T got=0;
 if(!ReadProcessMemory(GetCurrentProcess(),(void*)(base+0x290434),bytes,sizeof bytes,&got)||got!=sizeof bytes)return false;
 size_t pos=0;
 for(unsigned i=0;i<5;i++){
  if(pos>=sizeof bytes)return false;
  if(bytes[pos]==0x41)pos++;
  if(pos>=sizeof bytes||bytes[pos]<0x50||bytes[pos]>0x57)return false;
  pos++;
 }
 static const unsigned char sub[]={0x48,0x83,0xec,0x30};
 static const unsigned char sub_long[]={0x48,0x81,0xec,0x30,0,0,0};
 return (pos+sizeof sub<=sizeof bytes&&!memcmp(bytes+pos,sub,sizeof sub))||
        (pos+sizeof sub_long<=sizeof bytes&&!memcmp(bytes+pos,sub_long,sizeof sub_long));
}
static bool workshop_guard(uintptr_t base){
 if(!workshop_frame_guard(base))return false;
 for(size_t i=0;i<sizeof workshop_guards/sizeof *workshop_guards;i++){
  const WorkshopGuard *g=&workshop_guards[i];
  if(!workshop_match(base+g->rva,g->bytes,g->size))return false;
 }
 return true;
}
// The CALL uses a RIP-relative pointer, not an inline pointer or a second call.
// Allocate only a read-only pointer slot within positive signed disp32 reach.
static void *workshop_near_slot(uintptr_t base,uintptr_t next){
 SYSTEM_INFO si;GetSystemInfo(&si);
 uintptr_t gran=si.dwAllocationGranularity;
 uintptr_t candidate=(base+qol115.image_size+gran-1)&~(gran-1);
 uintptr_t limit=next+INT32_MAX;
 while(candidate<=limit){
  MEMORY_BASIC_INFORMATION mbi;
  if(!VirtualQuery((void*)candidate,&mbi,sizeof mbi))break;
  uintptr_t end=(uintptr_t)mbi.BaseAddress+mbi.RegionSize;
  if(end<=candidate)break;
  if(mbi.State==MEM_FREE&&end-candidate>=sizeof(void*)){
   void *slot=VirtualAlloc((void*)candidate,sizeof(void*),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
   if(slot){
    uintptr_t addr=(uintptr_t)slot;
    if(addr>=next&&addr-next<=INT32_MAX)return slot;
    VirtualFree(slot,0,MEM_RELEASE);
   }
  }
  candidate=(end+gran-1)&~(gran-1);
  if(candidate<end)break;
 }
 return NULL;
}
static bool workshop_install(uintptr_t base){
 if(!workshop_guard(base))return false;
 uintptr_t site=base+WORKSHOP_SETTER,next=site+6;
 void *slot=workshop_near_slot(base,next);
 if(!slot)return false;
 void *bridge=(void*)workshop_description_bridge;
 memcpy(slot,&bridge,sizeof bridge);
 DWORD old,ignored;
 if(!VirtualProtect(slot,sizeof bridge,PAGE_READONLY,&old)){VirtualFree(slot,0,MEM_RELEASE);return false;}
 unsigned char call[6]={0xff,0x15};
 int32_t displacement=(int32_t)((uintptr_t)slot-next);
 memcpy(call+2,&displacement,sizeof displacement);
 if(!workshop_guard(base)||!VirtualProtect((void*)site,sizeof call,PAGE_EXECUTE_READWRITE,&old)){
  VirtualFree(slot,0,MEM_RELEASE);return false;
 }
 workshop_mod_return=base+WORKSHOP_MOD_RETURN;
 memcpy((void*)site,call,sizeof call);
 VirtualProtect((void*)site,sizeof call,old,&ignored);
 FlushInstructionCache(GetCurrentProcess(),(void*)site,sizeof call);
 // Slot and relay remain valid for the game process lifetime.
 return true;
}
static void workshop_changed(const DK2ML_Option *o,void *u){
 (void)o;(void)u;
 if(!workshop_installed){workshop_preserve_description=workshop_saved;return;}
 if(WritePrivateProfileStringW(L"Workshop",L"PreserveDescription",workshop_preserve_description?L"1":L"0",workshop_config))
  workshop_saved=workshop_preserve_description;
 else {workshop_preserve_description=workshop_saved;workshop_api->Log("Workshop descriptions: could not save preference.");}
}
bool qol_workshop_description_visible(void){return workshop_installed;}
static void workshop_frame(const DK2ML_Event *event,void *user){
 (void)event;(void)user;
 if(workshop_attempted)return;
 workshop_attempted=true;
 workshop_installed=workshop_install(workshop_base);
 if(workshop_installed)workshop_api->Log("Workshop description preservation: ready; enabled=%u",(unsigned)workshop_preserve_description);
 else workshop_api->Log("Workshop description preservation: unavailable (native upload guard or relay allocation failed).");
}
int qol_workshop_description_init(const DK2ML_API *loader){
 if(loader->GetGameVersion()!=115)return 0;
 uintptr_t base=0;
 if(!qol_select_114(loader,&base)||!qol_build_115)return 0;
 if((uintptr_t)loader->ResolveSymbol("UGC_BeginUpdate")!=base+0x290420||
    (uintptr_t)loader->ResolveSymbol("GameGUI::Mods_OnUpload")!=base+0x136fb0||
    (uintptr_t)loader->ResolveSymbol("Editor::PublishToWorkshop")!=base+0x49150||
    !workshop_guard(base)){
  loader->Log("Workshop description preservation: unavailable (native upload bindings changed).");return 0;
 }
 const wchar_t *dir=loader->GetConfigDir();
 if(!dir||!dir[0]||wcslen(dir)+wcslen(L"workshop.ini")>=MAX_PATH)return 1;
 swprintf(workshop_config,MAX_PATH,L"%lsworkshop.ini",dir);
 workshop_preserve_description=workshop_saved=GetPrivateProfileIntW(L"Workshop",L"PreserveDescription",0,workshop_config)!=0;
 workshop_api=loader;workshop_base=base;
 DK2ML_Option o={0};o.structSize=sizeof o;o.type=DK2ML_OPTION_BOOL;
 o.label="Preserve Workshop descriptions";
 o.tooltip="Keep existing Steam Workshop descriptions unchanged when uploading mod updates. Edit descriptions directly on Steam. First-time uploads are unaffected.";
 o.value=&workshop_preserve_description;o.onChange=workshop_changed;
 if(qol_collect_option(&o)!=DK2ML_OK)return 1;
 return loader->Subscribe(DK2ML_EVENT_FRAME,workshop_frame,NULL)!=DK2ML_OK;
}

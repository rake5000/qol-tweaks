#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../native/build_115.h"

// Verified DK2 116 contracts: dk2-symbol-checks d2c2c9b,
// handover/116/workshop-description.md. All RVAs are EXE-relative.
enum { WORKSHOP_CAPACITY=8001, WORKSHOP_PATCH_COUNT=8 };
typedef struct {
 unsigned rva,size,operand;
 enum { BUFFER_REF, CAPACITY, PREFLIGHT } kind;
 unsigned char original[7];
} WorkshopPatch;
static const WorkshopPatch workshop_patches[WORKSHOP_PATCH_COUNT]={
 {0x13b30e,7,3,BUFFER_REF,{0x48,0x8d,0x15,0x27,0x7d,0xfa,0x00}},
 {0x13b315,6,2,CAPACITY,{0x41,0xb8,0x00,0x10,0x00,0x00}},
 {0x13b33b,7,2,BUFFER_REF,{0xc6,0x05,0xfa,0x7c,0xfa,0x00,0x00}},
 {0x139761,7,3,BUFFER_REF,{0x4c,0x8d,0x05,0xd4,0x98,0xfa,0x00}},
 {0x13977d,6,2,CAPACITY,{0x41,0xb9,0x00,0x10,0x00,0x00}},
 {0x13ac40,7,3,BUFFER_REF,{0x48,0x8d,0x0d,0xf5,0x83,0xfa,0x00}},
 {0x13ac5b,7,3,BUFFER_REF,{0x48,0x8d,0x15,0xda,0x83,0xfa,0x00}},
 {0x13b274,5,1,PREFLIGHT,{0xe8,0x27,0xfd,0xff,0xff}}
};
static const DK2ML_API *workshop_api;
static uintptr_t workshop_base;
static bool workshop_attempted;
static bool (*workshop_native_validate)(void *);
static bool workshop_matches(uintptr_t address,const void *expected,size_t size){
 unsigned char actual[13];SIZE_T got=0;
 return size<=sizeof actual&&ReadProcessMemory(GetCurrentProcess(),(void*)address,actual,size,&got)&&got==size&&!memcmp(actual,expected,size);
}
static bool workshop_guard(uintptr_t base){
 static const unsigned char branch[]={0x84,0xc0,0x75,0x35};
 static const unsigned char input_call[]={0xe8,0xa1,0x47,0x22,0x00};
 static const unsigned char copy_call[]={0xe8,0x33,0x60,0x63,0x00};
 static const unsigned char setter[]={0x48,0x8b,0x80,0x78,0x01,0x00,0x00,0xff,0x15,0xfa,0xbc,0x4d,0x00};
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  const WorkshopPatch *p=&workshop_patches[i];
  if(!workshop_matches(base+p->rva,p->original,p->size))return false;
 }
 return workshop_matches(base+0x13b279,branch,sizeof branch)&&
        workshop_matches(base+0x13978a,input_call,sizeof input_call)&&
        workshop_matches(base+0x13ac68,copy_call,sizeof copy_call)&&
        workshop_matches(base+0x29e221,setter,sizeof setter);
}
static bool workshop_fits(const char *description){
 if(!description)return true;
 // Stop at the first NUL; do not read beyond a shorter native allocation.
 for(size_t i=0;i<WORKSHOP_CAPACITY;i++)if(description[i]==0)return true;
 return false;
}
static bool workshop_validate(void *mod){
 if(!workshop_native_validate(mod))return false;
 const char *description;
 memcpy(&description,(const unsigned char*)mod+0x28,sizeof description);
 if(workshop_fits(description))return true;
 if(workshop_api)workshop_api->Log("Workshop description exceeds 8000 UTF-8 bytes; refusing to open upload dialog to avoid truncating the manifest.");
 return false;
}
static bool workshop_encode(uintptr_t base,uintptr_t buffer,uintptr_t relay,unsigned char result[WORKSHOP_PATCH_COUNT][7]){
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  const WorkshopPatch *p=&workshop_patches[i];
  memcpy(result[i],p->original,p->size);
  if(p->kind==CAPACITY){
   const uint32_t capacity=WORKSHOP_CAPACITY;
   memcpy(result[i]+p->operand,&capacity,4);
  }else{
   uintptr_t target=p->kind==BUFFER_REF?buffer:relay;
   uintptr_t next=base+p->rva+p->size;
   int64_t delta=(int64_t)target-(int64_t)next;
   if(delta<INT32_MIN||delta>INT32_MAX)return false;
   int32_t displacement=(int32_t)delta;
   memcpy(result[i]+p->operand,&displacement,4);
  }
 }
 return true;
}
// Stable RW data and separate RX relay within signed rel32 reach of all sites.
// Never enlarge the native 4096-byte field in place.
static void *workshop_allocate(uintptr_t base,size_t size){
 SYSTEM_INFO si;GetSystemInfo(&si);
 uintptr_t gran=si.dwAllocationGranularity;
 uintptr_t candidate=(base+qol115.image_size+gran-1)&~(gran-1);
 uintptr_t limit=base+0x139761+INT32_MAX;
 while(candidate<=limit&&size<=limit-candidate){
  MEMORY_BASIC_INFORMATION mbi;
  if(!VirtualQuery((void*)candidate,&mbi,sizeof mbi))break;
  uintptr_t end=(uintptr_t)mbi.BaseAddress+mbi.RegionSize;
  if(end<=candidate)break;
  if(mbi.State==MEM_FREE&&size<=end-candidate){
   void *allocation=VirtualAlloc((void*)candidate,size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
   if(allocation)return allocation;
  }
  candidate=(end+gran-1)&~(gran-1);
  if(candidate<end)break;
 }
 return NULL;
}
typedef struct {uintptr_t address;DWORD protection;} WorkshopPage;
static void workshop_restore_pages(WorkshopPage *pages,size_t count,size_t page_size){
 for(size_t i=0;i<count;i++){
  DWORD ignored;
  if(!VirtualProtect((void*)pages[i].address,page_size,pages[i].protection,&ignored)&&
     !VirtualProtect((void*)pages[i].address,page_size,pages[i].protection,&ignored)&&workshop_api)
   workshop_api->Log("Workshop description extension: failed to restore page protection at %p.",(void*)pages[i].address);
 }
}
static bool workshop_apply(uintptr_t base,unsigned char bytes[WORKSHOP_PATCH_COUNT][7]){
 SYSTEM_INFO si;GetSystemInfo(&si);
 size_t page_size=si.dwPageSize;
 WorkshopPage pages[WORKSHOP_PATCH_COUNT*2];size_t count=0;
 if(!workshop_guard(base))return false;
 // Acquire every affected page before writing any instruction. A failure
 // leaves all stock bytes untouched, including the validation call.
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  const WorkshopPatch *p=&workshop_patches[i];
  uintptr_t first=(base+p->rva)&~(uintptr_t)(page_size-1);
  uintptr_t last=(base+p->rva+p->size-1)&~(uintptr_t)(page_size-1);
  for(uintptr_t address=first;;address+=page_size){
   bool seen=false;for(size_t j=0;j<count;j++)if(pages[j].address==address)seen=true;
   if(!seen){
    DWORD protection;
    if(!VirtualProtect((void*)address,page_size,PAGE_EXECUTE_READWRITE,&protection)){
     workshop_restore_pages(pages,count,page_size);return false;
    }
    pages[count++]=(WorkshopPage){address,protection};
   }
   if(address==last)break;
  }
 }
 if(!workshop_guard(base)){workshop_restore_pages(pages,count,page_size);return false;}
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  const WorkshopPatch *p=&workshop_patches[i];memcpy((void*)(base+p->rva),bytes[i],p->size);
 }
 // All sites lie inside this range. On cache-flush failure roll back while
 // every page is still writable; the new allocation can then be released.
 bool ok=FlushInstructionCache(GetCurrentProcess(),(void*)(base+0x139761),0x13b342-0x139761)!=0;
 if(!ok){
  for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
   const WorkshopPatch *p=&workshop_patches[i];memcpy((void*)(base+p->rva),p->original,p->size);
  }
  FlushInstructionCache(GetCurrentProcess(),(void*)(base+0x139761),0x13b342-0x139761);
 }
 workshop_restore_pages(pages,count,page_size);
 return ok;
}
static bool workshop_install(uintptr_t base){
 if(!workshop_guard(base))return false;
 SYSTEM_INFO si;GetSystemInfo(&si);
 size_t data_size=(WORKSHOP_CAPACITY+si.dwPageSize-1)&~(size_t)(si.dwPageSize-1);
 unsigned char *buffer=workshop_allocate(base,data_size+si.dwPageSize);
 if(!buffer)return false;
 unsigned char *relay=buffer+data_size;
 // Direct CALL to a frameless absolute tail jump. The C wrapper receives
 // native RCX=sMod*, and the original return address and ABI stay intact.
 const unsigned char jump[]={0xff,0x25,0,0,0,0};
 void *target=(void*)workshop_validate;
 memcpy(relay,jump,sizeof jump);memcpy(relay+sizeof jump,&target,sizeof target);
 unsigned char bytes[WORKSHOP_PATCH_COUNT][7];DWORD old;
 if(!workshop_encode(base,(uintptr_t)buffer,(uintptr_t)relay,bytes)||
    !VirtualProtect(relay,si.dwPageSize,PAGE_EXECUTE_READ,&old)||
    !FlushInstructionCache(GetCurrentProcess(),relay,14)){
  VirtualFree(buffer,0,MEM_RELEASE);return false;
 }
 workshop_native_validate=(void*)(base+0x13afa0);
 if(!workshop_apply(base,bytes)){
  workshop_native_validate=NULL;VirtualFree(buffer,0,MEM_RELEASE);return false;
 }
 // Both allocations remain valid for the game process lifetime. The native
 // serializer allocates its own description; it never owns this buffer.
 return true;
}
static void workshop_frame(const DK2ML_Event *event,void *user){
 (void)event;(void)user;
 if(workshop_attempted)return;
 workshop_attempted=true;
 // First frame, before the Mods dialog can be opened. Symtest may have a
 // synthetic image; never patch it or an unverified live executable.
 if(!qol115_mapped_identity(workshop_base,&qol115)||!workshop_install(workshop_base))
  workshop_api->Log("Workshop description extension: unavailable (native guard or allocation failed).");
}
int qol_workshop_description_init(const DK2ML_API *loader){
 if(loader->GetGameVersion()!=116)return 0;
 uintptr_t base=0;
 if(!qol_select_115(loader,&base))return 0;
 workshop_api=loader;workshop_base=base;
 return loader->Subscribe(DK2ML_EVENT_FRAME,workshop_frame,NULL)!=DK2ML_OK;
}

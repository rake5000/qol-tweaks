#undef NDEBUG
#include "workshop_description.c"
#include <assert.h>

extern unsigned char workshop_test_call(uint64_t original_id,uintptr_t caller,void *ugc,uint64_t handle,const char *description);
static void *expected_ugc;
static const char *expected_description;
static unsigned calls;
static unsigned char native_result;
static unsigned char mock_setter(void *ugc,uint64_t handle,const char *description){
 assert(ugc==expected_ugc&&handle==UINT64_C(0x123456789abcdef0)&&description==expected_description);
 calls++;
 return native_result;
}
static void test_bridge(void){
 void *vtable[48]={0};
 vtable[47]=(void*)mock_setter;
 void *ugc=vtable;
 expected_ugc=&ugc;
 expected_description="Native description";
 const uint64_t handle=UINT64_C(0x123456789abcdef0);
 const uintptr_t caller=UINT64_C(0x140136c4f);
 workshop_mod_return=caller;
 workshop_preserve_description=false;
 native_result=1;
 assert(workshop_test_call(99,caller,&ugc,handle,expected_description)==1&&calls==1);
 workshop_preserve_description=true;
 workshop_test_call(99,caller,&ugc,handle,expected_description);
 assert(calls==1);
 // A newly created item has a populated update handle but original ID zero.
 assert(workshop_test_call(0,caller,&ugc,handle,expected_description)==1&&calls==2);
 // Map/editor and unknown callers must preserve native return and arguments.
 native_result=0;
 assert(workshop_test_call(99,UINT64_C(0x140049a5e),&ugc,handle,expected_description)==0&&calls==3);
 assert(workshop_test_call(99,caller+UINT64_C(0x100000000),&ugc,handle,expected_description)==0&&calls==4);
 // The original ID is 64-bit, not a 32-bit value.
 workshop_test_call(UINT64_C(0x100000000),caller,&ugc,handle,expected_description);
 assert(calls==4);
 workshop_preserve_description=false;
 assert(workshop_test_call(99,caller,&ugc,handle,expected_description)==0&&calls==5);
}
static void test_install(void){
 uintptr_t base=(uintptr_t)VirtualAlloc(NULL,qol115.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
 assert(base);
 // Five pushes, then 30h of locals: a synthetic prologue with the same stack contract.
 static const unsigned char frame[]={0x53,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x83,0xec,0x30};
 memcpy((void*)(base+0x290434),frame,sizeof frame);
 for(size_t i=0;i<sizeof workshop_guards/sizeof *workshop_guards;i++){
  const WorkshopGuard *g=&workshop_guards[i];
  memcpy((void*)(base+g->rva),g->bytes,g->size);
 }
 assert(workshop_guard(base));
 unsigned char *site=(unsigned char*)(base+WORKSHOP_SETTER);
 unsigned char before[6];memcpy(before,site,sizeof before);
 unsigned char *stack=(unsigned char*)(base+0x290434+sizeof frame-1);
 *stack=0x38;assert(!workshop_install(base)&&!memcmp(before,site,6));*stack=0x30;
 for(size_t i=0;i<sizeof workshop_guards/sizeof *workshop_guards;i++){
  unsigned char *p=(unsigned char*)(base+workshop_guards[i].rva);
  *p^=1;assert(!workshop_install(base));*p^=1;
  assert(!memcmp(before,site,6));
 }
 assert(workshop_install(base)&&site[0]==0xff&&site[1]==0x15);
 int32_t disp;memcpy(&disp,site+2,sizeof disp);
 uintptr_t slot=(uintptr_t)(site+6)+(intptr_t)disp;
 void *destination;memcpy(&destination,(void*)slot,sizeof destination);
 assert(destination==(void*)workshop_description_bridge&&workshop_mod_return==base+WORKSHOP_MOD_RETURN);
 assert(!workshop_install(base)); // Existing or conflicting patch is not overwritten.
 MEMORY_BASIC_INFORMATION mbi;
 assert(VirtualQuery((void*)slot,&mbi,sizeof mbi)&&mbi.Protect==PAGE_READONLY);
 assert(VirtualFree((void*)slot,0,MEM_RELEASE));
 assert(VirtualFree((void*)base,0,MEM_RELEASE));
}
DK2ML_Status qol_collect_option(const DK2ML_Option *o){(void)o;return DK2ML_OK;}
int main(void){
 test_bridge();test_install();
 puts("PASS: Workshop upload bridge policy, 64-bit original ID and caller, native argument/return preservation, frame/byte guards and six-byte indirect CALL.");
 return 0;
}

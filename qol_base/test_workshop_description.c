#undef NDEBUG
#include "workshop_description.c"
#include <assert.h>

typedef struct {unsigned char padding[0x28];const char *description;} FakeMod;
static FakeMod *expected_mod;
static bool native_valid;
static unsigned validation_calls;
static bool fake_validate(void *mod){
 assert(mod==expected_mod);validation_calls++;return native_valid;
}
static void test_preflight(void){
 // UTF-8 byte budget, not character count. Two-byte characters fill exactly
 // 8000 payload bytes. The next ASCII byte exceeds the limit.
 char long_text[8002];
 for(size_t i=0;i<8000;i+=2){long_text[i]=(char)0xc3;long_text[i+1]=(char)0xa4;}
 long_text[8000]=0;long_text[8001]=0;
 FakeMod mod={{0},long_text};expected_mod=&mod;
 workshop_native_validate=fake_validate;native_valid=true;
 assert(workshop_validate(&mod)&&validation_calls==1);
 long_text[8000]='x';
 assert(!workshop_validate(&mod)&&validation_calls==2);
 mod.description=NULL;assert(workshop_validate(&mod)&&validation_calls==3);
 mod.description="";assert(workshop_validate(&mod)&&validation_calls==4);
 mod.description="shortened";assert(workshop_validate(&mod)&&validation_calls==5);
 native_valid=false;assert(!workshop_validate(&mod)&&validation_calls==6);
}
static void populate(uintptr_t base){
 static const unsigned char branch[]={0x84,0xc0,0x75,0x35};
 static const unsigned char input_call[]={0xe8,0xa1,0x47,0x22,0x00};
 static const unsigned char copy_call[]={0xe8,0x33,0x60,0x63,0x00};
 static const unsigned char setter[]={0x48,0x8b,0x80,0x78,0x01,0x00,0x00,0xff,0x15,0xfa,0xbc,0x4d,0x00};
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  const WorkshopPatch *p=&workshop_patches[i];memcpy((void*)(base+p->rva),p->original,p->size);
 }
 memcpy((void*)(base+0x13b279),branch,sizeof branch);
 memcpy((void*)(base+0x13978a),input_call,sizeof input_call);
 memcpy((void*)(base+0x13ac68),copy_call,sizeof copy_call);
 memcpy((void*)(base+0x29e221),setter,sizeof setter);
}
static uintptr_t decoded_target(uintptr_t base,const WorkshopPatch *p,const unsigned char *instruction){
 int32_t displacement;memcpy(&displacement,instruction+p->operand,4);
 return base+p->rva+p->size+(intptr_t)displacement;
}
static void test_encode(void){
 uintptr_t base=UINT64_C(0x140000000),buffer=base+0x1600000,relay=buffer+0x2000;
 unsigned char bytes[WORKSHOP_PATCH_COUNT][7];
 assert(workshop_encode(base,buffer,relay,bytes));
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  const WorkshopPatch *p=&workshop_patches[i];
  for(unsigned j=0;j<p->size;j++)if(j<p->operand||j>=p->operand+4)assert(bytes[i][j]==p->original[j]);
  if(p->kind==CAPACITY){uint32_t capacity;memcpy(&capacity,bytes[i]+p->operand,4);assert(capacity==8001);}
  else {
   assert(decoded_target(base,p,bytes[i])==(p->kind==BUFFER_REF?buffer:relay));
   assert(decoded_target(base,p,p->original)==base+(p->kind==BUFFER_REF?0x10e303c:0x13afa0));
  }
 }
 assert(!workshop_encode(base,base+UINT64_C(0x90000000),relay,bytes));
 assert(!workshop_encode(base,buffer,base+UINT64_C(0x90000000),bytes));
 assert(workshop_encode(base,base-0x10000,base-0x8000,bytes));
}
static void test_install(void){
 uintptr_t base=(uintptr_t)VirtualAlloc(NULL,qol115.image_size,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
 assert(base);populate(base);
 unsigned char *adjacent=(unsigned char*)(base+0x10e403c);
 *adjacent=0x5a;
 assert(workshop_guard(base));
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++){
  unsigned char *p=(unsigned char*)(base+workshop_patches[i].rva);
  *p^=1;assert(!workshop_install(base));*p^=1;
  assert(workshop_guard(base));
 }
 unsigned char *branch=(unsigned char*)(base+0x13b279);
 *branch^=1;assert(!workshop_install(base));*branch^=1;
 assert(workshop_guard(base)&&workshop_install(base));
 uintptr_t buffer=decoded_target(base,&workshop_patches[0],(const unsigned char*)(base+workshop_patches[0].rva));
 const WorkshopPatch *preflight=&workshop_patches[WORKSHOP_PATCH_COUNT-1];
 uintptr_t relay=decoded_target(base,preflight,(const unsigned char*)(base+preflight->rva));
 assert(buffer&&relay>buffer&&relay-buffer>=8001);
 unsigned char bytes[WORKSHOP_PATCH_COUNT][7];
 assert(workshop_encode(base,buffer,relay,bytes));
 for(size_t i=0;i<WORKSHOP_PATCH_COUNT;i++)
  assert(!memcmp((const void*)(base+workshop_patches[i].rva),bytes[i],workshop_patches[i].size));
 // The original field and adjacent metadata are untouched.
 memset((void*)buffer,'a',8000);((char*)buffer)[8000]=0;
 assert(workshop_fits((const char*)buffer)&&*adjacent==0x5a);
 assert(!memcmp((void*)(base+0x29e221),"\x48\x8b\x80\x78\x01\x00\x00",7));
 MEMORY_BASIC_INFORMATION mbi;
 assert(VirtualQuery((void*)buffer,&mbi,sizeof mbi)&&mbi.Protect==PAGE_READWRITE);
 assert(VirtualQuery((void*)relay,&mbi,sizeof mbi)&&mbi.Protect==PAGE_EXECUTE_READ);
 assert(VirtualQuery((void*)(base+0x13b30e),&mbi,sizeof mbi)&&mbi.Protect==PAGE_READWRITE);
 assert(!workshop_install(base)); // Do not overwrite any pre-existing patch.
 assert(workshop_native_validate==(void*)(base+0x13afa0));
 // Exercise the actual relay without executing any proprietary code.
 FakeMod mod={{0},"edited description"};expected_mod=&mod;
 native_valid=true;workshop_native_validate=fake_validate;
 bool (*validate)(void*)=(void*)relay;
 assert(validate(&mod));native_valid=false;assert(!validate(&mod));
 // Synthetic image only: no game code can access these pages.
 assert(VirtualFree((void*)base,0,MEM_RELEASE));
 assert(VirtualFree((void*)buffer,0,MEM_RELEASE));
 workshop_native_validate=NULL;
}
int main(void){
 test_preflight();test_encode();test_install();
 puts("PASS: Workshop 8000-byte limit, native validation, all five references and two capacity operands, preflight relay, byte guards, native setter unchanged.");
 return 0;
}

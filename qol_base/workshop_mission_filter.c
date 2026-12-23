#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../native/build_115.h"

// Verified DK2 116 contracts: dk2-symbol-checks 260c038,
// handover/116/workshop-mission-filter.md.
static const DK2ML_API *mf_api;
static uintptr_t mf_base;
static bool mf_attempted, mf_enabled=true, mf_active;
static wchar_t mf_config[MAX_PATH];
static void *mf_gui, *mf_controls, *mf_checkbox;
static void **mf_client_slot;
static void *(*mf_get_result)(const void *);
static void *(*mf_clone)(const void *);
static void (*mf_set_state)(void *,int,bool);
static void (*mf_get_filters)(const char **,int *);
static void (*mf_filter)(void *,const char *,int);
static const char mf_name[]="#Rake5000_OnlyUnplayed";
static const unsigned char mf_predicate_bytes[]={0x8b,0x83,0x9c,0,0,0,0xa8,0x0d};
static const unsigned char mf_open_bytes[]={0x48,0x8b,0x90,0xe0,0x03,0x00,0x00,0x48,0x85,0xd2,0x74,0x05,0x80,0x3a,0x00,0x75,0x06,0x33,0xd2,0x85,0xdb,0x74,0x0b,0x44,0x8b,0xc3,0x49,0x8b,0xcd,0xe8,0xae,0xe2,0xff,0xff};
void *mf_predicate_resume,*mf_predicate_reject,*mf_open_resume,*mf_open_force;
extern void mf_predicate_bridge(void);
extern void mf_open_bridge(void);

static bool mf_matches(uintptr_t address,const unsigned char *expected,size_t size){
 unsigned char actual[sizeof mf_open_bytes];SIZE_T got=0;
 return size<=sizeof actual&&ReadProcessMemory(GetCurrentProcess(),(void*)address,actual,size,&got)&&got==size&&!memcmp(actual,expected,size);
}
static uint32_t mf_u32(const void *p,size_t offset){
 uint32_t v;memcpy(&v,(const unsigned char*)p+offset,sizeof v);return v;
}
static void *mf_ptr(const void *p,size_t offset){
 void *v;memcpy(&v,(const unsigned char*)p+offset,sizeof v);return v;
}
static bool mf_live(void){
 if(!mf_gui||!mf_controls||!mf_checkbox)return false;
 // Resolve live objects before dereferencing any previously retained pointer.
 void *controls=mf_api->GuiFind(NULL,"#workshop_controls");
 if(controls!=mf_controls||!mf_api->GuiIsShown(controls))return false;
 void *sort=mf_api->GuiFind(controls,"#workshop_sort_type");
 void *parent=sort?mf_api->GuiParent(sort):NULL;
 void *box=parent?mf_api->GuiFind(parent,mf_name):NULL;
 return box&&box==mf_checkbox&&mf_api->GuiParent(box)==parent&&mf_api->GuiIsShown(box);
}
static bool mf_recorded(void *card){
 if(!card||mf_u32(card,0x30)==0x7c377162)return false;
 void *list=NULL;
 void *p=card;
 for(unsigned depth=0;p&&depth<=2;depth++){
  void *candidate=mf_api->GuiFind(p,"#MapListIndex");
  if(candidate&&mf_api->GuiFind(p,"#MapBundleIndex")){list=candidate;break;}
  if(depth<2)p=mf_api->GuiParent(p);
 }
 if(!list)return false;
 void *vt=mf_ptr(list,0);
 if(!vt)return false;
 const void *(*get_data)(const void *)=mf_ptr(vt,0xb8);
 const void *data=get_data?get_data(list):NULL;
 if(!data)return false;
 uint32_t index=mf_u32(data,8);
 void *client=*mf_client_slot;
 if(!client)return false;
 void **maps=mf_ptr(client,0xfe2d0);
 if(!maps||index>=mf_u32(client,0xfe2d8)||!maps[index])return false;
 // A non-null MapStats is a result, even if its star count is zero.
 return mf_get_result(maps[index])!=NULL;
}
bool mf_exclude(void *card){return mf_active&&mf_recorded(card);}

static int mf_filter_pre(DK2ML_Regs *r,void *user){
 (void)user;r->scratch[0]=mf_active;
 mf_active=mf_enabled&&(void*)r->rcx==mf_gui&&mf_live();
 return DK2ML_CALL_ORIGINAL;
}
static void mf_filter_post(DK2ML_Regs *r,void *user){(void)user;mf_active=r->scratch[0]!=0;}

bool mf_open(void *gui,void *menu){
 mf_gui=mf_controls=mf_checkbox=NULL;
 if(!gui||!menu)return false;
 void *controls=mf_api->GuiFind(menu,"#workshop_controls");
 void *sort=controls?mf_api->GuiFind(controls,"#workshop_sort_type"):NULL;
 void *parent=sort?mf_api->GuiParent(sort):NULL;
 if(!parent||!mf_api->GuiIsShown(controls))return false;
 void *box=mf_api->GuiFind(parent,mf_name);
 if(!box){
  void *donor=mf_api->GuiFind(NULL,"#include_screenshot_replay");
  if(!donor)return false;
  box=mf_clone(donor);
  if(!box)return false;
  void *vt=mf_ptr(box,0);
  void (*set_name)(void *,const char *)=vt?mf_ptr(vt,0xd8):NULL;
  if(!set_name)return false;
  set_name(box,mf_name);
  if(mf_api->GuiAddChild(parent,box)!=DK2ML_OK)return false;
 }
 if(mf_api->GuiParent(box)!=parent)return false;
 // The cloned Checkbox has lb alignment. Position to the right of
 // the native sort background; leave its original children/states intact.
 void *children[16];int n=mf_api->GuiChildren(box,children,16);
 bool label=false;
 for(int i=0;i<n&&i<16;i++){
  if(mf_api->GuiSetText(children[i],"Only unplayed")==DK2ML_OK){label=true;break;}
 }
 if(!label||mf_api->GuiSetOrigin(box,440.0f,0.0f)!=DK2ML_OK){
  mf_api->GuiShow(box,0);return false;
 }
 mf_set_state(box,mf_enabled?1:0,false);
 mf_api->GuiShow(box,1);
 mf_gui=gui;mf_controls=controls;mf_checkbox=box;
 if(!mf_live()){mf_api->GuiShow(box,0);mf_gui=mf_controls=mf_checkbox=NULL;return false;}
 return mf_enabled;
}
static int mf_click_pre(DK2ML_Regs *r,void *user){
 (void)user;r->scratch[0]=0;
 if((void*)r->rcx==mf_checkbox&&mf_live()){
  r->scratch[0]=(uintptr_t)mf_checkbox;r->scratch[1]=mf_u32(mf_checkbox,0x388);
 }
 return DK2ML_CALL_ORIGINAL;
}
static void mf_click_post(DK2ML_Regs *r,void *user){
 (void)user;
 if(!r->scratch[0]||(void*)r->scratch[0]!=mf_checkbox||!mf_live())return;
 uint32_t state=mf_u32(mf_checkbox,0x388);
 if(state>1||state==r->scratch[1])return;
 mf_enabled=state==1;
 if(mf_config[0]&&!WritePrivateProfileStringW(L"Workshop",L"OnlyUnplayed",mf_enabled?L"1":L"0",mf_config))
  mf_api->Log("Workshop mission filter: preference could not be saved.");
 const char *search=NULL;int sort=0;
 mf_get_filters(&search,&sort);
 mf_filter(mf_gui,search,sort);
}

static bool mf_guard(uintptr_t base){
 static const unsigned char get_filters[]={0x40,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41};
 static const unsigned char filter[]={0x40,0x55,0x53,0x56,0x57,0x41,0x56,0x48,0x8d,0xac,0x24,0xe0,0xff,0xfd,0xff,0xb8};
 static const unsigned char create[]={0x4c,0x8b,0xdc,0x55,0x56,0x49,0x8d,0xab,0x58,0xfe,0xff,0xff,0x48,0x81,0xec,0x98};
 static const unsigned char result[]={0x48,0x8b,0x11,0x4c,0x8b,0xd1,0x48,0x85,0xd2,0x74,0x2f};
 static const unsigned char clone[]={0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20};
 static const unsigned char state[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18};
 static const unsigned char click[]={0x40,0x53,0x48,0x83,0xec,0x30,0x80,0xb9,0x90,0,0,0,0,0x48,0x8b,0xd9};
 return mf_matches(base+0x107d06,mf_predicate_bytes,sizeof mf_predicate_bytes)&&
  mf_matches(base+0x1094c0,mf_open_bytes,sizeof mf_open_bytes)&&
  mf_matches(base+0xf27c0,get_filters,sizeof get_filters)&&mf_matches(base+0x107790,filter,sizeof filter)&&
  mf_matches(base+0x107f50,create,sizeof create)&&mf_matches(base+0x1ac350,result,sizeof result)&&
  mf_matches(base+0xe8180,clone,sizeof clone)&&mf_matches(base+0xdb9e0,state,sizeof state)&&mf_matches(base+0xdb8d0,click,sizeof click);
}
static bool mf_encode_jump(uintptr_t site,uintptr_t target,unsigned char *out,size_t size){
 int64_t delta=(int64_t)target-(int64_t)(site+5);
 if(size<5||delta<INT32_MIN||delta>INT32_MAX)return false;
 int32_t d=(int32_t)delta;out[0]=0xe9;memcpy(out+1,&d,4);memset(out+5,0x90,size-5);return true;
}
static unsigned char *mf_allocate(uintptr_t base){
 SYSTEM_INFO si;GetSystemInfo(&si);
 uintptr_t gran=si.dwAllocationGranularity;
 uintptr_t candidate=(base+qol115.image_size+gran-1)&~(gran-1);
 uintptr_t limit=base+0x107d06+INT32_MAX;
 while(candidate<=limit&&si.dwPageSize<=limit-candidate){
  MEMORY_BASIC_INFORMATION mbi;
  if(!VirtualQuery((void*)candidate,&mbi,sizeof mbi))break;
  uintptr_t end=(uintptr_t)mbi.BaseAddress+mbi.RegionSize;
  if(end<=candidate)break;
  if(mbi.State==MEM_FREE&&si.dwPageSize<=end-candidate){
   void *p=VirtualAlloc((void*)candidate,si.dwPageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
   if(p)return p;
  }
  candidate=(end+gran-1)&~(gran-1);if(candidate<end)break;
 }
 return NULL;
}
static void mf_relay(unsigned char *p,void *target){
 static const unsigned char jump[]={0xff,0x25,0,0,0,0};
 memcpy(p,jump,sizeof jump);memcpy(p+sizeof jump,&target,sizeof target);
}
static bool mf_install(uintptr_t base){
 if(!mf_guard(base))return false;
 unsigned char *relay=mf_allocate(base);
 if(!relay)return false;
 uintptr_t predicate=base+0x107d06,opening=base+0x1094c0;
 unsigned char p[6],o[7];DWORD old,pp,op,ignored;
 mf_relay(relay,(void*)mf_predicate_bridge);mf_relay(relay+16,(void*)mf_open_bridge);
 if(!mf_encode_jump(predicate,(uintptr_t)relay,p,sizeof p)||
    !mf_encode_jump(opening,(uintptr_t)relay+16,o,sizeof o)||
    !VirtualProtect(relay,32,PAGE_EXECUTE_READ,&old)||!FlushInstructionCache(GetCurrentProcess(),relay,32))goto fail;
 mf_client_slot=(void**)(base+0x110ede0);
 mf_get_result=(void*)(base+0x1ac350);mf_clone=(void*)(base+0xe8180);mf_set_state=(void*)(base+0xdb9e0);
 mf_get_filters=(void*)(base+0xf27c0);mf_filter=(void*)(base+0x107790);
 mf_predicate_resume=(void*)(base+0x107d0c);mf_predicate_reject=(void*)(base+0x107cb7);
 mf_open_resume=(void*)(base+0x1094c7);mf_open_force=(void*)(base+0x1094d7);
 // Scope the interior predicate to each native filter invocation. Install
 // entry callbacks before making either interior branch reachable.
 void *filter_target=(void*)(base+0x107790),*click_target=(void*)(base+0xdb8d0);
 if(mf_api->CreateSafeHook(filter_target,mf_filter_pre,mf_filter_post,NULL)!=DK2ML_OK||
    mf_api->CreateSafeHook(click_target,mf_click_pre,mf_click_post,NULL)!=DK2ML_OK||
    mf_api->EnableHook(filter_target)!=DK2ML_OK||mf_api->EnableHook(click_target)!=DK2ML_OK)goto fail_hooks;
 if(!VirtualProtect((void*)predicate,sizeof p,PAGE_EXECUTE_READWRITE,&pp))goto fail_hooks;
 if(!VirtualProtect((void*)opening,sizeof o,PAGE_EXECUTE_READWRITE,&op)){
  VirtualProtect((void*)predicate,sizeof p,pp,&ignored);goto fail_hooks;
 }
 bool ok=mf_matches(predicate,mf_predicate_bytes,sizeof mf_predicate_bytes)&&mf_matches(opening,mf_open_bytes,sizeof mf_open_bytes);
 if(ok){
  memcpy((void*)predicate,p,sizeof p);memcpy((void*)opening,o,sizeof o);
  ok=FlushInstructionCache(GetCurrentProcess(),(void*)predicate,opening+sizeof o-predicate)!=0;
  if(!ok){
   memcpy((void*)predicate,mf_predicate_bytes,sizeof p);memcpy((void*)opening,mf_open_bytes,sizeof o);
   FlushInstructionCache(GetCurrentProcess(),(void*)predicate,opening+sizeof o-predicate);
  }
 }
 VirtualProtect((void*)opening,sizeof o,op,&ignored);
 VirtualProtect((void*)predicate,sizeof p,pp,&ignored);
 if(ok)return true;
fail_hooks:
 mf_api->DisableHook((void*)(base+0x107790));mf_api->DisableHook((void*)(base+0xdb8d0));
fail:
 VirtualFree(relay,0,MEM_RELEASE);return false;
}
static void mf_frame(const DK2ML_Event *event,void *user){
 (void)event;(void)user;
 if(mf_attempted)return;
 mf_attempted=true;
 if(!qol115_mapped_identity(mf_base,&qol115)||!mf_install(mf_base))
  mf_api->Log("Workshop mission filter: unavailable (native guard or hook installation failed).");
}
int qol_workshop_mission_filter_init(const DK2ML_API *loader){
 if(loader->GetGameVersion()!=116)return 0;
 if(!qol_select_115(loader,&mf_base))return 0;
 mf_api=loader;
 if(!loader->GuiFind||!loader->GuiParent||!loader->GuiChildren||!loader->GuiIsShown||!loader->GuiShow||
    !loader->GuiSetText||!loader->GuiAddChild||!loader->GuiSetOrigin)return 0;
 const wchar_t *dir=loader->GetConfigDir();
 if(dir&&dir[0]&&wcslen(dir)+wcslen(L"workshop-filter.ini")<MAX_PATH){
  swprintf(mf_config,MAX_PATH,L"%lsworkshop-filter.ini",dir);
  mf_enabled=GetPrivateProfileIntW(L"Workshop",L"OnlyUnplayed",1,mf_config)!=0;
 }
 return loader->Subscribe(DK2ML_EVENT_FRAME,mf_frame,NULL)!=DK2ML_OK;
}

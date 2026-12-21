#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../native/build_115.h"
#include "qol_ui.h"

static const DK2ML_API *pie_api;
static bool brightness_installed,brightness_attempted;
static bool saved_brightness=true;
static wchar_t brightness_config[MAX_PATH];
static uintptr_t pie_brightness_site;
// 116 leaves XMM9 zeroed, XMM4 = distance - 0.8, XMM0 = 0.8 and XMM1 = XMM14 = 1.
static const unsigned char pie_brightness_original_115[]={
 0xbe,1,0,0,0,0xf3,0x0f,0x5e,0xe0,0xf3,0x0f,0x5d,0xcc,0xf3,0x44,0x0f,0x5f,0xc9
};
static const unsigned char pie_prefix_115[]={
 0xf3,0x0f,0x10,0x05,0xa1,0xbc,0x68,0,0x41,0x0f,0x28,0xce,
 0xf3,0x0f,0x5c,0xe0,0x45,0x0f,0x57,0xc9
};
static const unsigned char pie_action_115[]={0x44,0x8b,0xb6,0xf0,1,0,0};
static const unsigned char pie_full_115[]={0xf3,0x44,0x0f,0x10,0x35,0x66,0xc4,0x68,0};
bool pie_full_brightness=true;
void *pie_brightness_resume;
extern void pie_brightness_bridge_115(void);

static bool pie_read(uintptr_t p,void *out,size_t size){
 SIZE_T got=0;return p&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,size,&got)&&got==size;
}
static void load_brightness(void){
 pie_full_brightness=saved_brightness=GetPrivateProfileIntW(L"PieBrightness",L"FullPreviewBrightness",1,brightness_config)!=0;
}
static bool save_brightness(void){
 return WritePrivateProfileStringW(L"PieBrightness",L"FullPreviewBrightness",pie_full_brightness?L"1":L"0",brightness_config)!=0;
}
static void brightness_changed(const DK2ML_Option *o,void *u){
 (void)o;(void)u;
 if(!brightness_installed){pie_full_brightness=saved_brightness;return;}
 if(save_brightness())saved_brightness=pie_full_brightness;
 else {pie_full_brightness=saved_brightness;pie_api->Log("Pie preview brightness: could not save preference");}
}
bool qol_pie_brightness_visible(void){return brightness_installed;}
static bool pie_guard_115(uintptr_t base){
 unsigned char bytes[sizeof pie_prefix_115];
 uint32_t full=0,threshold=0;
 return pie_read(base+0x186891,bytes,sizeof pie_action_115)&&!memcmp(bytes,pie_action_115,sizeof pie_action_115)&&
        pie_read(base+0x186255,bytes,sizeof pie_full_115)&&!memcmp(bytes,pie_full_115,sizeof pie_full_115)&&
        pie_read(base+0x8126c4,&full,4)&&full==0x3f800000&&
        pie_read(base+0x81266c,&threshold,4)&&threshold==0x3f4ccccd&&
        pie_read(base+0x1869c3,bytes,sizeof bytes)&&!memcmp(bytes,pie_prefix_115,sizeof bytes)&&
        pie_read(base+0x1869e9,bytes,2)&&bytes[0]==0xeb&&bytes[1]==0x71;
}
static bool pie_install_brightness(void){
 unsigned char original[sizeof pie_brightness_original_115];
 const size_t size=sizeof original;
 if(!pie_guard_115(pie_brightness_site-0x1869d7)||
    !pie_read(pie_brightness_site,original,size)||memcmp(original,pie_brightness_original_115,size))return false;
 unsigned char jump[sizeof original]={0xff,0x25,0,0,0,0};
 void *bridge=(void*)pie_brightness_bridge_115;
 memcpy(jump+6,&bridge,8);
 memset(jump+14,0x90,size-14);
 DWORD protection,ignored;
 if(!VirtualProtect((void*)pie_brightness_site,size,PAGE_EXECUTE_READWRITE,&protection))return false;
 pie_brightness_resume=(void*)(pie_brightness_site+size);
 memcpy((void*)pie_brightness_site,jump,size);
 VirtualProtect((void*)pie_brightness_site,size,protection,&ignored);
 FlushInstructionCache(GetCurrentProcess(),(void*)pie_brightness_site,size);
 return true;
}

static void pie_brightness_frame(const DK2ML_Event *event,void *user){
 (void)event;(void)user;
 if(brightness_attempted)return;
 brightness_attempted=true;
 if(!pie_install_brightness()){
  pie_api->Log("Pie preview brightness: unavailable (native fade block changed or already patched).");
  return;
 }
 brightness_installed=true;
}
int qol_pie_brightness_init(const DK2ML_API *loader){
 pie_api=loader;
 uintptr_t base=0;
 if(!qol_select_115(loader,&base))return 0;
 uintptr_t preview=(uintptr_t)loader->ResolveSymbol("GameRenderer::RenderPaths_HoverFOVPreview");
 if(preview!=base+0x186130){
  loader->Log("Pie preview brightness: unsupported preview symbol.");
  return 0;
 }
 pie_brightness_site=preview+0x8a7;
 const wchar_t *dir=loader->GetConfigDir();
 if(!dir||!dir[0]||wcslen(dir)+wcslen(L"pie-brightness.ini")>=MAX_PATH)return 1;
 swprintf(brightness_config,MAX_PATH,L"%lspie-brightness.ini",dir);
 load_brightness();
 DK2ML_Option o={0};o.structSize=sizeof o;o.type=DK2ML_OPTION_BOOL;
 o.label="Disable FOV preview fading";
 o.tooltip="Keep the blue FOV indicator at full brightness when drawing pie, look and strafe directions, regardless of cursor distance.";
 o.value=&pie_full_brightness;o.onChange=brightness_changed;
 if(qol_collect_option(&o)!=DK2ML_OK)return 1;
 return loader->Subscribe(DK2ML_EVENT_FRAME,pie_brightness_frame,NULL)!=DK2ML_OK;
}

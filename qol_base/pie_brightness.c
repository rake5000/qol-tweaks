#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../native/build_114.h"
#include "qol_ui.h"

static const DK2ML_API *pie_api;
static bool pie_modern,pie_114_b,pie_115,brightness_installed,brightness_attempted;
static bool saved_brightness=true;
static wchar_t brightness_config[MAX_PATH];
static uintptr_t pie_brightness_site;
static const unsigned char pie_brightness_original[]={
 0xf3,0x44,0x0f,0x5f,0xd9,                    // maxss xmm11, xmm1
 0xf3,0x44,0x0f,0x11,0x9d,0x18,0x02,0,0      // movss [rbp+0x218], xmm11
};
static const unsigned char pie_brightness_original_113[]={
 0x45,0x0f,0x57,0xe4,        // xorps xmm12, xmm12
 0xf3,0x0f,0x5e,0xc1,        // divss xmm0, xmm1
 0xf3,0x0f,0x5d,0xd0,        // minss xmm2, xmm0
 0xf3,0x44,0x0f,0x5f,0xe2   // maxss xmm12, xmm2
};
/* 114-B uses XMM10 as the full-brightness value, XMM11 as output
   and a RIP-relative divisor. The bridge preserves the native divisor. */
static const unsigned char pie_brightness_original_114_b[]={
 0x45,0x0f,0x57,0xdb,
 0xf3,0x0f,0x5e,0x05,0x3d,0x9e,0x5f,0x00,
 0xf3,0x0f,0x5d,0xd0,
 0xf3,0x44,0x0f,0x5f,0xda
};
// 115 leaves XMM9 zeroed, XMM4 = distance - 0.8, XMM0 = 0.8 and XMM1 = XMM14 = 1.
static const unsigned char pie_brightness_original_115[]={
 0xbe,1,0,0,0,0xf3,0x0f,0x5e,0xe0,0xf3,0x0f,0x5d,0xcc,0xf3,0x44,0x0f,0x5f,0xc9
};
static const unsigned char pie_prefix_115[]={
 0xf3,0x0f,0x10,0x05,0x41,0x76,0x68,0,0x41,0x0f,0x28,0xce,
 0xf3,0x0f,0x5c,0xe0,0x45,0x0f,0x57,0xc9
};
static const unsigned char pie_action_115[]={0x44,0x8b,0xb6,0xf0,1,0,0};
static const unsigned char pie_full_115[]={0xf3,0x44,0x0f,0x10,0x35,6,0x7e,0x68,0};
const float *pie_brightness_divisor_114_b;
bool pie_full_brightness=true;
void *pie_brightness_resume;
extern void pie_brightness_bridge(void);
extern void pie_brightness_bridge_113(void);
extern void pie_brightness_bridge_114_b(void);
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
 return pie_read(base+0x186661,bytes,sizeof pie_action_115)&&!memcmp(bytes,pie_action_115,sizeof pie_action_115)&&
        pie_read(base+0x186025,bytes,sizeof pie_full_115)&&!memcmp(bytes,pie_full_115,sizeof pie_full_115)&&
        pie_read(base+0x80de34,&full,4)&&full==0x3f800000&&
        pie_read(base+0x80dddc,&threshold,4)&&threshold==0x3f4ccccd&&
        pie_read(base+0x186793,bytes,sizeof bytes)&&!memcmp(bytes,pie_prefix_115,sizeof bytes)&&
        pie_read(base+0x1867b9,bytes,2)&&bytes[0]==0xeb&&bytes[1]==0x71;
}
static bool pie_install_brightness(void){
 unsigned char original[sizeof pie_brightness_original_114_b];
 const unsigned char *expected=pie_115?pie_brightness_original_115:pie_114_b?pie_brightness_original_114_b:pie_modern?pie_brightness_original_113:pie_brightness_original;
 size_t size=pie_115?sizeof pie_brightness_original_115:pie_114_b?sizeof pie_brightness_original_114_b:pie_modern?sizeof pie_brightness_original_113:sizeof pie_brightness_original;
 if(pie_115&&!pie_guard_115(pie_brightness_site-0x1867a7))return false;
 if(!pie_read(pie_brightness_site,original,size)||memcmp(original,expected,size))return false;
 if(pie_114_b){
  static const unsigned char expected_tail[]={0xeb,0x4b};
  unsigned char tail[sizeof expected_tail];
  if(!pie_read(pie_brightness_site+size,tail,sizeof tail)||memcmp(tail,expected_tail,sizeof tail))return false;
  pie_brightness_divisor_114_b=(const float*)(pie_brightness_site+12+0x5f9e3d);
 }
 unsigned char jump[sizeof pie_brightness_original_114_b]={0xff,0x25,0,0,0,0};
 void *bridge=pie_115?(void*)pie_brightness_bridge_115:pie_114_b?(void*)pie_brightness_bridge_114_b:pie_modern?(void*)pie_brightness_bridge_113:(void*)pie_brightness_bridge;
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
 pie_api->Log("Pie preview brightness: ready (QOL Tweaks); enabled=%u",(unsigned)pie_full_brightness);
}
int qol_pie_brightness_init(const DK2ML_API *loader){
 pie_api=loader;
 const unsigned version=loader->GetGameVersion();
 uintptr_t base=0;
 pie_modern=version>=113;pie_114_b=false;
 pie_115=version==115;
 if(version==114||pie_115){
  if(!qol_select_114(loader,&base))return 0;
  pie_114_b=qol_build_114b;
 }else if(version==112||version==113){
  uintptr_t camera=(uintptr_t)loader->ResolveSymbol("GameClient::UpdateCamera");
  uintptr_t camera_rva=version==113?0x1920e0:0x187f70;
  if(camera<=camera_rva)return 0;
  base=camera-camera_rva;
 }else return 0;
 uintptr_t preview=(uintptr_t)loader->ResolveSymbol("GameRenderer::RenderPaths_HoverFOVPreview");
 uintptr_t expected=pie_115?0x185f00:pie_114_b?0x1710d0:version==114?0x17b530:version==113?0x17b400:0x171160;
 if(preview!=base+expected){
  loader->Log("Pie preview brightness: unsupported preview symbol.");
  return 0;
 }
 pie_brightness_site=preview+(pie_115?0x8a7:pie_114_b?0x79f:pie_modern?0x72d:0x9dc);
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

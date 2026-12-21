#undef NDEBUG
#include <assert.h>
#include "pie_brightness.c"
extern float pie_test_fade_115(int action,float distance_minus_threshold);
static void fake_log(const char *format,...){(void)format;}
DK2ML_Status qol_collect_option(const DK2ML_Option *o){(void)o;return DK2ML_OK;}
static void test_preferences(void){
 wchar_t dir[MAX_PATH];
 assert(GetTempPathW(MAX_PATH,dir));
 assert(GetTempFileNameW(dir,L"pbn",0,brightness_config));
 load_brightness();assert(pie_full_brightness&&saved_brightness);
 brightness_installed=true;pie_full_brightness=false;brightness_changed(NULL,NULL);
 assert(!saved_brightness&&GetPrivateProfileIntW(L"PieBrightness",L"FullPreviewBrightness",1,brightness_config)==0);
 pie_full_brightness=true;load_brightness();assert(!pie_full_brightness&&!saved_brightness);
 pie_full_brightness=true;brightness_changed(NULL,NULL);
 assert(saved_brightness&&GetPrivateProfileIntW(L"PieBrightness",L"FullPreviewBrightness",0,brightness_config)==1);
 brightness_installed=false;
 pie_full_brightness=false;brightness_changed(NULL,NULL);assert(pie_full_brightness);
 assert(DeleteFileW(brightness_config));
 brightness_config[0]=0;
}
int main(void){
 DK2ML_API api={0};api.Log=fake_log;pie_api=&api;
 test_preferences();
 uintptr_t image=(uintptr_t)VirtualAlloc(NULL,0x820000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
 assert(image);
 pie_brightness_site=image+0x1869d7;
 memcpy((void*)(image+0x186891),pie_action_115,sizeof pie_action_115);
 memcpy((void*)(image+0x186255),pie_full_115,sizeof pie_full_115);
 *(float*)(image+0x8126c4)=1.0f;
 *(float*)(image+0x81266c)=0.8f;
 memcpy((void*)(image+0x1869c3),pie_prefix_115,sizeof pie_prefix_115);
 memcpy((void*)pie_brightness_site,pie_brightness_original_115,sizeof pie_brightness_original_115);
 memcpy((void*)(image+0x1869e9),"\xeb\x71",2);
 const unsigned offsets[]={0x186891,0x186255,0x8126c4,0x81266c,0x1869c3,0x1869d7,0x1869e9};
 for(unsigned i=0;i<sizeof offsets/sizeof *offsets;i++){
  unsigned char *byte=(unsigned char*)(image+offsets[i]);
  *byte^=1;assert(!pie_install_brightness());*byte^=1;
 }
 assert(pie_install_brightness());
 assert(pie_brightness_resume==(void*)(image+0x1869e9));
 void *bridge=NULL;memcpy(&bridge,(void*)(pie_brightness_site+6),sizeof bridge);
 assert(bridge==(void*)pie_brightness_bridge_115);
 assert(!pie_install_brightness());
 pie_full_brightness=true;
 for(int action=4;action<=6;action++)assert(pie_test_fade_115(action,0.4f)==1.0f);
 assert(pie_test_fade_115(17,0.4f)==0.5f);
 pie_full_brightness=false;
 assert(pie_test_fade_115(4,0.4f)==0.5f);
 assert(pie_test_fade_115(4,-0.4f)==0.0f&&pie_test_fade_115(4,1.6f)==1.0f);
 puts("PASS: 116 FOV fade guards, bridge, flags, native clamping and suppression exception.");
 assert(VirtualFree((void*)image,0,MEM_RELEASE));
 puts("PASS: pie brightness ON default, preference persistence, standalone QOL ownership, guarded native block and suppression fade.");
 return 0;
}

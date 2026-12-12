#undef NDEBUG
#include <assert.h>
#include "pie_brightness.c"
extern float pie_test_fade_113(int action);
extern float pie_test_fade_114_b(int action);
static void fake_log(const char *format,...){(void)format;}
static uint32_t provider_version;
static const void *fake_interface(const char *name,uint32_t minimum,uint32_t *actual){
 assert(!strcmp(name,"Rake5000.Settings.PieTargets")&&minimum==1);
 if(!provider_version)return NULL;
 *actual=provider_version;return &provider_version;
}
DK2ML_Status qol_collect_option(const DK2ML_Option *o){(void)o;return DK2ML_OK;}
static void test_migration(void){
 wchar_t dir[MAX_PATH];
 assert(GetTempPathW(MAX_PATH,dir));
 assert(GetTempFileNameW(dir,L"pbn",0,brightness_config));
 assert(GetTempFileNameW(dir,L"pbo",0,legacy_config));
 assert(WritePrivateProfileStringW(L"PieTargets",L"FullPreviewBrightness",L"0",legacy_config));
 assert(WritePrivateProfileStringW(L"PieTargets",L"Enabled",L"0",legacy_config));
 load_brightness();assert(!pie_full_brightness&&!saved_brightness);
 assert(save_brightness());
 assert(WritePrivateProfileStringW(L"PieTargets",L"FullPreviewBrightness",L"1",legacy_config));
 load_brightness();assert(!pie_full_brightness);
 brightness_installed=true;pie_full_brightness=true;brightness_changed(NULL,NULL);
 assert(saved_brightness&&GetPrivateProfileIntW(L"PieBrightness",L"FullPreviewBrightness",0,brightness_config)==1);
 assert(GetPrivateProfileIntW(L"PieTargets",L"Enabled",1,legacy_config)==0);
 brightness_installed=false;
 pie_full_brightness=false;brightness_changed(NULL,NULL);assert(pie_full_brightness);
 assert(DeleteFileW(brightness_config)&&DeleteFileW(legacy_config));
 brightness_config[0]=legacy_config[0]=0;
}
int main(void){
 DK2ML_API api={0};api.GetInterface=fake_interface;api.Log=fake_log;pie_api=&api;
 test_migration();
 uintptr_t image=(uintptr_t)VirtualAlloc(NULL,0x800000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
 assert(image);
 pie_brightness_site=image+0x171b3c;
 pie_modern=false;pie_114_b=false;
 assert(!pie_install_brightness());
 memcpy((void*)pie_brightness_site,pie_brightness_original,sizeof pie_brightness_original);
 assert(pie_install_brightness()&&!pie_install_brightness());
 pie_brightness_site=image+0x17bb2d;
 pie_modern=true;
 memcpy((void*)pie_brightness_site,pie_brightness_original_113,sizeof pie_brightness_original_113);
 assert(pie_install_brightness());
 pie_full_brightness=true;assert(pie_test_fade_113(4)==1.0f&&pie_test_fade_113(17)==0.5f);
 pie_full_brightness=false;assert(pie_test_fade_113(4)==0.5f);
 pie_114_b=true;pie_brightness_site=image+0x17186f;
 memcpy((void*)pie_brightness_site,pie_brightness_original_114_b,sizeof pie_brightness_original_114_b);
 assert(!pie_install_brightness()); /* Missing verified continuation. */
 memcpy((void*)(pie_brightness_site+sizeof pie_brightness_original_114_b),"\xeb\x4b",2);
 *(float*)(image+0x76b6b8)=2.0f;
 provider_version=1;brightness_attempted=false;brightness_installed=false;
 pie_brightness_frame(NULL,NULL);
 assert(!brightness_installed&&!memcmp((void*)pie_brightness_site,pie_brightness_original_114_b,sizeof pie_brightness_original_114_b));
 wchar_t dir[MAX_PATH];assert(GetTempPathW(MAX_PATH,dir));
 assert(GetTempFileNameW(dir,L"pbn",0,brightness_config));
 assert(GetTempFileNameW(dir,L"pbo",0,legacy_config));
 provider_version=2;brightness_attempted=false;
 pie_brightness_frame(NULL,NULL);assert(brightness_installed);
 assert(DeleteFileW(brightness_config)&&DeleteFileW(legacy_config));
 assert(pie_brightness_divisor_114_b==(const float*)(image+0x76b6b8));
 assert(pie_brightness_resume==(void*)(pie_brightness_site+sizeof pie_brightness_original_114_b));
 pie_full_brightness=true;assert(pie_test_fade_114_b(4)==1.0f&&pie_test_fade_114_b(17)==0.5f);
 pie_full_brightness=false;assert(pie_test_fade_114_b(4)==0.5f);
 assert(!pie_install_brightness()); /* Do not replace an installed jump. */
 assert(VirtualFree((void*)image,0,MEM_RELEASE));
 puts("PASS: pie brightness preference migration, old GT ownership deferral, guarded native blocks, both modern fade bridges and suppression fade.");
 return 0;
}

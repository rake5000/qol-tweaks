#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
static unsigned simulated_mods;
static SHORT fake_key_state(int key){
 return ((key==VK_SHIFT&&(simulated_mods&1))||(key==VK_CONTROL&&(simulated_mods&2))||(key==VK_MENU&&(simulated_mods&4)))?(SHORT)0x8000:0;
}
#define GetKeyState fake_key_state
// Never depend on the CI runner's active Windows keyboard layout.
// The US # chord (Shift+3) is already reserved for go-code C.
static SHORT simulated_hash_key;
static SHORT fake_vk_key_scan(WCHAR c){
 assert(c==L'#');return simulated_hash_key;
}
#define VkKeyScanW fake_vk_key_scan
#include "qol_ui.c"
static bool test_brightness_visible=true;
bool qol_pie_brightness_visible(void){return test_brightness_visible;}
static wchar_t test_dir[MAX_PATH];
static int reset_speed_calls,registered,headers;static int section_seen[COUNT(sections)];
bool qol_hotkeys_disabled=true;
static bool replay_enabled=false,name_hover=true,name_always=false,speed_enabled=false;
static bool pie_default=true,pie_brightness_setting=false,sniper_auto_fire=true;
static int name_size=23,gap=39;
static int speed_default=80;
static int callbacks;
void qol_reset_speed_runtime(void){reset_speed_calls++;}
static const wchar_t *mock_dir(void){return test_dir;}
static void mock_log(const char *format,...){(void)format;}
static bool use_plain_button=true;
static unsigned plain_calls;
static bool mock_button_plain(const char *label,const Vec2 *size){
 assert(strcmp(label,"ABI fixture")==0&&size->x==12&&size->y==34);
 plain_calls++;return true;
}
static float mock_item_width(void){return 426.0f;}
static uintptr_t mock_editor;
static void *mock_resolve(const char *name){
 if(strcmp(name,"g_pEditor")==0)return &mock_editor;
 if(strcmp(name,"ImGui::CalcItemWidth")==0)return (void*)mock_item_width;
 if(strcmp(name,"ImGui::Button")==0)return use_plain_button?(void*)mock_button_plain:NULL;
 return (void*)(uintptr_t)1;
}
static DK2ML_Status mock_enum(const char *type,const char *name,int64_t *value){(void)type;(void)name;*value=1;return DK2ML_OK;}
static uint32_t mock_version_115(void){return 116;}
static DK2ML_Status mock_add(const DK2ML_Option *option){
 assert(option->structSize==sizeof *option);registered++;
 if(option->type==DK2ML_OPTION_HEADER){headers++;assert(strcmp(option->label,"Normal Speed Replays")!=0);for(size_t i=0;i<COUNT(sections);i++)if(strcmp(option->label,sections[i])==0)section_seen[i]++;}
 return DK2ML_OK;
}
static void observe_reset(const DK2ML_Option *option,void *user){
 (void)option;(void)user;callbacks++;
 assert(!qol_hotkeys_disabled&&replay_enabled&&name_always&&speed_enabled&&!name_hover&&!pie_default&&!sniper_auto_fire);
 assert(name_size==13&&gap==10&&speed_default==50);
}
static void collect(const char *label,DK2ML_OptionType type,void *value){
 DK2ML_Option o={0};o.structSize=sizeof o;o.type=type;o.label=label;o.value=value;o.min=0;o.max=100;o.onChange=observe_reset;
 assert(qol_collect_option(&o)==DK2ML_OK);
}
int main(void){
 wchar_t temp[MAX_PATH],unique[MAX_PATH];assert(GetTempPathW(MAX_PATH,temp));assert(GetTempFileNameW(temp,L"r5q",0,unique));assert(DeleteFileW(unique));assert(CreateDirectoryW(unique,NULL));
 swprintf(test_dir,MAX_PATH,L"%ls\\",unique);
 DK2ML_API loader={0};loader.GetConfigDir=mock_dir;loader.Log=mock_log;loader.ResolveSymbol=mock_resolve;loader.GetEnumValue=mock_enum;loader.AddOption=mock_add;
 // Editor detection follows the live slot, not the mission state.
 editor_slot=(uintptr_t)&mock_editor;
 assert(!qol_editor_active());mock_editor=1;assert(qol_editor_active());
 mock_editor=0;assert(!qol_editor_active());
 editor_slot=1;assert(qol_editor_active()); // unreadable resolved slot: fail closed
 editor_slot=0;assert(!qol_editor_active()); // no binding: preserve prior scope
 // Missing # and a conflicting # chord must leave only the new default unbound.
 simulated_hash_key=-1;
 assert(qol_ui_prepare(&loader)==0);
 assert(editor_slot==(uintptr_t)&mock_editor&&!qol_editor_active());
 mock_editor=1;assert(qol_editor_active());mock_editor=0;assert(!qol_editor_active());
 assert(bindings[COUNT(bindings)-1].key==0&&qol_resolve_key(0,0)==0);
 simulated_hash_key=(SHORT)('3'|(QOL_SHIFT<<8));
 assert(qol_ui_prepare(&loader)==0);
 assert(bindings[COUNT(bindings)-1].key==0);
 assert(qol_resolve_key('3',QOL_SHIFT)=='3');
 // Non-conflicting German-style physical # key: all defaults are bindable.
 simulated_hash_key=VK_OEM_2;
 assert(qol_ui_prepare(&loader)==0);
 assert(qol_resolve_key(VK_OEM_2,0)==QOL_AUTO_ALL);
 assert(bindings[0].action=='G'&&bindings[1].action==BIND_CROUCH&&bindings[1].section==0);
 assert(qol_resolve_key('G',QOL_SHIFT)==BIND_CROUCH&&qol_resolve_key('G',0)=='G');
 // A previously saved Shift+G belongs to its original action, not the new default.
 assert(WritePrivateProfileStringW(L"Bindings",L"Action82",L"327",binding_path));
 assert(qol_ui_prepare(&loader)==0);
 assert(qol_resolve_key('G',QOL_SHIFT)=='R'&&bindings[1].key==0&&bindings[0].key=='G');
 assert(WritePrivateProfileStringW(L"Bindings",L"Action82",NULL,binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('G',QOL_SHIFT)==BIND_CROUCH);
 assert(qol_resolve_key('O',0)==BIND_DOOR);
 assert(qol_resolve_key('O',QOL_SHIFT)==BIND_DOOR_SOLO);
 // A saved Open Door Only binding follows the replacement action.
 assert(WritePrivateProfileStringW(L"Bindings",L"Action258",L"72",binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('H',0)==BIND_DOOR_SOLO);
 assert(qol_resolve_key('O',QOL_SHIFT)==0);
 assert(WritePrivateProfileStringW(L"Bindings",L"Action258",NULL,binding_path));
 assert(qol_ui_prepare(&loader)==0);
 assert(qol_resolve_key('X',0)==BIND_DEFAULT_INTERACTION);
 assert(WritePrivateProfileStringW(L"Bindings",L"Action82",L"88",binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('X',0)=='R');
 assert(WritePrivateProfileStringW(L"Bindings",L"Action82",NULL,binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('X',0)==BIND_DEFAULT_INTERACTION);
 // Adding smoke must preserve a previously customized Ctrl+Shift+F.
 assert(qol_resolve_key('F',QOL_CTRL|QOL_SHIFT)==BIND_SMOKE);
 assert(WritePrivateProfileStringW(L"Bindings",L"Action82",L"838",binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('F',QOL_CTRL|QOL_SHIFT)=='R');
 assert(WritePrivateProfileStringW(L"Bindings",L"Action82",NULL,binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('F',QOL_CTRL|QOL_SHIFT)==BIND_SMOKE);
 // An explicitly unbound or rebound smoke shortcut survives loading.
 assert(WritePrivateProfileStringW(L"Bindings",L"Action262",L"0",binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('F',QOL_CTRL|QOL_SHIFT)==0);
 assert(WritePrivateProfileStringW(L"Bindings",L"Action262",L"72",binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('H',0)==BIND_SMOKE);
 assert(WritePrivateProfileStringW(L"Bindings",L"Action262",NULL,binding_path));
 assert(qol_ui_prepare(&loader)==0&&qol_resolve_key('F',QOL_CTRL|QOL_SHIFT)==BIND_SMOKE);
 assert(binding_control_width()==426.0f);
 const Vec2 test_size={12,34};
 assert(draw_button("ABI fixture",&test_size)&&plain_calls==1);
 use_plain_button=false;
 assert(qol_ui_prepare(&loader)!=0);
 use_plain_button=true;
 assert(qol_ui_prepare(&loader)==0);
 puts("PASS: ImGui Button uses the 1.16 ABI and is required.");
 for(size_t i=0;i<COUNT(bindings);i++){assert(!qol_conflicts(bindings,COUNT(bindings),i));assert(qol_resolve_key(bindings[i].key,bindings[i].mods)==(unsigned)bindings[i].action);}
 assert(qol_resolve_key('F',0)=='F');assert(qol_resolve_key('F',QOL_CTRL)==256);assert(qol_resolve_key('F',QOL_CTRL|QOL_SHIFT)==BIND_SMOKE);assert(qol_resolve_key('F',QOL_SHIFT)==0);assert(qol_resolve_key('F',QOL_ALT)==0);
 assert(qol_resolve_key('1',QOL_SHIFT)=='1');assert(qol_resolve_key('1',QOL_CTRL)==QOL_AUTO_A);
 // Native widget change must reject a duplicate, including across sections.
 DK2ML_Option key_option={0};key_option.type=DK2ML_OPTION_KEY;
 bindings[0].key='R';binding_changed(&key_option,0);assert(bindings[0].key=='G'&&conflict_notice);
 bindings[0].key=VK_ADD;binding_changed(&key_option,0);assert(bindings[0].key=='G');
 bindings[0].key=VK_SHIFT;binding_changed(&key_option,0);assert(bindings[0].key=='G');
 bindings[0].key='K';binding_changed(&key_option,0);assert(bindings[0].key=='K'&&!conflict_notice);
 assert(qol_resolve_key('K',0)=='G'&&qol_resolve_key('G',0)==0);
 // Reload persisted bindings; defaults must stay G even after saved K.
 assert(qol_ui_prepare(&loader)==0);assert(bindings[0].key=='K'&&bindings[0].default_key=='G');
 capture=0;simulated_mods=QOL_CTRL|QOL_ALT;assert(qol_capture_key(WM_KEYDOWN,'L'));assert(bindings[0].key=='L'&&bindings[0].mods==6);
 capture=0;assert(qol_capture_key(WM_KEYDOWN,VK_ESCAPE));assert(bindings[0].key=='L'&&capture==-1);
 assert(qol_capture_key(WM_KEYDOWN,VK_ESCAPE));assert(qol_capture_key(WM_KEYUP,VK_ESCAPE));
 assert(!qol_capture_key(WM_KEYDOWN,VK_ESCAPE));assert(!qol_capture_key(WM_KEYUP,VK_ESCAPE));
 capture=0;simulated_mods=0;assert(qol_capture_key(WM_KEYDOWN,VK_DELETE));assert(bindings[0].key==VK_DELETE&&bindings[0].mods==0);
 assert(qol_capture_key(WM_KEYUP,VK_DELETE));
 capture=0;assert(qol_capture_key(WM_KEYDOWN,VK_BACK));assert(bindings[0].key==VK_BACK);
 assert(qol_capture_key(WM_KEYUP,VK_BACK));
 qol_clear_binding(0);assert(bindings[0].key==0&&bindings[0].mods==0);
 capture=1;qol_cancel_capture();assert(!qol_is_capturing());assert(!qol_capture_key(WM_KEYDOWN,'X'));
 collect(QOL_HOTKEY_MUTE_LABEL,DK2ML_OPTION_BOOL,&qol_hotkeys_disabled);
 bool interaction_diagnostics=true;
 DK2ML_Option diagnostic={.structSize=sizeof diagnostic,.type=DK2ML_OPTION_BOOL,
  .label="Log Default Interaction diagnostics",.value=&interaction_diagnostics,.onChange=observe_reset};
 assert(qol_collect_diagnostic_option(&diagnostic)==DK2ML_OK);
 assert(options[option_count-1].section==QOL_DIAGNOSTICS_PAGE);
 collect("Pie on right-drag by default",DK2ML_OPTION_BOOL,&pie_default);
 collect("Disable FOV preview fading",DK2ML_OPTION_BOOL,&pie_brightness_setting);
 collect(QOL_SNIPER_AUTO_FIRE_LABEL,DK2ML_OPTION_BOOL,&sniper_auto_fire);
 assert(sniper_auto_fire);
 assert(pie_default); // Registering the option must not overwrite an existing ON preference.
 collect("Play replays at normal speed",DK2ML_OPTION_BOOL,&replay_enabled);
 collect("Show names on trooper or path hover",DK2ML_OPTION_BOOL,&name_hover);
 collect("Always show trooper names",DK2ML_OPTION_BOOL,&name_always);
 collect("Name size",DK2ML_OPTION_INT,&name_size);collect("Gap below feet",DK2ML_OPTION_INT,&gap);
 collect("Default slow-motion speed",DK2ML_OPTION_INT,&speed_default);collect("Enable Speed Changer",DK2ML_OPTION_BOOL,&speed_enabled);
 assert(qol_ui_register()==0);assert(headers==(int)COUNT(sections));for(size_t i=0;i<COUNT(sections);i++)assert(section_seen[i]==1);
 assert(registered==(int)COUNT(sections)+(int)option_count+2*(int)COUNT(bindings)+1);
 int unrelated_gameplay_setting=123;reset_all(NULL,NULL);assert(unrelated_gameplay_setting==123);
 assert(callbacks==(int)option_count&&reset_speed_calls==1&&pie_brightness_setting&&!interaction_diagnostics);
 for(size_t i=0;i<COUNT(bindings);i++)assert(bindings[i].key==bindings[i].default_key&&bindings[i].mods==bindings[i].default_mods);
 assert(GetPrivateProfileIntW(L"Bindings",L"Action71",0,binding_path)=='G');
 bindings[0].key='K';binding_changed(NULL,0);
 bindings[19].key='M';binding_changed(NULL,(void*)(uintptr_t)19);
 pie_default=true;
 interaction_diagnostics=true;
 int before=callbacks;reset_settings(0);
 assert(!pie_default&&pie_brightness_setting&&bindings[0].key=='G'&&bindings[19].key=='M'&&reset_speed_calls==1&&callbacks==before+4&&interaction_diagnostics);
 before=callbacks;reset_settings(QOL_DIAGNOSTICS_PAGE);
 assert(!interaction_diagnostics&&callbacks==before+1);
 test_brightness_visible=false;pie_brightness_setting=false;
 before=callbacks;reset_settings(0);
 assert(!pie_brightness_setting&&callbacks==before+2);
 test_brightness_visible=true;
 bindings[0].key='K';binding_changed(NULL,0);
 bindings[19].key='G';binding_changed(NULL,(void*)(uintptr_t)19);
 reset_settings(0);
 assert(conflict_notice&&bindings[0].key=='K'&&bindings[19].key=='G');

 // The 1.16 build exposes all six sections and retains saved key preferences.
 bindings[19].key='M';binding_changed(NULL,(void*)(uintptr_t)19);
 loader.GetGameVersion=mock_version_115;
 assert(qol_ui_prepare(&loader)==0);
 option_count=0;registered=0;headers=0;memset(section_seen,0,sizeof section_seen);
 collect(QOL_HOTKEY_MUTE_LABEL,DK2ML_OPTION_BOOL,&qol_hotkeys_disabled);
 assert(qol_ui_register()==0);
 assert(headers==(int)COUNT(sections)&&registered==(int)COUNT(sections)+(int)option_count+2*(int)COUNT(bindings)+1);
 for(size_t i=0;i<COUNT(sections);i++)assert(section_seen[i]==1);
 reset_settings(0);
 assert(bindings[0].key=='G'&&bindings[19].key=='M');
 puts("PASS: 1.16 exposes all sections and retains saved bindings.");
 assert(DeleteFileW(binding_path));assert(RemoveDirectoryW(unique));
 puts("PASS: all configurable bindings, exact modifiers, cross-section conflict rejection, rebind persistence, capture/cancel/unbind, six groups and fixed reset defaults with callbacks after value restoration.");
 return 0;
}

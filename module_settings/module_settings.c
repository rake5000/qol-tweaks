#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <wchar.h>
#include "../enemy_autopause/sdk/include/dk2ml.h"
#include "../enemy_autopause/sdk/include/rake_settings_api.h"
#include "replay_settings_button.h"
#ifdef R5K_QOL_UI
#include "../qol_base/qol_ui.h"
#include "../enemy_autopause/sdk/include/rake_hotkey_capture.h"
#include "../enemy_autopause/sdk/include/rake_settings_heading.h"
#endif

DK2ML_PLUGIN_MANIFEST(3,"Rake5000 Module Settings","0.1.12","Rake5000","",112);

static const DK2ML_API *api;
static bool window_open;
static bool window_from_replay;
static ReplaySettingsButton replay_button;
static int window_flags;
#define SETTINGS_LABEL "Rake5000 mod settings"
static bool (*imgui_begin)(const char *,bool *,int);
static void (*imgui_end)(void);
static void (*imgui_text)(const char *,...);
static void (*imgui_same_line)(float,float);
#ifndef R5K_QOL_UI
static int selected_category;
#endif
static int default_slow_percent=50,integer_type;
static wchar_t speed_config[MAX_PATH];
static bool (*imgui_slider)(const char*,int,void*,const void*,const void*,const char*,int);
#ifdef R5K_QOL_NATIVE
extern void R5K_SetDefaultSlowSpeed(int);
extern void qol_speed_draw_enabled(void);
#endif
static void apply_speed_default(void){
#ifdef R5K_QOL_NATIVE
    R5K_SetDefaultSlowSpeed(default_slow_percent);
#else
    HMODULE addon=GetModuleHandleW(L"DK2SpeedChanger.addon64");
    if(!addon)return;
    void (*set_default)(int)=(void (*)(int))GetProcAddress(addon,"R5K_SetDefaultSlowSpeed");
    if(set_default)set_default(default_slow_percent);
#endif
}
static void save_speed_default(const DK2ML_Option *option,void *user){
    (void)option;(void)user;
    if(default_slow_percent<10)default_slow_percent=10;
    if(default_slow_percent>90)default_slow_percent=90;
    wchar_t value[16];swprintf(value,16,L"%d",default_slow_percent);
    WritePrivateProfileStringW(L"Speed",L"DefaultSlowPercent",value,speed_config);
    apply_speed_default();
}
#ifndef R5K_QOL_UI
static void draw_speed_settings(bool *found){
#ifdef R5K_QOL_NATIVE
    qol_speed_draw_enabled();
#else
    HMODULE addon=GetModuleHandleW(L"DK2SpeedChanger.addon64");
    if(!addon||!GetProcAddress(addon,"R5K_SetDefaultSlowSpeed"))return;
#endif
    imgui_text("Simulation speed");int low=10,high=90;
    if(imgui_slider("Default slow-motion speed",integer_type,&default_slow_percent,&low,&high,"%d%%",0))save_speed_default(NULL,NULL);
    imgui_text("* toggles 100%% and the last custom speed; this sets its starting value.");
    *found=true;
}
#endif
typedef struct {float x,y;} ImVec2;
static bool (*imgui_button_ex)(const char *,const ImVec2 *,int);
static bool (*imgui_button_plain)(const char *,const ImVec2 *);
static bool settings_button(const char *label,const ImVec2 *size){
    return imgui_button_plain?imgui_button_plain(label,size):(imgui_button_ex&&imgui_button_ex(label,size,0));
}
static void **imgui_context;
static int off_imgui_io,off_want_capture_mouse,off_want_capture_keyboard;
static bool captured_input;

static bool imgui_wants_game_input(void) {
    void *context=imgui_context?*imgui_context:NULL;
    if(!context)return false;
    const unsigned char *io=(const unsigned char *)context+off_imgui_io;
    bool mouse=false,keyboard=false;
    memcpy(&mouse,io+off_want_capture_mouse,sizeof mouse);
    memcpy(&keyboard,io+off_want_capture_keyboard,sizeof keyboard);
    return mouse||keyboard;
}

static void set_input_capture(bool capture) {
    if(capture==captured_input)return;
    if(api->CaptureGameInput(capture?1:0)==DK2ML_OK)captured_input=capture;
}

static void open_settings(void *item,float x,float y,void *user) {
    (void)item;(void)x;(void)y;(void)user;
    if(api->IsGameMenuOpen()){
        window_open=!window_open;
        window_from_replay=false;
    }
}

static void open_replay_settings(void *item,float x,float y,void *user) {
    (void)item;(void)x;(void)y;(void)user;
    if(api->IsReplaying()){
        window_open=!window_open;
        window_from_replay=window_open;
    }
}

static void replay_gui_loaded(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    replay_settings_reset(&replay_button);
    if(window_from_replay){
        window_open=false;
        window_from_replay=false;
        set_input_capture(false);
    }
}

static const R5K_SettingsModule *get_provider(const char *interface_name) {
    const R5K_SettingsModule *module=(const R5K_SettingsModule *)api->GetInterface(
        interface_name,R5K_SETTINGS_API_VERSION,NULL);
    return module&&module->structSize>=sizeof(R5K_SettingsModule)&&module->label&&module->draw?module:NULL;
}
static void draw_provider(const char *interface_name,bool *found) {
    const R5K_SettingsModule *module=get_provider(interface_name);
    if(!module)return;
    module->draw();
    *found=true;
}

#ifdef R5K_QOL_UI
static bool (*begin_tab_bar)(const char *,int);
static void (*end_tab_bar)(void);
static bool (*begin_tab_item)(const char *,bool *,int);
static void (*separator_ex)(int,float);
static void (*separator_plain)(void);
static void (*spacing)(void);
static void (*dummy)(const ImVec2 *);
static int tab_no_push_id, separator_horizontal, tab_scroll;
static int visible_qol_page=-1;
static void (*push_item_width)(float);
static void (*pop_item_width)(void);

static void draw_gameplay_provider(const char *key,bool *found) {
    bool scoped=push_item_width&&pop_item_width;
    if(scoped)push_item_width(250.0f);
    draw_provider(key,found);
    if(scoped)pop_item_width();
}

static void menu_heading(const char *label) {
    r5k_settings_heading(api,imgui_text,label,true);
    spacing();
}

static bool menu_tab(const char *label) {
    // NoPushId makes EndTabItem unnecessary on builds where it is inlined.
    return begin_tab_item(label,NULL,tab_no_push_id);
}

static bool any_provider(const char *const *keys) {
    for(;*keys;keys++)if(get_provider(*keys))return true;
    return false;
}

static void draw_shared_menu(void) {
    const ImVec2 minimum_width={520.0f,0.0f};
    dummy(&minimum_width);
    bool found=false;
    const char *const *reset_modules=NULL;
    const ImVec2 automatic_size={0.0f,0.0f};
    static const char *const npc_reset[]={"Rake5000.Settings.ControlHVTs",NULL};
    static const char *const solid_reset[]={"Rake5000.Settings.SolidCharacters",NULL};
    static const char *const actions_reset[]={"Rake5000.Settings.ReloadWhileMoving",NULL};
    static const char *const ffp_reset[]={"Rake5000.Settings.FriendlyFiringLanes",NULL};
    static const char *const suppression_reset[]={"Rake5000.Settings.MovingSuppression",NULL};
    static const char *const contact_reset[]={"Rake5000.Settings.PauseOnContact",NULL};
    static const struct {const char *label; const char *const *providers;} gameplay_pages[]={
        {"NPC Control",npc_reset},{"Solid Characters",solid_reset},
        {"Actions While Moving",actions_reset},{"Friendly Fire Prevention",ffp_reset},
        {"Suppression",suppression_reset},{"Pause On Contact",contact_reset}
    };
    static const char *const squad_reset[]={"Rake5000.Settings.TrooperFollow",NULL};
    static const char *const display_reset[]={"Rake5000.Settings.ReinforcementOverlay",NULL};
    static const char *const intel_reset[]={"Rake5000.Settings.MissionIntel",NULL};
    bool gameplay_available=false;
    for(unsigned i=0;i<sizeof gameplay_pages/sizeof gameplay_pages[0];i++)
        if(any_provider(gameplay_pages[i].providers))gameplay_available=true;
    const bool squad_available=any_provider(squad_reset);
    const bool display_available=any_provider(display_reset);
    int qol_page=-1;
    if(begin_tab_bar("##modules",tab_scroll)){
        if(menu_tab("QOL Tweaks")){
            static const char *pages[]={"Controls","Go-Codes","Open & Center-Check","Speed & Replays","Names"};
            if(begin_tab_bar("##qol_pages",tab_scroll)){
                for(int i=0;i<(int)(sizeof pages/sizeof pages[0]);i++){
                    if(!menu_tab(pages[i]))continue;
                    qol_page=i;
                    if(visible_qol_page!=i){qol_cancel_capture();qol_external_cancel_capture();}
                    qol_draw_settings(i,menu_heading);
                }
                end_tab_bar();
            }
        }
        if(gameplay_available&&menu_tab("Rake5000 Gameplay Tweaks###Gameplay Tweaks")){
            const ImVec2 gameplay_width={760.0f,0.0f};
            dummy(&gameplay_width);
            if(begin_tab_bar("##gameplay_pages",tab_scroll)){
                for(unsigned i=0;i<sizeof gameplay_pages/sizeof gameplay_pages[0];i++){
                    const char *const *providers=gameplay_pages[i].providers;
                    if(!any_provider(providers)||!menu_tab(gameplay_pages[i].label))continue;
                    reset_modules=providers;
                    for(const char *const *key=providers;*key;key++)draw_gameplay_provider(*key,&found);
                }
                end_tab_bar();
            }
        }
        if((squad_available||display_available)&&menu_tab("Add-ons")){
            if(begin_tab_bar("##addon_pages",tab_scroll)){
                if(squad_available&&menu_tab("Squad")){
                    reset_modules=squad_reset;
                    menu_heading("Squad behaviour");
                    draw_provider("Rake5000.Settings.TrooperFollow",&found);
                }
                if(display_available&&menu_tab("Display")){
                    reset_modules=display_reset;
                    draw_provider("Rake5000.Settings.ReinforcementOverlay",&found);
                }
                end_tab_bar();
            }
        }
        if(any_provider(intel_reset)&&menu_tab("Mission Intel")){
            reset_modules=intel_reset;
            menu_heading("Mission Intel");
            draw_provider("Rake5000.Settings.MissionIntel",&found);
        }
        if(get_provider("Rake5000.Settings.RTSCamera")&&menu_tab("Tactical Orbit Camera")){
            menu_heading("Tactical Orbit Camera");
            draw_provider("Rake5000.Settings.RTSCamera",&found);
        }
        end_tab_bar();
    }
    if(qol_page<0)qol_cancel_capture();
    visible_qol_page=qol_page;
    spacing();
    if(separator_plain)separator_plain();
    else separator_ex(separator_horizontal,1.0f);
    spacing();
    if(qol_page>=0){
        qol_draw_reset(qol_page);
        imgui_same_line(0.0f,-1.0f);
    }
    if(reset_modules&&found){
        if(settings_button("Reset this tab",&automatic_size))
            for(const char *const *key=reset_modules;*key;key++)r5k_reset_module(get_provider(*key));
        imgui_same_line(0.0f,-1.0f);
    }
    if(settings_button("Close",&automatic_size))window_open=false;
}
#endif

static void frame(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;
    apply_speed_default();
    replay_settings_attach(&replay_button,api,open_replay_settings);
    const bool replaying=api->IsReplaying&&api->IsReplaying()!=0;
    if(replaying&&replay_button.attached){
        RECT bounds;
        HWND hwnd=api->GetGameWindow?api->GetGameWindow():NULL;
        float half_width=0.0f;
        if(hwnd&&GetClientRect(hwnd,&bounds)&&bounds.bottom>bounds.top){
            // DK2's GUI coordinates use a 1440-unit reference height.
            half_width=720.0f*(bounds.right-bounds.left)/(bounds.bottom-bounds.top);
        }
        replay_settings_place(&replay_button,api,half_width);
    }
    if(window_open&&!replay_settings_window_allowed(window_from_replay,
          api->IsGameMenuOpen()!=0,replaying))window_open=false;
    if(!window_open)window_from_replay=false;
    if(!window_open){
#ifdef R5K_QOL_UI
        qol_cancel_capture();qol_external_cancel_capture();
#endif
        set_input_capture(false);return;
    }
#ifdef R5K_QOL_UI
    set_input_capture(imgui_wants_game_input()||qol_is_capturing()||qol_external_capture_active());
#else
    set_input_capture(imgui_wants_game_input());
#endif
    if(imgui_begin(SETTINGS_LABEL "##shared_settings",&window_open,window_flags)) {
#ifdef R5K_QOL_UI
        draw_shared_menu();
#else
        bool found=false;
        const char *categories[]={"Controls","Movement & Combat","Squad","Display"};
        const ImVec2 automatic_size={0.0f,0.0f};
        for(unsigned i=0;i<sizeof categories/sizeof categories[0];i++){
            if(i)imgui_same_line(0.0f,-1.0f);
            char label[64];
            snprintf(label,sizeof label,selected_category==(int)i?"[%s]##category%u":"%s##category%u",categories[i],i);
            if(settings_button(label,&automatic_size))selected_category=(int)i;
        }
        switch(selected_category){
        case 0:
            draw_speed_settings(&found);
            draw_provider("Rake5000.Settings.CursorHotkeys",&found);
            draw_provider("Rake5000.Settings.ControlHVTs",&found);
            break;
        case 1:
            draw_provider("Rake5000.Settings.SolidCharacters",&found);
            draw_provider("Rake5000.Settings.FriendlyFiringLanes",&found);
            draw_provider("Rake5000.Settings.ReloadWhileMoving",&found);
            draw_provider("Rake5000.Settings.MovingSuppression",&found);
            break;
        case 2:
            draw_provider("Rake5000.Settings.TrooperFollow",&found);
            draw_provider("Rake5000.Settings.PauseOnContact",&found);
            break;
        case 3:
            draw_provider("Rake5000.Settings.RTSCamera",&found);
            draw_provider("Rake5000.Settings.ReinforcementOverlay",&found);
            draw_provider("Rake5000.Settings.SelectedTrooperName",&found);
            draw_provider("Rake5000.Settings.NormalSpeedReplays",&found);
            break;
        }
        if(!found)imgui_text("No settings modules in this category are currently loaded.");
        if(settings_button("Close",&automatic_size))window_open=false;
#endif
    }
    imgui_end();
    if(!window_open){
#ifdef R5K_QOL_UI
        qol_cancel_capture();qol_external_cancel_capture();
#endif
        set_input_capture(false);
    }
}

DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *loader,const DK2ML_PluginInfo *info) {
    api=loader;
    if(!api||api->apiVersion<3)return 1;
    imgui_begin=(bool (*)(const char *,bool *,int))api->ResolveSymbol("ImGui::Begin");
    imgui_end=(void (*)(void))api->ResolveSymbol("ImGui::End");
    imgui_text=(void (*)(const char *,...))api->ResolveSymbol("ImGui::Text");
    imgui_same_line=(void (*)(float,float))api->ResolveSymbol("ImGui::SameLine");
    imgui_button_plain=(bool (*)(const char *,const ImVec2 *))api->ResolveSymbol("ImGui::Button");
    imgui_button_ex=imgui_button_plain?NULL:(bool (*)(const char *,const ImVec2 *,int))api->ResolveSymbol("ImGui::ButtonEx");
    imgui_context=api->ResolveSymbol("GImGui");
    imgui_slider=(void*)api->ResolveSymbol("ImGui::SliderScalar");
#ifdef R5K_QOL_UI
    begin_tab_bar=(void*)api->ResolveSymbol("ImGui::BeginTabBar");
    end_tab_bar=(void*)api->ResolveSymbol("ImGui::EndTabBar");
    begin_tab_item=(void*)api->ResolveSymbol("ImGui::BeginTabItem");
    separator_plain=(void*)api->ResolveSymbol("ImGui::Separator");
    separator_ex=separator_plain?NULL:(void*)api->ResolveSymbol("ImGui::SeparatorEx");
    spacing=(void*)api->ResolveSymbol("ImGui::Spacing");
    dummy=(void*)api->ResolveSymbol("ImGui::Dummy");
    push_item_width=(void*)api->ResolveSymbol("ImGui::PushItemWidth");
    pop_item_width=(void*)api->ResolveSymbol("ImGui::PopItemWidth");
    if(!begin_tab_bar||!end_tab_bar||!begin_tab_item||(!separator_ex&&!separator_plain)||!spacing||!dummy)return 2;
    int64_t flag;
    if(api->GetEnumValue("ImGuiTabItemFlags_","ImGuiTabItemFlags_NoPushId",&flag)!=DK2ML_OK)return 2;
    tab_no_push_id=(int)flag;
    if(api->GetEnumValue("ImGuiTabBarFlags_","ImGuiTabBarFlags_FittingPolicyScroll",&flag)!=DK2ML_OK)return 2;
    tab_scroll=(int)flag;
    if(separator_ex){
        if(api->GetEnumValue("ImGuiSeparatorFlags_","ImGuiSeparatorFlags_Horizontal",&flag)!=DK2ML_OK)return 2;
        separator_horizontal=(int)flag;
    }
#endif
    int64_t integer_enum=0;
    if(!imgui_slider||api->GetEnumValue("ImGuiDataType_","ImGuiDataType_S32",&integer_enum)!=DK2ML_OK)return 2;
    integer_type=(int)integer_enum;
    const wchar_t *directory=api->GetConfigDir();
    if(!directory||wcslen(directory)+13>=MAX_PATH)return 2;
    swprintf(speed_config,MAX_PATH,L"%lssettings.ini",directory);
    default_slow_percent=GetPrivateProfileIntW(L"Speed",L"DefaultSlowPercent",50,speed_config);
    if(default_slow_percent<10||default_slow_percent>90)default_slow_percent=50;
    DK2ML_Option speed_option={0};speed_option.structSize=sizeof speed_option;
    speed_option.type=DK2ML_OPTION_INT;speed_option.label="Default slow-motion speed";
    speed_option.tooltip="Starting custom speed for the normal/custom toggle. The increase and decrease bindings update the remembered speed.";
    speed_option.value=&default_slow_percent;speed_option.min=10;speed_option.max=90;speed_option.onChange=save_speed_default;
    if(api->AddOption(&speed_option)!=DK2ML_OK)return 2;
    off_imgui_io=api->GetFieldOffset("ImGuiContext","IO");
    off_want_capture_mouse=api->GetFieldOffset("ImGuiIO","WantCaptureMouse");
    off_want_capture_keyboard=api->GetFieldOffset("ImGuiIO","WantCaptureKeyboard");
    if(!imgui_begin||!imgui_end||!imgui_text||(!imgui_button_ex&&!imgui_button_plain)||!imgui_context||
       !imgui_same_line||
       off_imgui_io<0||off_want_capture_mouse<0||off_want_capture_keyboard<0)return 2;
    const char *flags[]={"ImGuiWindowFlags_AlwaysAutoResize","ImGuiWindowFlags_NoSavedSettings"};
    for(unsigned i=0;i<sizeof flags/sizeof flags[0];i++) {
        int64_t value;
        if(api->GetEnumValue("ImGuiWindowFlags_",flags[i],&value)!=DK2ML_OK)return 3;
        window_flags|=(int)value;
    }
    DK2ML_MenuButton button={0};
    button.structSize=sizeof button;
    button.icon="data/textures/gui/rake5000_modules_normal.tga";
    button.iconHover="data/textures/gui/rake5000_modules_hover.tga";
    button.tooltip=SETTINGS_LABEL;
    button.onClick=open_settings;
    if(api->AddMenuButton(&button)!=DK2ML_OK||
       api->Subscribe(DK2ML_EVENT_FRAME,frame,NULL)!=DK2ML_OK)return 4;
    int64_t click_event;
    if(api->IsReplaying&&api->GuiFind&&api->GuiParent&&api->GuiAddChild&&api->GuiSetCallback&&api->GuiShow&&
       api->GetEnumValue("GUI::Item::eItemEventType","EVENT_CLICK",&click_event)==DK2ML_OK&&
       api->Subscribe(DK2ML_EVENT_GUI_LOADED,replay_gui_loaded,NULL)==DK2ML_OK){
        replay_button.enabled=true;
        replay_button.click_event=(int)click_event;
        if(info&&info->pluginDir){
            const wchar_t suffix[]=L"..\\gui\\r5k_replay_settings.xml";
            size_t n=wcslen(info->pluginDir);
            if(n+sizeof suffix/sizeof suffix[0]+1<MAX_PATH){
                wchar_t path[MAX_PATH];
                swprintf(path,MAX_PATH,L"%ls%ls%ls",info->pluginDir,
                    n&&(info->pluginDir[n-1]==L'\\'||info->pluginDir[n-1]==L'/')?L"":L"\\",suffix);
                DWORD attributes=GetFileAttributesW(path);
                api->Log("Module Settings: replay GUI XML %s (path=%ls, error=%lu).",
                    attributes!=INVALID_FILE_ATTRIBUTES&&!(attributes&FILE_ATTRIBUTE_DIRECTORY)?"present":"missing",
                    path,attributes==INVALID_FILE_ATTRIBUTES?(unsigned long)GetLastError():0UL);
            }
        }
    }else api->Log("Module Settings: replay HUD button unavailable; Esc menu settings unchanged.");
#ifdef R5K_QOL_UI
    static const uint32_t dispatcher_version=1;
    if(api->PublishInterface&&api->PublishInterface(R5K_HOTKEY_DISPATCH_INTERFACE,1,&dispatcher_version)!=DK2ML_OK)
        api->Log("Module Settings: shared hotkey input dispatcher unavailable.");
#endif
    api->Log("Rake5000 Module Settings v0.1.12 ready; shared hotkey input dispatcher");
    return 0;
}

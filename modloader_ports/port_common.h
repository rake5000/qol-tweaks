#include "../enemy_autopause/sdk/include/dk2ml.h"
#include "../enemy_autopause/sdk/include/rake_settings_api.h"
#include <wchar.h>
static const DK2ML_API *api;
static bool enabled = true;
static wchar_t settings_path[MAX_PATH];
static const char *shared_section, *setting_label;
static const wchar_t *setting_key;
static bool *setting_value;
static bool (*imgui_checkbox)(const char *,bool *);
static void (*imgui_text)(const char *,...);
static R5K_SettingsModule shared_settings;

static void settings_changed(const DK2ML_Option *option, void *user) {
    (void)option; (void)user;
    if (settings_path[0])
        WritePrivateProfileStringW(L"Plugin", setting_key, *setting_value ? L"1" : L"0", settings_path);
}
static void draw_shared_settings(void) {
    imgui_text("%s",shared_section);
    if(imgui_checkbox(setting_label,setting_value))settings_changed(NULL,NULL);
}
static int configure(const DK2ML_API *loader, const char *label, const char *description, bool *value) {
    api = loader;
    const char *interface_name=NULL;
    const bool hotkeys = value != &enabled;
    setting_value=value;
    setting_label=label;
    setting_key=hotkeys ? L"DisableAllHotkeys" : L"Enabled";
    if (hotkeys) {
        interface_name="Rake5000.Settings.CursorHotkeys";shared_section="Additional Hotkeys";
    } else {
        interface_name="Rake5000.Settings.NormalSpeedReplays";shared_section="Normal Speed Replays";
    }
    imgui_checkbox=(bool (*)(const char *,bool *))api->ResolveSymbol("ImGui::Checkbox");
    imgui_text=(void (*)(const char *,...))api->ResolveSymbol("ImGui::Text");
    if(!imgui_checkbox||!imgui_text)return 1;
    const wchar_t *directory = api->GetConfigDir();
    if (directory && directory[0]) {
        if (wcslen(directory) + 13 >= MAX_PATH) return 1;
        swprintf(settings_path, MAX_PATH, L"%lssettings.ini", directory);
        const bool legacy_enabled=GetPrivateProfileIntW(L"Plugin",L"Enabled",1,settings_path)!=0;
        if(hotkeys){
            const unsigned stored=GetPrivateProfileIntW(L"Plugin",setting_key,2,settings_path);
            *value=stored==2 ? !legacy_enabled : stored!=0;
            if(stored==2)settings_changed(NULL,NULL);
        }else *value=legacy_enabled;
    }
    DK2ML_Option option = {0};
    option.structSize = sizeof(option);
    option.type = DK2ML_OPTION_HEADER;
    option.label = shared_section;
    if (api->AddOption(&option) != DK2ML_OK) return 1;
    option.type = DK2ML_OPTION_BOOL;
    option.label = label;
    option.tooltip = description;
    option.value = value;
    option.onChange = settings_changed;
    if(api->AddOption(&option)!=DK2ML_OK)return 1;
    shared_settings=(R5K_SettingsModule){sizeof(R5K_SettingsModule),shared_section,draw_shared_settings};
    return api->PublishInterface(interface_name,R5K_SETTINGS_API_VERSION,&shared_settings)!=DK2ML_OK;
}
static bool hook_named(const char *name, uintptr_t expected_rva,
    DK2ML_PreFn pre, DK2ML_PostFn post) {
    void *target = api->ResolveSymbol(name);
    if (!target || (uintptr_t)target != image + expected_rva) return false;
    return api->CreateSafeHook(target, pre, post, NULL) == DK2ML_OK &&
        api->EnableHook(target) == DK2ML_OK;
}

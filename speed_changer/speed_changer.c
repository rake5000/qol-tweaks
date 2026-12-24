#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <wchar.h>
#include "speed_toggle.h"
#include "../qol_base/qol_ui.h"
#include "../native/build_115.h"
#include "../enemy_autopause/sdk/include/dk2ml.h"
static const DK2ML_API *native_api;
int speed_feature_enabled=1;
static bool native_enabled=true;
static int64_t speed_running_state;
static wchar_t native_config[MAX_PATH];


__declspec(dllexport) const char *NAME = "DK2 Simulation Speed";
__declspec(dllexport) const char *DESCRIPTION = "Numpad +/- changes simulation speed by 10 percentage points; numpad * toggles 100% and the last custom speed.";

extern void speed_step_stub_115(void);
uintptr_t speed_replay_slot, speed_resume;
float speed_selected_factor = 1.0f;
const float speed_slow_factor = 0.3f;
static bool installed,rejected;
#include "speed_gate.h"
static uintptr_t image;
static unsigned char *target, *trampoline;
static bool slowmo_override;
static int percent = 100;
static int last_custom_percent=50;
static _Atomic int requested_default_percent=50;
static int applied_default_percent=50;
__declspec(dllexport) const char *VERSION="1.1.0";
// Settings host sets only a request; the speed thread owns remembered speed.
__declspec(dllexport) void R5K_SetDefaultSlowSpeed(int value){
    if(value>=10&&value<=90)atomic_store(&requested_default_percent,value);
}
static bool held[3];
static ULONGLONG speed_changed_at;
static bool speed_was_changed;
// A negative value highlights a recent change. Zero hides the indicator.
static _Atomic int speed_hud_value;

int qol_speed_hud_value(void){
    return atomic_load(&speed_hud_value);
}

static void update_speed_hud(HWND owner, bool active){
    (void)owner;
    ULONGLONG age=GetTickCount64()-speed_changed_at;
    int value=slowmo_override?30:percent;
    if(!active||(!slowmo_override&&percent==100&&(!speed_was_changed||age>=2000)))value=0;
    if(speed_was_changed&&age<700)value=-value;
    atomic_store(&speed_hud_value,value);
}


// Exactly one eight-byte multiplication instruction; both simulation and
// physics consume the converted result immediately following this site.
static const unsigned char expected_115[9]={0xf3,0x41,0x0f,0x59,0x85,0x10,0xe2,0x07,0x00};
static const unsigned char *original_instruction=expected_115;
static size_t original_length=sizeof expected_115;

static void log_text(int level, const char *message) {
    (void)level;if(native_api)native_api->Log("%s",message);
}
static bool read_at(uintptr_t address, void *out, SIZE_T count) {
    SIZE_T actual = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), (void *)address,
        out, count, &actual) && actual == count;
}
static bool is_replay(void) {
    return native_api->IsReplaying()!=0;
}

// A nearby relay allows a five-byte relative jump at the timestep site.
static unsigned char *allocate_near(uintptr_t address) {
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    uintptr_t base = address & ~((uintptr_t)info.dwAllocationGranularity - 1);
    for (uintptr_t delta = info.dwAllocationGranularity; delta < 0x70000000;
         delta += info.dwAllocationGranularity) {
        unsigned char *p = VirtualAlloc((void *)(base + delta), 64,
            MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (p) return p;
    }
    return NULL;
}

// Absolute indirect jump from the nearby relay to the assembly stub.
static void jump_to(unsigned char out[14], const void *destination) {
    static const unsigned char op[6] = {0xff,0x25,0,0,0,0};
    memcpy(out, op, 6);
    uintptr_t address = (uintptr_t)destination;
    memcpy(out + 6, &address, 8);
}

static bool install(void) {
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS64 nt;
    unsigned char bytes[9];
    image = (uintptr_t)GetModuleHandleW(NULL);
    if (!read_at(image, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        !read_at(image + dos.e_lfanew, &nt, sizeof(nt)) ||
        nt.Signature != IMAGE_NT_SIGNATURE ||
        nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt.FileHeader.TimeDateStamp != (0x6b2bada8) ||
        nt.OptionalHeader.SizeOfImage != (0x1586000)) return false;
    target = (unsigned char *)(image + (0x3127bf));
    if (!read_at((uintptr_t)target, bytes, original_length) ||
        memcmp(bytes, original_instruction, original_length)) return false;
    {
        // Guard exactly the MOVAPS, multiply and continuation. The preceding
        // state-load instruction at 3044ea belongs to Gameplay Tweaks' future
        // post-poll integration and is never displaced by this patch.
        static const unsigned char prelude_115[]={0x41,0x0f,0x28,0xc7};
        static const unsigned char continuation_115[]={0xf3,0x0f,0x2c,0xf8,0x83,0xff,1,0x41,0x0f,0x4c,0xfc};
        static const unsigned char loop_115[]={0x0f,0x85,0x68,0xf3,0xff,0xff};
        unsigned char check[sizeof continuation_115];
        if(!read_at(image+0x3127bb,check,sizeof prelude_115)||memcmp(check,prelude_115,sizeof prelude_115)||
           !read_at(image+0x3127c8,check,sizeof continuation_115)||memcmp(check,continuation_115,sizeof continuation_115)||
           !read_at(image+0x3132c4,check,sizeof loop_115)||memcmp(check,loop_115,sizeof loop_115))return false;
    }
    trampoline = allocate_near((uintptr_t)target);
    if (!trampoline) return false;
    speed_replay_slot = image+0x1486fd0;
    speed_resume = (uintptr_t)(target + original_length);
    jump_to(trampoline, (const void *)&speed_step_stub_115);
    DWORD old, ignored;
    if (!VirtualProtect(trampoline, 64, PAGE_EXECUTE_READ, &old)) goto fail;
    FlushInstructionCache(GetCurrentProcess(), trampoline, 64);
    unsigned char patch[9] = {0xe9,0,0,0,0,0x90,0x90,0x90,0x90};
    int64_t distance = (int64_t)(uintptr_t)trampoline - (int64_t)(uintptr_t)(target + 5);
    if (distance < INT32_MIN || distance > INT32_MAX) goto fail;
    int32_t relative = (int32_t)distance;
    memcpy(patch + 1, &relative, 4);
    if (!VirtualProtect(target, original_length, PAGE_EXECUTE_READWRITE, &old)) goto fail;
    memcpy(target, patch, original_length);
    VirtualProtect(target, original_length, old, &ignored);
    FlushInstructionCache(GetCurrentProcess(), target, original_length);
    installed = true;
    return true;
fail:
    VirtualFree(trampoline, 0, MEM_RELEASE);
    trampoline = NULL;
    return false;
}

static void apply_default_speed(void){
    int configured=atomic_load(&requested_default_percent);
    if(configured!=applied_default_percent){last_custom_percent=configured;applied_default_percent=configured;}
}

static void on_present(void *runtime) {
    (void)runtime;
    if (rejected) return;
    apply_default_speed();
    speed_feature_enabled=native_enabled?1:0;
    if(!native_enabled)InterlockedExchange(&speed_update_armed,0);
    if(!native_enabled){
        percent=100;speed_selected_factor=1.0f;
        for(int i=0;i<3;i++){
            held[i]=qol_speed_key_down(i)!=0;
        }
        update_speed_hud(NULL,false);
        return;
    }
    if (!installed) {
        // Install only on the game's window thread, between frame updates.
        HWND window = GetForegroundWindow();
        DWORD pid = 0;
        if (!window || GetWindowThreadProcessId(window, &pid) != GetCurrentThreadId() ||
            pid != GetCurrentProcessId()) return;
        if (!install()) {
            rejected = true;
            log_text(1, "DK2 Speed: build/prologue check or hook setup failed; speed changer disabled.");
            return;
        }
    }
    HWND window = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    uintptr_t client=0;
    bool active=pid==GetCurrentProcessId()&&!is_replay()&&
        native_api->GetGameState()==speed_running_state&&!native_api->IsGameMenuOpen()&&
        read_at(image+0x110ede0,&client,sizeof client)&&client;
    // Keep sampling held keys below so exiting the editor never turns a held
    // editor shortcut into a new speed change.
    if(qol_editor_active())active=false;
    for (int i = 0; i < 3; ++i) {
        bool down=qol_speed_key_down(i)!=0;
        if(active&&!qol_hotkeys_disabled&&down&&!held[i]) {
            percent=change_speed(percent,i==0?10:-10,i==2,&last_custom_percent);
            speed_selected_factor = percent / 100.0f;
            speed_changed_at = GetTickCount64();
            speed_was_changed = true;
#ifdef R5K_QOL_DIAGNOSTICS
            char message[100];
            snprintf(message, sizeof(message), "DK2 Speed: simulation speed %d%%.", percent);
            log_text(3, message);
#endif
        }
        held[i] = down;
    }
    uint32_t flags = 0;
    bool override_now = active && read_at(client + 0x294, &flags, 4) && (flags & 0x20000);
    if (override_now != slowmo_override) {
        speed_changed_at = GetTickCount64();
        speed_was_changed = true;
    }
    slowmo_override = override_now;
    update_speed_hud(window, active);
}

static void native_speed_changed(const DK2ML_Option *option,void *user){
    (void)option;(void)user;
    speed_feature_enabled=native_enabled?1:0;
    if(!native_enabled)InterlockedExchange(&speed_update_armed,0);
    if(!native_enabled){percent=100;speed_selected_factor=1.0f;}
    WritePrivateProfileStringW(L"Speed",L"Enabled",native_enabled?L"1":L"0",native_config);
}
void qol_reset_speed_runtime(void){
    percent=100;speed_selected_factor=1.0f;
    last_custom_percent=atomic_load(&requested_default_percent);
    applied_default_percent=last_custom_percent;
    speed_changed_at=GetTickCount64();speed_was_changed=true;
}
static void speed_map_loaded(const DK2ML_Event *event,void *user){
    (void)event;(void)user;
    percent=100;
    speed_selected_factor=1.0f;
    slowmo_override=false;
    speed_was_changed=false;
    atomic_store(&speed_hud_value,0);
    for(int i=0;i<3;i++)held[i]=qol_speed_key_down(i)!=0;
}
static void native_frame(const DK2ML_Event *event,void *user){
    (void)event;(void)user;
    InterlockedExchange(&speed_replaying,native_api->IsReplaying()?1:0);
    on_present(NULL);
}
int qol_speed_init(const DK2ML_API *loader,const DK2ML_PluginInfo *info){
    (void)info;native_api=loader;
    if(!qol_select_115(loader,&image)||!loader->IsReplaying||
        !loader->IsGameMenuOpen||!loader->GetGameState||
        (uintptr_t)loader->ResolveSymbol("g_replayFileUncompressed")!=image+0x1486fd0||
        (uintptr_t)loader->ResolveSymbol("GameServer::Update")!=image+0x312340||
        loader->GetEnumValue("GameClient::eCGameState","CGAMESTATE_RUNNING",&speed_running_state)!=DK2ML_OK||
        loader->GetFieldOffset("GameServer","m_gameSpeed")!=0x7e210||
        loader->GetFieldOffset("GameCommon","m_gameState")!=0x290||
        loader->GetFieldOffset("GameCommon","m_gameFlags")!=0x294)return 1;
    const wchar_t *directory=loader->GetConfigDir();
    if(!directory||wcslen(directory)+13>=MAX_PATH)return 1;
    swprintf(native_config,MAX_PATH,L"%lssettings.ini",directory);
    native_enabled=GetPrivateProfileIntW(L"Speed",L"Enabled",1,native_config)!=0;
    speed_feature_enabled=native_enabled?1:0;
    DK2ML_Option option={0};option.structSize=sizeof option;option.type=DK2ML_OPTION_BOOL;
    option.label="Enable Speed Changer";option.value=&native_enabled;option.onChange=native_speed_changed;
    if(loader->AddOption(&option)!=DK2ML_OK)return 1;
    void *update=loader->ResolveSymbol("GameServer::Update");
    if((uintptr_t)update!=image+0x312340||
       loader->CreateSafeHook(update,speed_gate_pre,speed_gate_post,NULL)!=DK2ML_OK||
       loader->EnableHook(update)!=DK2ML_OK)return 1;
    if(loader->Subscribe(DK2ML_EVENT_MAP_LOADED,speed_map_loaded,NULL)!=DK2ML_OK||
       loader->Subscribe(DK2ML_EVENT_FRAME,native_frame,NULL)!=DK2ML_OK)return 1;
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID reserved){
    (void)instance;
    if(reason==DLL_PROCESS_DETACH&&!reserved){
        speed_feature_enabled=0;
        InterlockedExchange(&speed_update_armed,0);
        if(installed){DWORD old,ignored;if(VirtualProtect(target,original_length,PAGE_EXECUTE_READWRITE,&old)){
            memcpy(target,original_instruction,original_length);VirtualProtect(target,original_length,old,&ignored);
            FlushInstructionCache(GetCurrentProcess(),target,original_length);
        }}
    }
    return TRUE;
}

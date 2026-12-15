#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../replay_normal_speed/normalizer.h"

__declspec(dllexport) const char *DESCRIPTION = "Replay-only normalization of recorded native slow motion and custom simulation speeds.";

static uintptr_t image;
#include "port_common.h"
#include "../native/build_114.h"
DK2ML_PLUGIN_MANIFEST(3, "Normal Speed Replays", "1.0.1", "Rake5000", "", 112);
static unsigned normalized;
static bool previously_replaying;
static const uint32_t mission_ending_state = 2;
static bool replay_113;
static uintptr_t interpolation_offset=0x107260;


static void log_text(int level, const char *message) {
    (void)level;
#ifdef R5K_QOL_DIAGNOSTICS
    api->Log("%s", message);
#else
    (void)message;
#endif
}
static bool read_at(uintptr_t address, void *out, SIZE_T count) {
    SIZE_T actual = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), (void *)address,
        out, count, &actual) && actual == count;
}
static bool is_replay(void) {
    if(replay_113)return api->IsReplaying()!=0;
    uintptr_t stream = 0;
    return read_at(image + 0x137cdb8, &stream, sizeof(stream)) && stream;
}

static void advance_post(DK2ML_Regs *regs, void *user) {
    (void)user;
    if (!enabled || !regs->scratch[0]) return;
    void *client = (void *)(uintptr_t)regs->scratch[1];
    uintptr_t p = (uintptr_t)client;
    uint32_t previous_game_source = (uint32_t)regs->scratch[2];
    bool have_previous = regs->scratch[3] != 0;
    if (!is_replay()) return;
    uint32_t phase, mission_state, t[4];
    if (!read_at(p + 0x7e208, &phase, 4) || phase != 8 ||
        !read_at(p + 0x290, &mission_state, 4) || mission_state == mission_ending_state ||
        !read_at(p + interpolation_offset, t, sizeof(t))) return;
    // t = interpolation real-source, real-target, game-source, game-target.
    uint32_t game_source = t[2], game_target = t[3];
    // Replay packets are often consumed immediately, without lookahead. In
    // that case the engine sets both game endpoints to the new snapshot and
    // supplies a default real interval. Use the last observed game delta.
    if (game_target == game_source && have_previous) {
        game_source = previous_game_source;
        game_target = t[2];
    }
    uint32_t adjusted = replay_interval(t[0], t[1], game_source, game_target);
    if (adjusted == t[1]) return;
    SIZE_T actual = 0;
    if (!WriteProcessMemory(GetCurrentProcess(), (void *)(p + interpolation_offset + sizeof(uint32_t)),
        &adjusted, sizeof(adjusted), &actual) || actual != sizeof(adjusted)) return;
    ++normalized;
    if (normalized <= 3) {
        char message[180];
        snprintf(message, sizeof(message), "DK2 Replay: interval %lu -> %lu ms (game delta %lu); snapshot state retained.",
            (unsigned long)(t[1] - t[0]), (unsigned long)(adjusted - t[0]),
            (unsigned long)(game_target - game_source));
        log_text(3, message);
    }
}


static int advance_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    uint32_t previous = 0;
    regs->scratch[0] = enabled && is_replay();
    regs->scratch[1] = DK2ML_Arg(regs, 0);
    regs->scratch[3] = regs->scratch[0] &&
        read_at((uintptr_t)regs->scratch[1] + interpolation_offset + 2*sizeof(uint32_t), &previous, sizeof(previous));
    regs->scratch[2] = previous;
    return DK2ML_CALL_ORIGINAL;
}
static void frame(const DK2ML_Event *event, void *user) {
    (void)event; (void)user;
    bool replaying = is_replay();
    if (replaying && !previously_replaying) normalized = 0;
    previously_replaying = replaying;
}
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *loader, const DK2ML_PluginInfo *info) {
    (void)info;
    const unsigned version=loader->GetGameVersion();
    if(version!=112&&version!=113&&!QOL_NATIVE_VERSION(version))return 1;
    const bool replay_114=QOL_NATIVE_VERSION(version);
    replay_113=version!=112;
    if(replay_113){
        // Verified against the 1.13 snapshot function and the symbol pack.
        if(!loader->IsReplaying||
            loader->GetFieldOffset("GameClient","m_state")!=0x7e208||
            loader->GetFieldOffset("GameCommon","m_gameState")!=0x290||
            loader->GetFieldOffset("GameClient","m_interpTimeSource")!=0x107280||
            loader->GetFieldOffset("GameClient","m_interpTimeTarget")!=0x107284||
            loader->GetFieldOffset("GameClient","m_interpGameTimeSource")!=0x107288||
            loader->GetFieldOffset("GameClient","m_interpGameTimeTarget")!=0x10728c)return 1;
        interpolation_offset=0x107280;
        const uintptr_t camera=(uintptr_t)loader->ResolveSymbol("GameClient::UpdateCamera");
        const uintptr_t camera_rva=0x187c20;
        if(replay_114){if(!qol_select_114(loader,&image))return 1;}
        else {if(!camera||camera<camera_rva)return 1;image=camera-camera_rva;}
        // Exact 1.14 executable and the snapshot interpolation field guards above.
        if(replay_114&&image==(uintptr_t)GetModuleHandleW(NULL)){
            IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;
            if(!read_at(image,&dos,sizeof dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||
               !read_at(image+dos.e_lfanew,&nt,sizeof nt)||nt.Signature!=IMAGE_NT_SIGNATURE||
               nt.FileHeader.TimeDateStamp!=QOL_PROFILE(0x6b0f18c3,0x6b0fe9fc,0x6b212e63)||nt.OptionalHeader.SizeOfImage!=QOL_PROFILE(0x14c6000,0x14a5000,0x155d000))return 1;
        }
    }else image=(uintptr_t)loader->ResolveSymbol("GameClient::UpdateCamera")-0x187f70;
    if (configure(loader, "Play replays at normal speed", "Plays recorded action at 100% speed and keeps the mission-ending slowdown.", replay_113) ||
        !hook_named("GameClient::AdvanceSnapshot", replay_114?QOL_PROFILE(0x18de50,0x1839c0,0x199a80):replay_113?0x183510:0x183990, advance_pre, advance_post) ||
        api->Subscribe(DK2ML_EVENT_FRAME, frame, NULL) != DK2ML_OK) return 1;
    api->Log("Ready: normal-speed replay action and original mission-ending slowdown.");
    return 0;
}

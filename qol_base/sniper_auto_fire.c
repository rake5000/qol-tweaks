#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include "qol_ui.h"
#include "../native/build_115.h"

enum {
    GAME_TIME = 0x8,
    GAME_STATE = 0x290,
    GAME_FLAGS = 0x294,
    CLIENT_FLAGS = 0x7e210,
    GAME_RUNNING = 1,
    GAME_PAUSE_OR_RESUME_LOCK = 0xff,
    GAME_DEPLOY = 0x1e00,
    CLIENT_REPLAY = 0x80,

    LIST_NEXT = 0x8,
    LIST_NODE_OWNER = 0x18,
    SNIPER_TARGET = 0x238,
    SNIPER_CAN_HIT = 0x23c,
    SNIPER_TARGET_IN_COVER = 0x23d,
    SNIPER_MANUAL_AIM = 0x23f,
    SNIPER_AIM_START = 0x270,
    SNIPER_RELOAD_UNTIL = 0x274,
    SNIPER_AIM_DATA = 0x278,
    SNIPER_MIN_AIM = SNIPER_AIM_DATA + 0x8,
    SNIPER_BEST_AIM = SNIPER_AIM_DATA + 0xc,
    SNIPER_AWAITING_SHOT = 999999999
};

typedef void *(*QueueEvent)(void *, int, int);
static const DK2ML_API *api;
static unsigned char *const *client_slot;
static unsigned char *const *game_slot;
static const unsigned char *sniper_list;
static QueueEvent queue_event;
static int64_t running_state;
static int shot_event;
static bool enabled;
static wchar_t config[MAX_PATH];

static struct {
    const unsigned char *client;
    const unsigned char *sniper;
    int32_t target;
    bool fired;
} acquisition;

static int32_t read_int(const unsigned char *object, size_t offset)
{
    int32_t value;
    memcpy(&value, object + offset, sizeof value);
    return value;
}

static unsigned char *read_pointer(const unsigned char *object, size_t offset)
{
    unsigned char *value;
    memcpy(&value, object + offset, sizeof value);
    return value;
}

static void map_loaded(const DK2ML_Event *event, void *user)
{
    (void)event;
    (void)user;
    memset(&acquisition, 0, sizeof acquisition);
}

static int before_sniper_update(DK2ML_Regs *regs, void *user)
{
    (void)user;
    regs->scratch[0] = DK2ML_Arg(regs, 0);
    return DK2ML_CALL_ORIGINAL;
}

static void after_sniper_update(DK2ML_Regs *regs, void *user)
{
    (void)user;
    if (!enabled && !acquisition.sniper)
        return;

    unsigned char *client = *client_slot;
    unsigned char *sniper = (void *)(uintptr_t)regs->scratch[0];
    const unsigned char *first = read_pointer(sniper_list, LIST_NEXT);
    // The stock fire command uses the first sniper in the list.
    if (!client || !sniper || !first || first == read_pointer(sniper_list, 0) ||
        sniper != read_pointer(first, LIST_NODE_OWNER))
        return;

    int32_t target = read_int(sniper, SNIPER_TARGET);
    if (client != acquisition.client || sniper != acquisition.sniper || target != acquisition.target) {
        acquisition.client = client;
        acquisition.sniper = sniper;
        acquisition.target = target;
        acquisition.fired = false;
    }

    int32_t start = read_int(sniper, SNIPER_AIM_START);
    // Manual fire writes the same pending marker. Leave that acquisition consumed.
    if (start == SNIPER_AWAITING_SHOT)
        acquisition.fired = true;
    if (!enabled || !target || acquisition.fired || *game_slot != client ||
        api->GetGameState() != running_state || api->IsReplaying() ||
        api->IsGameMenuOpen() || qol_editor_active() ||
        read_int(client, GAME_STATE) != GAME_RUNNING ||
        (read_int(client, GAME_FLAGS) & (GAME_PAUSE_OR_RESUME_LOCK | GAME_DEPLOY)) ||
        (read_int(client, CLIENT_FLAGS) & CLIENT_REPLAY))
        return;

    int32_t now = read_int(client, GAME_TIME);
    int32_t minimum = read_int(sniper, SNIPER_MIN_AIM);
    int32_t best = read_int(sniper, SNIPER_BEST_AIM);
    // The ready texture uses the hit preview and minimum aim delay.
    // The clear-target tint reaches full green at the best aim delay.
    if (!sniper[SNIPER_CAN_HIT] || sniper[SNIPER_TARGET_IN_COVER] ||
        sniper[SNIPER_MANUAL_AIM] || now < read_int(sniper, SNIPER_RELOAD_UNTIL) ||
        minimum < 0 || best <= minimum || (int64_t)now - start < best)
        return;

    acquisition.fired = true;
    int32_t pending = SNIPER_AWAITING_SHOT;
    memcpy(sniper + SNIPER_AIM_START, &pending, sizeof pending);
    // Match the native shot command's event and pending marker without resuming play.
    queue_event(sniper, shot_event, 0xf);
}

static void setting_changed(const DK2ML_Option *option, void *user)
{
    (void)option;
    (void)user;
    WritePrivateProfileStringW(L"SniperSupport", L"AutoFire", enabled ? L"1" : L"0", config);
}

int qol_sniper_auto_fire_init(const DK2ML_API *loader)
{
    uintptr_t image;
    int64_t event_id;
    if (!qol_select_115(loader, &image) || !loader->IsReplaying ||
        !loader->IsGameMenuOpen || !loader->GetGameState ||
        loader->GetEnumValue("GameClient::eCGameState", "CGAMESTATE_RUNNING", &running_state) != DK2ML_OK ||
        loader->GetEnumValue("Entity_Common::eEntityEvent", "EV_SNIPER_SHOT", &event_id) != DK2ML_OK ||
        event_id != 36)
        return 1;

    void *update = loader->ResolveSymbol("SniperPosition_Client::Update");
    queue_event = (QueueEvent)loader->ResolveSymbol("Entity_Common::Net_AddReliableEvent");
    sniper_list = loader->ResolveSymbol("SniperPosition_Client::typeList");
    game_slot = loader->ResolveSymbol("g_pGameCommon");
    if ((uintptr_t)update != image + 0xce630 || (uintptr_t)queue_event != image + 0x226390 ||
        (uintptr_t)sniper_list != image + 0x8b62b8 || (uintptr_t)game_slot != image + 0x110ff50 ||
        loader->GetFieldOffset("GameCommon", "m_gameTime") != GAME_TIME ||
        loader->GetFieldOffset("GameCommon", "m_gameState") != GAME_STATE ||
        loader->GetFieldOffset("GameCommon", "m_gameFlags") != GAME_FLAGS ||
        loader->GetFieldOffset("GameClient", "m_flags") != CLIENT_FLAGS ||
        loader->GetFieldOffset("SniperPosition_Client", "m_currentTarget") != SNIPER_TARGET ||
        loader->GetFieldOffset("SniperPosition_Client", "m_canHitTarget") != SNIPER_CAN_HIT ||
        loader->GetFieldOffset("SniperPosition_Client", "m_targetInCover") != SNIPER_TARGET_IN_COVER ||
        loader->GetFieldOffset("SniperPosition_Client", "m_isAimingManually") != SNIPER_MANUAL_AIM ||
        loader->GetFieldOffset("SniperPosition_Client", "m_aimStartTime") != SNIPER_AIM_START ||
        loader->GetFieldOffset("SniperPosition_Client", "m_reloadTime") != SNIPER_RELOAD_UNTIL ||
        loader->GetFieldOffset("SniperPosition_Client", "data") != SNIPER_AIM_DATA ||
        loader->GetFieldOffset("SniperPositionCommon", "minAimDelay") != SNIPER_MIN_AIM - SNIPER_AIM_DATA ||
        loader->GetFieldOffset("SniperPositionCommon", "bestAimDelay") != SNIPER_BEST_AIM - SNIPER_AIM_DATA) {
        loader->Log("QOL sniper support: DK2 1.16 symbols or layout did not match.");
        return 1;
    }

    api = loader;
    client_slot = (void *)(image + qol115.client);
    shot_event = (int)event_id;
    const wchar_t *directory = loader->GetConfigDir();
    if (!directory || wcslen(directory) + 13 >= MAX_PATH)
        return 1;
    swprintf(config, MAX_PATH, L"%lssettings.ini", directory);
    enabled = GetPrivateProfileIntW(L"SniperSupport", L"AutoFire", 0, config) != 0;

    DK2ML_Option option = {0};
    option.structSize = sizeof option;
    option.type = DK2ML_OPTION_BOOL;
    option.label = QOL_SNIPER_AUTO_FIRE_LABEL;
    option.tooltip = "Fire once per target acquisition when the reticle is fully green and ready during live play.";
    option.value = &enabled;
    option.onChange = setting_changed;
    return loader->AddOption(&option) != DK2ML_OK ||
        loader->Subscribe(DK2ML_EVENT_MAP_LOADED, map_loaded, NULL) != DK2ML_OK ||
        loader->CreateSafeHook(update, before_sniper_update, after_sniper_update, NULL) != DK2ML_OK ||
        loader->EnableHook(update) != DK2ML_OK;
}

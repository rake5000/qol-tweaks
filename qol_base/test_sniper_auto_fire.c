#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "sniper_auto_fire.c"

static unsigned char client[CLIENT_FLAGS + sizeof(int32_t)];
static unsigned char sniper[SNIPER_BEST_AIM + sizeof(int32_t)];
static unsigned char list[LIST_NEXT + sizeof(void *)];
static unsigned char node[LIST_NODE_OWNER + sizeof(void *)];
static unsigned char *client_value = client;
static unsigned char *game_value = client;
static int shots;
static int live = 1;
static int replay;
static int menu;
static int editor;

int qol_editor_active(void) { return editor; }
static int64_t get_state(void) { return live; }
static int is_replaying(void) { return replay; }
static int is_menu_open(void) { return menu; }

static void *shot(void *who, int event, int bits)
{
    assert(who == sniper && event == 36 && bits == 0xf);
    assert(read_int(sniper, SNIPER_AIM_START) == SNIPER_AWAITING_SHOT);
    ++shots;
    return NULL;
}

static void set_int(unsigned char *object, size_t offset, int32_t value)
{
    memcpy(object + offset, &value, sizeof value);
}

static void set_pointer(unsigned char *object, size_t offset, unsigned char *value)
{
    memcpy(object + offset, &value, sizeof value);
}

static void update(void)
{
    DK2ML_Regs regs = { .rcx = (uintptr_t)sniper };
    assert(before_sniper_update(&regs, NULL) == DK2ML_CALL_ORIGINAL);
    after_sniper_update(&regs, NULL);
}

int main(void)
{
    const DK2ML_API loader = {
        .GetGameState = get_state,
        .IsReplaying = is_replaying,
        .IsGameMenuOpen = is_menu_open
    };
    api = &loader;
    client_slot = &client_value;
    game_slot = &game_value;
    sniper_list = list;
    queue_event = shot;
    shot_event = 36;
    running_state = 1;
    set_pointer(list, 0, list);
    set_pointer(list, LIST_NEXT, node);
    set_pointer(node, LIST_NODE_OWNER, sniper);
    set_int(client, GAME_STATE, GAME_RUNNING);
    set_int(client, GAME_TIME, 2000);
    set_int(sniper, SNIPER_TARGET, 10);
    set_int(sniper, SNIPER_MIN_AIM, 500);
    set_int(sniper, SNIPER_BEST_AIM, 2000);
    sniper[SNIPER_CAN_HIT] = 1;

    update();
    assert(shots == 0); // Default off, even for a fully ready shot.
    enabled = true;
    set_int(client, GAME_TIME, 1999);
    update();
    assert(shots == 0); // Ready shape alone is insufficient.
    set_int(client, GAME_TIME, 2000);
    sniper[SNIPER_CAN_HIT] = 0;
    update();
    assert(shots == 0);
    sniper[SNIPER_CAN_HIT] = 1;
    sniper[SNIPER_TARGET_IN_COVER] = 1;
    update();
    assert(shots == 0);
    sniper[SNIPER_TARGET_IN_COVER] = 0;
    sniper[SNIPER_MANUAL_AIM] = 1;
    update();
    assert(shots == 0);
    sniper[SNIPER_MANUAL_AIM] = 0;
    set_int(sniper, SNIPER_RELOAD_UNTIL, 2001);
    update();
    assert(shots == 0);
    set_int(sniper, SNIPER_RELOAD_UNTIL, 2000);

    const int32_t stopped_flags[] = {0x1, 0x10, 0x80, 0x200, 0x1000};
    for (size_t i = 0; i < sizeof stopped_flags / sizeof stopped_flags[0]; ++i) {
        set_int(client, GAME_FLAGS, stopped_flags[i]);
        update();
        assert(shots == 0);
    }
    set_int(client, GAME_FLAGS, 0);
    replay = 1;
    update();
    assert(shots == 0);
    replay = 0;
    set_int(client, CLIENT_FLAGS, CLIENT_REPLAY);
    update();
    assert(shots == 0);
    set_int(client, CLIENT_FLAGS, 0);
    menu = 1;
    update();
    assert(shots == 0);
    menu = 0;
    editor = 1;
    update();
    assert(shots == 0);
    editor = 0;
    live = 0;
    update();
    assert(shots == 0);
    live = 1;
    set_int(client, GAME_STATE, 2);
    update();
    assert(shots == 0);
    set_int(client, GAME_STATE, GAME_RUNNING);
    game_value = NULL;
    update();
    assert(shots == 0);
    game_value = client;

    update();
    assert(shots == 1);
    update();
    assert(shots == 1);
    set_int(sniper, SNIPER_AIM_START, 0);
    sniper[SNIPER_CAN_HIT] = 0;
    update();
    sniper[SNIPER_CAN_HIT] = 1;
    update();
    assert(shots == 1); // Cover changes and a reload preserve this acquisition.
    set_int(sniper, SNIPER_TARGET, 0);
    update();
    set_int(sniper, SNIPER_TARGET, 10);
    update();
    assert(shots == 2); // A target can be lost and reacquired.

    set_int(sniper, SNIPER_TARGET, 11);
    set_int(sniper, SNIPER_AIM_START, SNIPER_AWAITING_SHOT); // Manual command.
    update();
    set_int(sniper, SNIPER_AIM_START, 0);
    update();
    assert(shots == 2);
    set_int(sniper, SNIPER_TARGET, 12);
    update();
    assert(shots == 3);
    set_int(sniper, SNIPER_AIM_START, 0);
    map_loaded(NULL, NULL);
    update();
    assert(shots == 4); // A restarted mission can reuse the same entity IDs.
    puts("PASS: sniper auto-fire readiness, live play, and acquisition guards.");
    return 0;
}

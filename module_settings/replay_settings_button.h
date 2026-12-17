#ifndef R5K_REPLAY_SETTINGS_BUTTON_H
#define R5K_REPLAY_SETTINGS_BUTTON_H
#include <stdbool.h>

// Standalone XML item moved into the native replay HUD using the loader GUI kit.
// GUI_LOADED invalidates placement state. No native pointers survive a reload.
typedef struct {
    bool enabled,attached,failed;
    int click_event;
} ReplaySettingsButton;

static inline void replay_settings_reset(ReplaySettingsButton *state){
    state->attached=false;
    state->failed=false;
}

static inline bool replay_settings_window_allowed(bool from_replay,bool menu_open,bool replaying){
    return from_replay?replaying:menu_open;
}

static inline void replay_settings_attach(ReplaySettingsButton *state,const DK2ML_API *api,DK2ML_GuiCallbackFn callback){
    if(!state->enabled||state->attached||state->failed||!api->IsReplaying())return;
    void *container=api->GuiFind(NULL,"#r5k_replay_settings");
    void *hud=api->GuiFind(NULL,"HUD_Replay_Full");
    if(!container||!hud)return; // GUI may still be loading
    void *button=api->GuiFind(container,"#r5k_replay_settings_button");
    if(!button||api->GuiSetCallback(button,state->click_event,callback,NULL)!=DK2ML_OK||
       (api->GuiParent(container)!=hud&&api->GuiAddChild(hud,container)!=DK2ML_OK)){
        api->GuiShow(container,0);
        state->failed=true;
        api->Log("Module Settings: could not attach replay HUD button.");
        return;
    }
    api->GuiShow(container,1);
    state->attached=true;
    api->Log("Module Settings: replay HUD button attached to HUD_Replay_Full.");
}
#endif

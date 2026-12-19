#ifndef R5K_REPLAY_SETTINGS_BUTTON_H
#define R5K_REPLAY_SETTINGS_BUTTON_H
#include <stdbool.h>
#include <string.h>

// Standalone XML item moved into the native replay HUD using the loader GUI kit.
// GUI_LOADED invalidates placement state. No native pointers survive a reload.
typedef struct {
    bool enabled,attached,failed,missing_reported;
    int click_event;
    void *hud,*container;
    float origin_x;
} ReplaySettingsButton;

static inline void replay_settings_reset(ReplaySettingsButton *state){
    state->attached=false;
    state->failed=false;
    state->missing_reported=false;
    state->hud=NULL;
    state->container=NULL;
    state->origin_x=-876.0f;
}

static inline bool replay_settings_window_allowed(bool from_replay,bool menu_open,bool replaying){
    return from_replay?replaying:menu_open;
}

static inline void replay_settings_attach(ReplaySettingsButton *state,const DK2ML_API *api,DK2ML_GuiCallbackFn callback){
    if(!state->enabled||state->attached||state->failed)return;
    void *container=api->GuiFind(NULL,"#r5k_replay_settings");
    void *hud=api->GuiFind(NULL,"HUD_Replay_Full");
    if(!container||!hud){
        if(!state->missing_reported&&(hud||api->IsReplaying())){
            api->Log("Module Settings: replay HUD lookup pending (custom XML item=%d, native HUD=%d, IsReplaying=%d).",
                container!=NULL,hud!=NULL,api->IsReplaying());
            state->missing_reported=true;
        }
        return; // GUI may still be loading
    }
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
    state->hud=hud;
    state->container=container;
    state->origin_x=-876.0f;
    api->Log("Module Settings: replay HUD button attached to HUD_Replay_Full (IsReplaying=%d).",api->IsReplaying());
}

static inline void replay_settings_place(ReplaySettingsButton *state,const DK2ML_API *api,float viewport_half_width){
    if(!state->attached||!api->GuiSetOrigin||!api->GuiChildren||!api->GuiName)return;

    // The stock and HudTweaks bars share these children and the 94-unit button spacing.
    // Unknown children may occupy the right slot, so keep the left fallback in that case.
    static const char *const base_names[]={
        "progress_bar","","","HUD_Paused","HUD_Playing","","","HUD_NVG",""
    };
    void *children[16];
    const int base_count=sizeof base_names/sizeof base_names[0];
    const int capacity=sizeof children/sizeof children[0];
    const int count=api->GuiChildren(state->hud,children,capacity);
    bool known=count>=base_count&&count<=capacity;
    bool freecam=false,crd=false;
    for(int i=0;known&&i<count;i++){
        const char *name=api->GuiName(children[i]);
        if(!name)known=false;
        else if(i<base_count)known=strcmp(name,base_names[i])==0;
        else if(children[i]==state->container)continue;
        else if(strcmp(name,"#dk2ml_freecam_lock_replay")==0||
                strcmp(name,"#dk2ml_freecam_replay")==0)freecam=true;
        else if(strcmp(name,"#dk2ml_crd_replay_settings")==0)crd=true;
        else known=false;
    }
    const float right=682.0f+(freecam?188.0f:0.0f)+(crd?94.0f:0.0f);
    // Leave room for the button and the screen-aligned replay hide arrow.
    const float x=known&&viewport_half_width>=right+136.0f?right:-876.0f;
    if(x!=state->origin_x&&api->GuiSetOrigin(state->container,x,0.0f)==DK2ML_OK)
        state->origin_x=x;
}
#endif

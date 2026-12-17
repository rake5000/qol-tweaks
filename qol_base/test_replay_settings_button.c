#include <assert.h>
#include <string.h>
#include "../enemy_autopause/sdk/include/dk2ml.h"
#include "../module_settings/replay_settings_button.h"

static int hud,container,button;
static bool playing,available,attached,shown,fail_binding;
static int binds,moves,logs;
static void *find(void *under,const char *name){
    if(!available)return NULL;
    if(!under&&strcmp(name,"HUD_Replay_Full")==0)return &hud;
    if(!under&&strcmp(name,"#r5k_replay_settings")==0)return &container;
    if(under==&container&&strcmp(name,"#r5k_replay_settings_button")==0)return &button;
    return NULL;
}
static void *parent(void *item){assert(item==&container);return attached?&hud:NULL;}
static DK2ML_Status add(void *p,void *item){assert(p==&hud&&item==&container);moves++;attached=true;return DK2ML_OK;}
static void show(void *item,int value){assert(item==&container);shown=value!=0;}
static void click(void *item,float x,float y,void *user){(void)item;(void)x;(void)y;(void)user;}
static DK2ML_Status bind(void *item,int event,DK2ML_GuiCallbackFn cb,void *user){
    assert(item==&button&&event==7&&cb==click&&!user);
    binds++;return fail_binding?DK2ML_ERROR:DK2ML_OK;
}
static int replaying(void){return playing;}
static void log_message(const char *format,...){assert(format);logs++;}
int main(void){
    DK2ML_API api={0};
    api.GuiFind=find;api.GuiParent=parent;api.GuiAddChild=add;api.GuiShow=show;
    api.GuiSetCallback=bind;api.IsReplaying=replaying;api.Log=log_message;
    ReplaySettingsButton state={.enabled=true,.click_event=7};
    replay_settings_attach(&state,&api,click);
    assert(!binds&&!moves&&!shown);
    playing=true;
    replay_settings_attach(&state,&api,click);
    assert(!state.failed&&!state.attached&&logs==1);
    replay_settings_attach(&state,&api,click);
    assert(logs==1);
    playing=false;
    available=true;
    replay_settings_attach(&state,&api,click);
    assert(state.attached&&shown&&binds==1&&moves==1&&logs==2);
    replay_settings_attach(&state,&api,click);
    assert(binds==1&&moves==1);
    replay_settings_reset(&state);attached=false;shown=false;fail_binding=true;
    replay_settings_attach(&state,&api,click);
    assert(state.failed&&!shown&&moves==1&&binds==2);
    replay_settings_attach(&state,&api,click);
    assert(binds==2);
    replay_settings_reset(&state);fail_binding=false;
    replay_settings_attach(&state,&api,click);
    assert(state.attached&&shown&&moves==2&&binds==3);
    assert(replay_settings_window_allowed(true,false,true));
    assert(!replay_settings_window_allowed(true,true,false));
    assert(replay_settings_window_allowed(false,true,false));
    assert(!replay_settings_window_allowed(false,false,true));
    return 0;
}

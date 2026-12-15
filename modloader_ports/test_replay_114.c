#undef NDEBUG
#include <assert.h>
#include "normal_speed_replays.c"

static unsigned version=114, hooked, subscribed;
static bool bad_layout,bad_symbol,build_b,build_115,bad_tuple;
static int playing_replay=1;
static unsigned char client[0x1072a0];
static uint32_t version_fn(void){return version;}
static int replay_fn(void){return playing_replay;}
static const wchar_t *config_fn(void){return NULL;}
static void log_fn(const char *fmt,...){(void)fmt;}
static int32_t field_fn(const char *type,const char *field){
    (void)type;
    if(!strcmp(field,"m_state"))return 0x7e208;
    if(!strcmp(field,"m_gameState"))return 0x290;
    if(!strcmp(field,"m_interpTimeSource"))return bad_layout?0x10727c:0x107280;
    if(!strcmp(field,"m_interpTimeTarget"))return 0x107284;
    if(!strcmp(field,"m_interpGameTimeSource"))return 0x107288;
    if(!strcmp(field,"m_interpGameTimeTarget"))return 0x10728c;
    return -1;
}
static void *resolve_fn(const char *name){
    if(!strcmp(name,"GameClient::UpdateCamera"))return (void*)(uintptr_t)(build_115?0x14019ed10ULL:build_b?0x140187f60ULL:0x1401924d0ULL);
    if(!strcmp(name,"g_pGameClient"))return (void*)(uintptr_t)(build_115?0x1410ec2b0ULL:build_b?0x141039c60ULL:0x14105d400ULL);
    if(!strcmp(name,"g_pGameInput"))return (void*)(uintptr_t)(bad_tuple?0:build_115?0x1410c1d40ULL:build_b?0x14100f700ULL:0x141032ea0ULL);
    if(!strcmp(name,"g_pRenderer"))return (void*)(uintptr_t)(build_115?0x1410ec2a0ULL:build_b?0x141039c50ULL:0x14105d3f0ULL);
    if(!strcmp(name,"GameClient::AdvanceSnapshot"))return (void*)(uintptr_t)(bad_symbol?0x14018de60ULL:build_115?0x140199a80ULL:build_b?0x1401839c0ULL:0x14018de50ULL);
    if(!strcmp(name,"ImGui::Checkbox")||!strcmp(name,"ImGui::Text"))return (void*)(uintptr_t)1;
    return NULL;
}
static DK2ML_Status create_fn(void *target,DK2ML_PreFn pre,DK2ML_PostFn post,void *user){
    (void)user;
    assert(target==(void*)(uintptr_t)(build_115?0x140199a80ULL:build_b?0x1401839c0ULL:0x14018de50ULL)&&pre==advance_pre&&post==advance_post);
    ++hooked;return DK2ML_OK;
}
static DK2ML_Status enable_fn(void *target){assert(target==(void*)(uintptr_t)(build_115?0x140199a80ULL:build_b?0x1401839c0ULL:0x14018de50ULL));return DK2ML_OK;}
static DK2ML_Status add_fn(const DK2ML_Option *o){assert(o->structSize==sizeof *o);return DK2ML_OK;}
static DK2ML_Status publish_fn(const char *name,uint32_t v,const void *table){
    (void)v;assert(!strcmp(name,"Rake5000.Settings.NormalSpeedReplays")&&table);return DK2ML_OK;
}
static DK2ML_Status subscribe_fn(DK2ML_EventType type,DK2ML_EventFn fn,void *user){
    (void)user;assert(type==DK2ML_EVENT_FRAME&&fn==frame);++subscribed;return DK2ML_OK;
}
static void put(size_t off,uint32_t value){memcpy(client+off,&value,4);}
static uint32_t get(size_t off){uint32_t value;memcpy(&value,client+off,4);return value;}
int main(void){
    const DK2ML_API loader={.GetGameVersion=version_fn,.ResolveSymbol=resolve_fn,.GetFieldOffset=field_fn,
        .GetConfigDir=config_fn,.Log=log_fn,.IsReplaying=replay_fn,.CreateSafeHook=create_fn,
        .EnableHook=enable_fn,.AddOption=add_fn,.PublishInterface=publish_fn,.Subscribe=subscribe_fn};
    version=115;assert(DK2ML_PluginInit(&loader,NULL)!=0&&!hooked);
    version=114;bad_layout=true;assert(DK2ML_PluginInit(&loader,NULL)!=0&&!hooked);
    bad_layout=false;bad_symbol=true;assert(DK2ML_PluginInit(&loader,NULL)!=0&&!hooked);
    bad_symbol=false;assert(DK2ML_PluginInit(&loader,NULL)==0&&hooked==1&&subscribed==1);
    put(0x7e208,8);put(0x290,1);
    DK2ML_Regs regs={0};regs.rcx=(uintptr_t)client;
    put(0x107288,1000);assert(advance_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);
    put(0x107280,2000);put(0x107284,2200);put(0x107288,1050);put(0x10728c,1100);
    advance_post(&regs,NULL);assert(get(0x107284)==2050);
    // No lookahead: use the prior simulation timestamp, not a fabricated interval.
    put(0x107288,1100);advance_pre(&regs,NULL);
    put(0x107280,3000);put(0x107284,3200);put(0x107288,1150);put(0x10728c,1150);
    advance_post(&regs,NULL);assert(get(0x107284)==3050);
    // Do not touch the end-of-mission slowdown or non-replay state.
    put(0x290,2);put(0x107284,3200);advance_post(&regs,NULL);assert(get(0x107284)==3200);
    put(0x290,1);playing_replay=0;advance_post(&regs,NULL);assert(get(0x107284)==3200);
    build_b=true;playing_replay=1;bad_tuple=true;
    assert(DK2ML_PluginInit(&loader,NULL)!=0&&hooked==1);
    bad_tuple=false;assert(DK2ML_PluginInit(&loader,NULL)==0&&hooked==2&&qol_build_114b);
    put(0x107288,1200);advance_pre(&regs,NULL);
    put(0x107280,4000);put(0x107284,4200);put(0x107288,1250);put(0x10728c,1300);
    advance_post(&regs,NULL);assert(get(0x107284)==4050);
    puts("PASS: 114-A and 114-B replay binding and layout rejection, snapshot normalization, no-lookahead pacing, end-state and live-game preservation.");
    version=115;build_115=true;bad_tuple=true;
    assert(DK2ML_PluginInit(&loader,NULL)!=0&&hooked==2);
    bad_tuple=false;bad_layout=true;
    assert(DK2ML_PluginInit(&loader,NULL)!=0&&hooked==2);
    bad_layout=false;bad_symbol=true;
    assert(DK2ML_PluginInit(&loader,NULL)!=0&&hooked==2);
    bad_symbol=false;version=114;
    assert(DK2ML_PluginInit(&loader,NULL)!=0&&hooked==2);
    version=115;
    assert(DK2ML_PluginInit(&loader,NULL)==0&&hooked==3&&subscribed==3&&qol_build_115&&!qol_build_114b);
    put(0x107288,1300);advance_pre(&regs,NULL);
    put(0x107280,5000);put(0x107284,5200);put(0x107288,1350);put(0x10728c,1400);
    advance_post(&regs,NULL);assert(get(0x107284)==5050);
    puts("PASS: 115 replay profile, mismatched build/layout/symbol rejection and production snapshot normalization.");
    return 0;
}

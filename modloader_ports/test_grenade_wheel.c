#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include "cursor_hotkeys.c"

unsigned qol_resolve_key(unsigned key,unsigned mods){(void)mods;return key;}
unsigned qol_current_modifiers(void){return 0;}
int qol_capture_key(unsigned message,unsigned key){(void)message;(void)key;return 0;}
int qol_editor_active(void){return 0;}

static unsigned char client[0x105840],gui[16];
static unsigned char wheels[2][864],buttons[2][288],switches[2][152];
static unsigned char outer_ring;
static unsigned char opening[0x78],opening_vtable[16];
static const uint32_t opening_id=3;
static unsigned char waypoint[0x228],human[1200],vtable[16],actions[2][72],item[48];
static void *action_lists[2][1];
static int page,action_clicks,switch_clicks,hidden,wrong_waypoint;
static bool merged,outer_first;
static void *clicked;

static void put_pointer(unsigned char *dst,size_t offset,const void *value) {
    memcpy(dst+offset,&value,sizeof value);
}
static void put_number(unsigned char *dst,size_t offset,int32_t value) {
    memcpy(dst+offset,&value,sizeof value);
}
static void *mock_find(void *root,const char *name) {
    if(root!=wheels[page])return NULL;
    if(merged)return strcmp(name,"#dk2ml_wm_outer")==0?&outer_ring:NULL;
    if(strcmp(name,page?"#switch_to_target_options":"#switch_to_path_options")==0)return switches[page];
    return NULL;
}
static int mock_children(void *root,void **out,int capacity) {
    if(root!=wheels[page]||capacity<1)return 0;
    if(merged&&capacity>=2) {
        out[0]=buttons[outer_first?0:1];
        out[1]=buttons[outer_first?1:0];
        return 2;
    }
    out[0]=buttons[page];
    return 1;
}
static int mock_shown(void *node) {
    if(merged)return node==wheels[page]||node==&outer_ring||node==buttons[0]||node==buttons[1];
    return node==wheels[page]||node==switches[page]||node==buttons[page];
}
static DK2ML_Status mock_click(void *button) {
    if(button==switches[page]) {
        ++switch_clicks;page=1-page;
        put_pointer(gui,8,wheels[page]);
        if(wrong_waypoint)put_number(wheels[page],856,3);
        return DK2ML_OK;
    }
    assert(button==buttons[page]||merged);
    clicked=button;
    ++action_clicks;
    return DK2ML_OK;
}
static void mock_show(void *node,int show) {
    assert(node==wheels[page]&&!show);
    ++hidden;
}
static int candidate_logs, angle_logs, click_logs, aim_reads;
static int32_t mock_field(const char *type,const char *field) {
    assert(!strcmp(type,"Human_Client")&&!strcmp(field,"m_aimDirection"));
    ++aim_reads;
    return 824;
}
static void mock_log(const char *format,...) {
    char line[512];
    va_list args;
    va_start(args,format);
    vsnprintf(line,sizeof line,format,args);
    va_end(args);
    if(strstr(line,"Grenade: candidate"))++candidate_logs;
    if(strstr(line,"angle=180.00"))++angle_logs;
    if(strstr(line,"Grenade: clicked=")&&strstr(line,"radius=187.0"))++click_logs;
}
static void begin_case(int start,int first,int second,int stale) {
    page=start;switch_clicks=0;action_clicks=0;hidden=0;wrong_waypoint=stale;
    merged=outer_first=false;clicked=NULL;
    buttons[0][144]=(unsigned char)first;buttons[1][144]=(unsigned char)second;
    put_pointer(gui,8,wheels[page]);
    put_number(wheels[0],856,1);put_number(wheels[1],856,1);
}
int main(void) {
    static const DK2ML_API loader={.GuiChildren=mock_children,.GuiFind=mock_find,.GuiIsShown=mock_shown,
        .GuiClick=mock_click,.GuiShow=mock_show,.Log=mock_log,.GetFieldOffset=mock_field};
    api=&loader;waypoint_type=1;
    uintptr_t gui_ptr=(uintptr_t)gui,client_ptr=(uintptr_t)client;
    global_gui=(uintptr_t)&gui_ptr;
    global_client=(uintptr_t)&client_ptr;
    entity_pool_offset=744;owner_offset=544;wheel_id_offset=856;
    wheel_clicked_event=81;
    put_pointer(client,0x2e8+8,waypoint);put_pointer(client,0x2e8+16,human);
    put_pointer(waypoint,0,vtable);
    put_pointer(vtable,8,(void*)waypoint_type);
    put_number(waypoint,0x220,2);
    put_number(human,0x10,2);put_number(human,0x32c,1);human[0x333]=1;
    put_pointer(human,1072+88,item);put_number(human,1072+88+12,1);
    put_number(item,32,3);put_pointer(item,40,"Flashbang");
    for(int i=0;i<2;++i){
        switches[i][144]=1;
        action_lists[i][0]=actions[i];
        put_pointer(buttons[i],272,action_lists[i]);put_number(buttons[i],280,1);
        put_number(actions[i],8,6);put_number(actions[i],40,81);
        put_number(actions[i],64,23);put_number(actions[i],68,1);
    }
    begin_case(0,1,1,0);dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&switch_clicks==0&&clicked==buttons[0]&&!hidden);
    begin_case(1,1,1,0);dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&switch_clicks==1&&clicked==buttons[0]&&!hidden);
    begin_case(1,0,1,0);dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&switch_clicks==2&&clicked==buttons[1]&&!hidden);
    begin_case(1,1,1,1);dispatch_grenade(BIND_FLASH);
    assert(!action_clicks&&switch_clicks==1&&!hidden);
    begin_case(0,0,1,0);dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&switch_clicks==1&&page==1&&!hidden);
    begin_case(1,1,0,0);put_pointer(item,40,"FOG_Frag_1x");dispatch_grenade(BIND_FRAG);
    assert(action_clicks==1&&switch_clicks==1&&page==0&&!hidden);
    begin_case(0,0,0,0);dispatch_grenade(BIND_FRAG);
    assert(!action_clicks&&switch_clicks==1&&hidden==1);
    begin_case(0,0,1,1);dispatch_grenade(BIND_FRAG);
    assert(!action_clicks&&switch_clicks==1&&!hidden);
    // Smoke shares the native wheel path; never select a flash or frag.
    assert(resolve_binding('F',true,true,false)==BIND_SMOKE);
    assert(resolve_binding('F',false,false,false)==BIND_FLASH);
    assert(resolve_binding('F',false,true,false)==BIND_FRAG);
    assert(!resolve_binding('F',true,false,false)&&!resolve_binding('F',false,false,true));
    assert(grenade_kind("Smoke Grenade")==3&&grenade_kind("mod_M18_SMOKE_1x")==3);
    assert(grenade_kind("Flashbang")==1&&grenade_kind("FOG_Frag_1x")==2);
    assert(!grenade_kind("Unidentified Grenade")&&!grenade_kind(NULL));
    put_pointer(item,40,"mod_M18_SMOKE_1x");
    begin_case(0,1,1,0);dispatch_grenade(BIND_SMOKE);
    assert(action_clicks==1&&switch_clicks==0&&!hidden);
    begin_case(0,0,1,0);dispatch_grenade(BIND_SMOKE);
    assert(action_clicks==1&&switch_clicks==1&&page==1&&!hidden);
    begin_case(1,1,0,0);dispatch_grenade(BIND_SMOKE);
    assert(action_clicks==1&&switch_clicks==1&&page==0&&!hidden);
    begin_case(0,0,0,0);dispatch_grenade(BIND_SMOKE);
    assert(!action_clicks&&switch_clicks==1&&hidden==1);
    begin_case(0,0,1,1);dispatch_grenade(BIND_SMOKE);
    assert(!action_clicks&&switch_clicks==1&&!hidden);
    put_number(human,1072+88+12,0);
    begin_case(0,1,1,0);dispatch_grenade(BIND_SMOKE);
    assert(!action_clicks&&hidden==1);
    put_number(human,1072+88+12,1);
    put_number(item,32,2);
    begin_case(0,1,1,0);dispatch_grenade(BIND_SMOKE);
    assert(!action_clicks&&hidden==1);
    put_number(item,32,3);
    begin_case(0,1,1,0);dispatch_grenade(BIND_FLASH);
    assert(!action_clicks&&hidden==1);
    begin_case(0,1,1,0);dispatch_grenade(BIND_FRAG);
    assert(!action_clicks&&hidden==1);
    put_pointer(item,40,"FOG_Frag_1x");
    begin_case(0,1,1,0);dispatch_grenade(BIND_SMOKE);
    assert(!action_clicks&&hidden==1);
    put_pointer(item,40,"Flashbang");
    begin_case(0,1,1,0);dispatch_grenade(BIND_SMOKE);
    assert(!action_clicks&&hidden==1);
    // Era's outer and inner copies can have identical click payloads.
    wheel_origin_offset=32;
    const float attached_origin[]={0,-315},free_origin[]={0,-187};
    memcpy(buttons[0]+wheel_origin_offset,attached_origin,sizeof attached_origin);
    memcpy(buttons[1]+wheel_origin_offset,free_origin,sizeof free_origin);
    for(int first=0;first<2;++first) {
        begin_case(0,1,1,0);merged=true;outer_first=first!=0;
        dispatch_grenade(BIND_FLASH);
        assert(action_clicks==1&&!switch_clicks&&clicked==buttons[0]);
    }
    begin_case(0,0,1,0);merged=true;
    dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&!switch_clicks&&clicked==buttons[1]);
    begin_case(0,1,0,0);merged=true;
    dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&!switch_clicks&&clicked==buttons[0]);
    grenade_facing_available=true;
    grenade_door_type=2;
    grenade_window_type=3;
    put_pointer(client,0x2e8+24,opening);
    put_pointer(opening,0,opening_vtable);
    put_number(opening,0x10,opening_id);
    const float ahead[3]={10,0,0},away[3]={-1,0,0},sideways[3]={0,0,1};
    const float toward[3]={1,0,0},within_cone[3]={4,0,3},outside_cone[3]={3,0,4};
    const float no_facing[3]={0,1,0};
    memcpy(opening+108,ahead,sizeof ahead);
    for(int window=0;window<2;++window) {
        put_pointer(opening_vtable,8,(void *)(window?grenade_window_type:grenade_door_type));
        for(int start=0;start<2;++start) {
            // Stock: test either starting page and both representations of the target ID.
            put_pointer(wheels[0],848,window?NULL:&opening_id);
            put_pointer(wheels[1],848,window?NULL:&opening_id);
            put_number(waypoint,0x1f4,window?opening_id:0);
            memcpy(human+144,toward,sizeof toward);
            begin_case(start,1,1,0);dispatch_grenade(BIND_FLASH);
            assert(action_clicks==1&&clicked==buttons[0]&&switch_clicks==start);
            memcpy(human+144,away,sizeof away);
            begin_case(start,1,1,0);dispatch_grenade(BIND_FLASH);
            assert(action_clicks==1&&clicked==buttons[1]&&switch_clicks==1-start);

            // Merged: reverse tree order to exercise ranking in both directions.
            memcpy(human+144,within_cone,sizeof within_cone);
            begin_case(0,1,1,0);merged=true;outer_first=start!=0;
            dispatch_grenade(BIND_FLASH);
            assert(action_clicks==1&&clicked==buttons[0]&&!switch_clicks);
            memcpy(human+144,outside_cone,sizeof outside_cone);
            begin_case(0,1,1,0);merged=true;outer_first=start!=0;
            dispatch_grenade(BIND_FLASH);
            assert(action_clicks==1&&clicked==buttons[1]&&!switch_clicks);
        }
    }
    // Era builds a targeted page, then clears both native target sources
    // when it rebuilds as a path page. The outer ring retains target actions.
    grenade_path_page=2;
    put_pointer(opening_vtable,8,(void *)grenade_door_type);
    begin_case(0,1,1,0);
    put_pointer(wheels[0],848,&opening_id);
    DK2ML_Regs wheel_open={.rdx=(uintptr_t)waypoint,.r8=2};
    capture_grenade_wheel_target(&wheel_open,NULL);
    put_pointer(wheels[0],848,NULL);
    put_number(waypoint,0x1f4,0);
    merged=true;
    memcpy(human+144,away,sizeof away);
    dispatch_grenade(BIND_FLASH);
    assert(clicked==buttons[1]&&action_clicks==1&&!switch_clicks);
    begin_case(0,1,1,0);merged=true;
    memcpy(human+144,toward,sizeof toward);
    dispatch_grenade(BIND_FLASH);
    assert(clicked==buttons[0]&&action_clicks==1&&!switch_clicks);

    ActionWheelContext other;
    assert(read_action_wheel(&other));
    ++other.waypoint_id;
    assert(!read_merged_grenade_target(&other));
    wheel_open.r8=1;
    capture_grenade_wheel_target(&wheel_open,NULL);
    memcpy(human+144,away,sizeof away);
    begin_case(0,1,1,0);merged=true;
    dispatch_grenade(BIND_FLASH);
    assert(clicked==buttons[0]&&action_clicks==1&&!switch_clicks);
    put_number(waypoint,0x1f4,opening_id);

    assert(!candidate_logs&&!click_logs&&!angle_logs&&!aim_reads);
    grenade_diagnostics_option=true;
    grenade_diagnostics_changed(NULL,NULL);
    memcpy(human+144,away,sizeof away);
    begin_case(0,1,1,0);merged=true;
    dispatch_grenade(BIND_FLASH);
    assert(clicked==buttons[1]&&candidate_logs==2&&angle_logs==1&&click_logs==1&&aim_reads==1);
    begin_case(0,1,1,0);
    dispatch_grenade(BIND_FLASH);
    assert(clicked==buttons[1]&&candidate_logs==4&&angle_logs==2&&aim_reads==2);
    grenade_diagnostics_option=false;
    grenade_diagnostics_changed(NULL,NULL);
    begin_case(0,1,1,0);merged=true;
    dispatch_grenade(BIND_FLASH);
    assert(clicked==buttons[1]&&candidate_logs==4&&angle_logs==2&&click_logs==1&&aim_reads==2);
    memcpy(human+144,sideways,sizeof sideways);
    begin_case(0,1,0,0);dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&clicked==buttons[0]&&switch_clicks==2);
    begin_case(0,1,0,0);merged=true;dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&clicked==buttons[0]&&!switch_clicks);
    begin_case(0,1,1,1);dispatch_grenade(BIND_FLASH);
    assert(!action_clicks&&switch_clicks==1&&!hidden);
    memcpy(human+144,no_facing,sizeof no_facing);
    begin_case(0,1,1,0);dispatch_grenade(BIND_FLASH);
    assert(action_clicks==1&&clicked==buttons[0]&&!switch_clicks);
    for(int i=0;i<2;++i)put_number(actions[i],64,17);
    begin_case(0,1,1,0);dispatch_suppression();
    assert(action_clicks==1&&switch_clicks==0&&!hidden);
    begin_case(0,0,1,0);dispatch_suppression();
    assert(action_clicks==1&&switch_clicks==1&&page==1&&!hidden);
    begin_case(1,1,0,0);dispatch_suppression();
    assert(action_clicks==1&&switch_clicks==1&&page==0&&!hidden);
    begin_case(0,0,0,0);dispatch_suppression();
    assert(!action_clicks&&switch_clicks==1&&hidden==1);
    begin_case(0,0,1,1);dispatch_suppression();
    assert(!action_clicks&&switch_clicks==1&&!hidden);
    for(unsigned flags=0;flags<=15;++flags){
        const unsigned expected=flags==15?0:15;
        assert((flags^autoexec_all_changes(flags))==expected);
        assert(autoexec_all_changes(flags|0x80)==autoexec_all_changes(flags));
    }
    puts("PASS: native grenade and suppressive-fire wheel priority, disabled buttons, both switch directions, no-action and stale-waypoint cases; all 16 go-code autoexecution states.");
    return 0;
}

// Exercise the real 1.16 state reader and dispatch function without a game.
#define R5K_QOL_UI
#include <assert.h>
#include <stdio.h>
#include "cursor_hotkeys.c"

unsigned qol_resolve_key(unsigned key,unsigned mods){(void)key;(void)mods;return 0;}
unsigned qol_current_modifiers(void){return 0;}
DK2ML_Status qol_collect_diagnostic_option(const DK2ML_Option *option){(void)option;return DK2ML_OK;}
int qol_capture_key(unsigned message,unsigned key){(void)message;(void)key;return 0;}
static bool mock_editor_active;
int qol_editor_active(void){return mock_editor_active;}

static unsigned char gui[0x100],manager[0x90],wheel[864],base_panel[8],modal_panel[8];
static unsigned char client[0x105840],waypoint[600],human[1200],vtable[16];
static uintptr_t gui_ptr,manager_ptr,client_ptr,captures[2],potential_ptr;
static unsigned char npc_template[0x380],npc_client_table[16],npc_server_table[16],npc_server[0x308],npc_actor[0x1540];
static uintptr_t npc_server_ptr;
static uint32_t wheel_target;
static unsigned event_seen,param_seen,events,changes,hides;
static bool replay;
static unsigned char simple_buttons[4][320],simple_events[4][80];
static uintptr_t simple_event_lists[4];
static unsigned simple_visible;
static int mock_children(void *item,void **out,int max){
    if(item!=wheel)return 0;
    assert(max>=4);
    for(unsigned i=0;i<4;i++)out[i]=simple_buttons[i];
    return 4;
}
static int64_t mock_state(void){return 1;}
static int mock_replay(void){return replay;}
static int mock_menu(void){return 0;}
static int mock_shown(void *item){
    if(item==wheel)return !wheel[128];
    for(unsigned i=0;i<4;i++)if(item==simple_buttons[i])return !!(simple_visible&(1u<<i));
    return 0;
}
static void mock_show(void *item,int show){assert(item==wheel&&!show);wheel[128]=1;++hides;}
static bool mock_event(void *gamegui,unsigned event,const void *parameters){
    assert(gamegui==gui&&parameters);
    const NativeWheelParams *p=parameters;
    event_seen=event;param_seen=(unsigned)p->iParam1;++events;
    assert(!p->iParam2);return true;
}
static void mock_change(void *wp,unsigned action,unsigned item,uint32_t target){
    assert(wp==waypoint&&!action&&!item&&!target);++changes;
}
static void ptr(void *p,size_t off,const void *value){memcpy((unsigned char*)p+off,&value,8);}
static void number(void *p,size_t off,uint32_t value){memcpy((unsigned char*)p+off,&value,4);}
static void reset(void){
    wheel[128]=0;human[0x333]=1;number(wheel,856,1);
    npc_plan_server_slot=npc_plan_server_type=0;
    number(human,0x10,2);number(human,0x32c,1);number(client,0x10583c,0);
    number(waypoint,496,0);number(waypoint,552,0);
    event_seen=param_seen=events=changes=hides=0;
    simple_visible=15;
    for(unsigned i=0;i<4;i++){
        simple_buttons[i][144]=1;
        number(simple_buttons[i],280,1);
        ptr(simple_buttons[i],272,&simple_event_lists[i]);
        simple_event_lists[i]=(uintptr_t)simple_events[i];
        number(simple_events[i],8,6);
        number(simple_events[i],40,i==3?89:81);
        number(simple_events[i],64,(const unsigned[]){8,1,9,0}[i]);
    }
}
// The buddy keeps the staging aim through the center-check without an
// additional action at the final waypoint.
static uint32_t door_action_field(const unsigned char *actions,unsigned slot,unsigned offset){
    uint32_t result;memcpy(&result,actions+slot*84+offset,4);return result;
}
static void test_door_without_wait_for_clear(void){
    float route[]={0,0.11f,0, 1,0.11f,2, 3,0.11f,4};
    memset(&position_request,0,sizeof position_request);
    memset(&position_buddy,0,sizeof position_buddy);
    number(position_request.look,84,21);
    number(position_request.look,168,6);
    number(position_buddy.look,0,6);
    number(position_buddy.look,48,42);
    const float target[]={5,0,6};memcpy(position_buddy.look+8,target,12);
    position_buddy.active=true;position_buddy.owner=42;
    position_buddy.staging_index=1;position_buddy.count=3;position_buddy.arrays[0]=route;
    assert(position_prepare_sync());
    assert(sizeof position_buddy.look/84==4);
    const uint32_t types[]={6,7,6},codes[]={0,4,0},indices[]={0,1,1};
    for(unsigned i=0;i<3;i++){
        assert(door_action_field(position_buddy.look,i,0)==types[i]);
        assert(door_action_field(position_buddy.look,i,56)==codes[i]);
        assert(door_action_field(position_buddy.look,i,72)==indices[i]);
        assert(door_action_field(position_buddy.look,i,48)==42);
    }
    assert(memcmp(position_buddy.look+168+8,target,12)==0);
    assert(memcmp(position_buddy.look+168+60,route+3,12)==0);
    position_buddy.native_action_count=2;
    position_buddy.staging_native_count=1;
    number(position_buddy.native_actions,0,20);
    number(position_buddy.native_actions+84,0,21);
    number(position_buddy.native_actions+84,72,2);
    unsigned char buddy_actions[5*84];
    assert(position_buddy_sync_actions(&position_buddy,buddy_actions)==5);
    assert(door_action_field(buddy_actions,0,0)==20);
    assert(door_action_field(buddy_actions,1,0)==6 && door_action_field(buddy_actions,1,72)==1);
    assert(door_action_field(buddy_actions,1,56)==0 && memcmp(buddy_actions+84+8,target,12)==0);
    assert(door_action_field(buddy_actions,2,0)==7 && door_action_field(buddy_actions,2,56)==4);
    assert(door_action_field(buddy_actions,3,0)==6 && door_action_field(buddy_actions,3,72)==1);
    assert(door_action_field(buddy_actions,4,0)==21 && door_action_field(buddy_actions,4,72)==2);
    unsigned char ordered[4*84];position_order_breacher_actions(ordered);
    assert(door_action_field(ordered,1,0)==6 && door_action_field(ordered,1,56)==4);
    assert(door_action_field(ordered,2,0)==21 && door_action_field(ordered,2,56)==0);
    assert(door_action_field(ordered,3,0)==6 && door_action_field(ordered,3,56)==0);
    position_buddy.active=false;
    assert(!position_prepare_sync());
    position_order_breacher_actions(ordered);
    assert(door_action_field(ordered,1,56)==0 && door_action_field(ordered,2,0)==21);
    memset(&position_request,0,sizeof position_request);
    memset(&position_buddy,0,sizeof position_buddy);
    puts("PASS: O retains staging aim and D, then opens and center-checks without a duplicate final buddy aim.");
}
// Exercise the real relocation anchor selector with the captured server
// path and marker. The stale origin must not be used, and marker Y is not
// a movement coordinate. Reject unrelated/out-of-range path points.
static void test_door_sync_open_anchor(void){
    unsigned char actor[0x190]={0},open[0x190]={0};
    float route[]={-.3761f,0,3.2478f, -.6401f,0,3.0498f, -.9401f,0,3.0498f};
    const float marker[]={-.6400f,.11f,3.0503f};
    float actual[3]={0};
    ptr(actor,0x178,route);number(actor,0x180,3);
    memcpy(open+0x178,marker,12);
    assert(door_sync_open_anchor((uintptr_t)actor,(uintptr_t)open,1,actual));
    assert(!memcmp(actual,route+3,12));
    assert(!door_sync_open_anchor((uintptr_t)actor,(uintptr_t)open,0,actual));
    assert(!door_sync_open_anchor((uintptr_t)actor,(uintptr_t)open,2,actual));
    assert(!door_sync_open_anchor((uintptr_t)actor,(uintptr_t)open,3,actual));
    assert(!door_sync_open_anchor((uintptr_t)actor,(uintptr_t)open,-1,actual));
    puts("PASS: completion sync uses the verified opening route point, not the old body or elevated marker.");
}
static void test_door_sync_handoff_window(void){
    DoorSyncPlan plan={0};
    assert(!door_sync_hold_window(&plan,1960,false));
    assert(door_sync_hold_window(&plan,1969,true));
    assert(door_sync_hold_window(&plan,1985,false));
    assert(door_sync_hold_window(&plan,2088,false));
    assert(!door_sync_hold_window(&plan,2089,true));
    assert(!door_sync_hold_window(&plan,2090,true));
    const uintptr_t returns[]={0x2e4147,0x2e4196,0x2e41be,0x2e42a6,0x2fadef,0x2e1fe6,0x2f8bc9};
    unsigned char calls[][5]={
      {0xe8,0x09,0x6b,0x00,0x00},
      {0xe8,0xba,0x6a,0x00,0x00},
      {0xe8,0x92,0x6a,0x00,0x00},
      {0xe8,0xaa,0x69,0x00,0x00},
      {0xe8,0x61,0xfe,0xfe,0xff},
      {0xe8,0x3a,0x2f,0x00,0x00},
      {0xe8,0xc7,0xaf,0xf2,0xff}};
    uintptr_t saved_image=image;
    for(unsigned i=0;i<7;i++){
        uintptr_t target=i<5?0x2eac50:i==5?0x2e4f20:0x223b90;
        image=(uintptr_t)calls[i]+5-returns[i];
        assert(door_sync_hold_caller(returns[i])==(i<5));
        assert(!door_sync_hold_caller(returns[i]+1));
        assert(door_sync_call_matches(returns[i],target));
        calls[i][1]^=1;
        assert(!door_sync_call_matches(returns[i],target));
        calls[i][1]^=1;calls[i][0]=0xe9;
        assert(!door_sync_call_matches(returns[i],target));
    }
    assert(!door_sync_hold_caller(0x2a82f5));
    assert(!door_sync_hold_caller(0x2be758));
    image=saved_image;
    puts("PASS: 116 door standing callers and direct call targets, including wrong profile and changed bytes.");
    puts("PASS: native handoff hold is bounded and limited to verified movement/collision callers.");
}
static void test_door_sync_solo_pie(void){
    DoorSyncPlan plan={.owner=42,.target={5,6},.opening_index=9};
    unsigned char pie[0x190]={0};
    const float target[]={5,0,6};
    memcpy(pie+0x144,target,sizeof target);
    number(pie,0x13c,6);number(pie,0x16c,42);number(pie,0x184,9);
    assert(door_sync_solo_pie(&plan,(uintptr_t)pie));
    number(pie,0x174,4);
    assert(!door_sync_solo_pie(&plan,(uintptr_t)pie));
    number(pie,0x174,0);number(pie,0x184,8);
    assert(!door_sync_solo_pie(&plan,(uintptr_t)pie));
    number(pie,0x184,9);number(pie,0x16c,43);
    assert(!door_sync_solo_pie(&plan,(uintptr_t)pie));
    number(pie,0x16c,42);plan.target[0]=4;
    assert(!door_sync_solo_pie(&plan,(uintptr_t)pie));
    puts("PASS: solo O handoff requires the matching ungated retreat pie.");
}
static unsigned char interaction_actor[0xe50],interaction_target_entity[0x30],interaction_table[16],interaction_input[0x140],interaction_ghost[600];
static uintptr_t fixture_preview,fixture_input;
static bool fixture_control;
static unsigned fixture_action,fixture_equipment,fixture_creates,fixture_deletes,fixture_builds,fixture_clicks;
static void fixture_click(void){++fixture_clicks;}
static float fixture_anchor[3]={4,0,6};
static int fixture_index=1;
static bool fixture_can_control(const void *wp){
    assert(wp==waypoint||wp==interaction_ghost);return fixture_control;
}
static void fixture_default(const void *actor,const void *target,const float *anchor,
    uint32_t *action,uint32_t *equipment,float *direction,float *position,bool *flag){
    assert(actor==interaction_actor&&target==interaction_target_entity&&anchor[0]==4&&anchor[2]==6);
    (void)direction;(void)position;(void)flag;
    *action=fixture_action;*equipment=fixture_equipment;
}
static void fixture_fill_preview(unsigned action,unsigned equipment,int index){
    ptr(interaction_ghost,0,vtable);ptr(interaction_ghost,0x1d0,interaction_ghost);
    number(interaction_ghost,0x1f0,action);number(interaction_ghost,0x1f4,3);
    number(interaction_ghost,0x21c,equipment);number(interaction_ghost,0x220,2);
    memcpy(interaction_ghost+0x22c,fixture_anchor,12);number(interaction_ghost,0x238,(uint32_t)index);
}
static bool fixture_build(void *input,const void *entity,float *anchor,int index){
    assert(input==interaction_input&&entity==interaction_actor);
    assert(anchor[0]==4&&anchor[2]==6&&index==fixture_index);
    ++fixture_builds;fixture_fill_preview(fixture_action,fixture_equipment,index);return true;
}
static void fixture_create(void *wp){
    assert(wp==interaction_ghost&&fixture_preview==(uintptr_t)wp);
    uint32_t equipment=0;memcpy(&equipment,interaction_ghost+0x21c,4);
    assert(equipment==fixture_equipment);++fixture_creates;
}
static uint32_t fixture_hostage_query(void *actor,bool filtered,const float *anchor,
    uint32_t *action,uint32_t *inventory,float *vectors,float *direction){
    assert(actor==interaction_actor&&!filtered&&anchor[0]==4&&anchor[2]==6);
    *action=33;*inventory=fixture_equipment;
    vectors[0]=7;direction[0]=1;
    return 3;
}
static void fixture_delete(void *wp){assert(wp==waypoint);++fixture_deletes;}
static uintptr_t fixture_hover(void){return (uintptr_t)interaction_actor;}
static void test_default_interaction(void){
    uintptr_t saved_hover=hovered_human_fn;
    void (*saved_click)(void)=play_gui_click;play_gui_click=fixture_click;
    fixture_clicks=0;
    interaction_build=fixture_build;interaction_create=fixture_create;interaction_delete=fixture_delete;
    interaction_default=fixture_default;interaction_can_control=fixture_can_control;
    fixture_input=(uintptr_t)interaction_input;interaction_input_slot=(uintptr_t)&fixture_input;
    fixture_preview=(uintptr_t)interaction_ghost;interaction_preview_slot=(uintptr_t)&fixture_preview;
    interaction_hover_origin=(uintptr_t)fixture_anchor;interaction_hover_index=(uintptr_t)&fixture_index;
    hovered_human_fn=(uintptr_t)fixture_hover;
    human_type=2;fixture_control=true;fixture_action=28;fixture_equipment=16;
    ptr(client,0x28,base_panel);ptr(client,744+16,interaction_actor);ptr(client,744+24,interaction_target_entity);
    ptr(interaction_actor,0,interaction_table);ptr(interaction_table,8,(void*)human_type);
    number(interaction_actor,0x10,2);number(interaction_actor,0x32c,9);interaction_actor[0x333]=1;
    const float hp=100;memcpy(interaction_actor+0x28,&hp,4);
    number(interaction_actor,0xda4,0);number(interaction_actor,0xdc8,3);
    memcpy(interaction_actor+108,fixture_anchor,12);number(interaction_target_entity,0x10,3);
    number(client,0x10583c,0);number(interaction_input,0xc,2);
    InteractionHover hover={0};assert(interaction_read_hover(&hover));
    fixture_fill_preview(28,16,1);
    unsigned char payload[84];memcpy(payload,interaction_ghost+0x1f0,84);
    interaction_apply(&hover,false);assert(fixture_creates==1&&!fixture_builds);
    assert(!memcmp(payload,interaction_ghost+0x1f0,84));
    // Stale or unlinked preview is rebuilt at the current snapped point.
    number(interaction_ghost,0x238,2);
    interaction_apply(&hover,false);assert(fixture_creates==2&&fixture_builds==1);
    // No target, no action and failed native ownership must never submit.
    number(interaction_ghost,0x1f4,0);
    interaction_apply(&hover,false);assert(fixture_creates==2);
    fixture_fill_preview(0,16,1);interaction_apply(&hover,false);assert(fixture_creates==2);
    fixture_fill_preview(28,16,1);fixture_control=false;
    interaction_apply(&hover,false);assert(fixture_creates==2);fixture_control=true;
    fixture_index=3;interaction_apply(&hover,false);assert(fixture_creates==2);
    fixture_index=1;number(interaction_actor,0xd84,2);
    assert(!interaction_read_hover(&hover));interaction_apply(&hover,false);assert(fixture_creates==2);
    number(interaction_actor,0xd84,0);number(interaction_input,0x130,1);
    assert(!interaction_read_hover(&hover));number(interaction_input,0x130,0);
    number(interaction_actor,0x32c,8);assert(!interaction_read_hover(&hover));number(interaction_actor,0x32c,9);
    assert(interaction_read_hover(&hover));
    // Body anchor is index zero even without a drawn path.
    fixture_index=0;number(interaction_actor,0xdc8,0);
    interaction_apply(&hover,true);assert(fixture_creates==3&&fixture_builds==2);
    // An empty idle body preview can still offer Free Hostage through the wheel lookup.
    uintptr_t list[4]={0},node[4]={0};
    list[1]=(uintptr_t)list;
    interaction_waypoint_list=(uintptr_t)list;
    interaction_query=fixture_hostage_query;
    fixture_fill_preview(0,0,0);number(interaction_ghost,0x1f4,0);
    memcpy(payload,interaction_ghost+0x1f0,sizeof payload);
    interaction_apply(&hover,true);assert(fixture_creates==4);
    assert(!memcmp(payload,interaction_ghost+0x1f0,sizeof payload));
    list[1]=(uintptr_t)node;node[1]=(uintptr_t)list;node[3]=(uintptr_t)waypoint;
    number(waypoint,0x1f0,33);number(waypoint,0x1f4,3);number(waypoint,0x220,2);
    interaction_apply(&hover,true);assert(fixture_creates==4);
    interaction_query=NULL;interaction_waypoint_list=0;
    fixture_index=1;number(interaction_actor,0xdc8,3);
    // A committed waypoint is resolved before the ghost. Exact native tuple
    // toggles off; a go-code is retained by the existing native action update.
    ptr(waypoint,0,vtable);ptr(waypoint,0x1d0,waypoint);number(waypoint,0x10,1);
    number(waypoint,0x1f0,28);number(waypoint,0x1f4,3);number(waypoint,0x21c,16);
    number(waypoint,0x220,2);number(waypoint,0x228,0);number(waypoint,0x238,1);
    memcpy(waypoint+0x22c,fixture_anchor,12);number(interaction_input,0xc,1);
    assert(interaction_read_hover(&hover));events=changes=hides=0;
    interaction_apply(&hover,false);assert(fixture_deletes==1&&!changes&&!events&&fixture_creates==4);
    number(waypoint,0x228,2);
    interaction_apply(&hover,false);assert(fixture_deletes==1&&changes==1&&!events&&fixture_creates==4);
    uint32_t code=0;memcpy(&code,waypoint+0x228,4);assert(code==2);
    number(waypoint,0x21c,0);interaction_apply(&hover,false);assert(changes==1&&fixture_creates==4);
    number(waypoint,0x21c,16);number(waypoint,0x1f0,27);
    interaction_apply(&hover,false);assert(changes==1&&fixture_creates==4);
    number(waypoint,0x1f0,28);number(waypoint,0x1f4,0);
    interaction_apply(&hover,false);assert(changes==1&&fixture_creates==4);
    number(waypoint,0x1f4,3);number(waypoint,0x220,4);
    interaction_apply(&hover,false);assert(changes==1&&fixture_creates==4);
    number(waypoint,0x220,2);fixture_control=false;
    interaction_apply(&hover,false);assert(changes==1&&fixture_creates==4);
    // A request cannot survive changing hover identity or a cancellation.
    InteractionHover changed=hover;changed.raw_id=2;
    assert(!interaction_same_hover(&hover,&changed));
    interaction_pending.hover=hover;cancel_interaction();assert(!interaction_pending.hover.input);
    assert(fixture_clicks==fixture_creates+fixture_deletes+changes&&fixture_clicks==6);
    // An actionable native path preview wins when its hover overlaps the body.
    number(interaction_input,0xc,2);fixture_control=true;fixture_index=1;
    assert(interaction_read_hover(&hover));
    fixture_fill_preview(28,16,1);
    memcpy(payload,interaction_ghost+0x1f0,sizeof payload);
    interaction_apply(&hover,true);
    assert(fixture_creates==5&&fixture_builds==2);
    assert(!memcmp(payload,interaction_ghost+0x1f0,sizeof payload));
    // A current body preview stays valid when the path index does not match.
    fixture_fill_preview(28,16,0);
    interaction_apply(&hover,true);
    assert(fixture_creates==6&&fixture_builds==2);
    assert(fixture_clicks==8);
    play_gui_click=saved_click;
    hovered_human_fn=saved_hover;interaction_build=NULL;interaction_create=NULL;interaction_delete=NULL;
    interaction_default=NULL;interaction_can_control=NULL;
    puts("PASS: native idle interaction submits the untouched preview, validates main-path/body anchors and toggles only exact committed defaults with go-code retention.");
}

static unsigned mock_version_115(void){return 116;}
static void test_pie_capture_115(void){
    static const DK2ML_API loader={.GetGameVersion=mock_version_115};
    static const unsigned char initial[]={0xb9,0x03,0x00,0x00,0x00,0xe8,0x9c,0x0e,0x11,0x00};
    static const unsigned char compare[]={0x3b,0xd6,0x74,0x0e};
    static const unsigned char capture[]={0xba,0x05,0x00,0x00,0x00,0xeb,0x50,0xb9,0x03,0x00,0x00,0x00,0xe8,0x30,0xfe,0x10,0x00,0x84,0xc0,0x74,0x07,0xba,0x06,0x00,0x00,0x00,0xeb,0x3b,0x41,0xf6,0xc3,0x01,0x74,0x47};
    unsigned char *mem=VirtualAlloc(NULL,0x149000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    assert(mem);
    uintptr_t old_image=image;
    const DK2ML_API *old_api=api;
    image=(uintptr_t)mem;api=&loader;
    memcpy(mem+0x1479ca,initial,sizeof initial);
    memcpy(mem+0x148af6,compare,sizeof compare);
    memcpy(mem+0x148a9f,capture,sizeof capture);
    assert(pie_capture_matches());
    mem[0x148af6]^=1;assert(!pie_capture_matches());mem[0x148af6]^=1;
    mem[0x1479ca]^=1;assert(!pie_capture_matches());mem[0x1479ca]^=1;
    mem[0x148a9f]^=1;assert(!pie_capture_matches());mem[0x148a9f]^=1;
    assert(pie_capture_matches());
    pie_install_frame(NULL,NULL);
    assert(pie_patch_ready);
    assert(pie_capture_change==image+0x148af6&&pie_capture_cycle==image+0x148ac1&&pie_capture_look_update==image+0x148b08);
    assert(mem[0x148a9f]==0xff&&mem[0x148aa0]==0x25&&mem[0x148aa6]==0xff&&mem[0x148aa7]==0x25);
    pie_patch_ready=false;
    image=old_image;api=old_api;
    assert(VirtualFree(mem,0,MEM_RELEASE));
    puts("PASS: 116 pie capture native instruction guards and bridge destinations.");
}

static void test_door_selected_side_fallback(void) {
 DoorGeometry door={.along={1,0},.normal={0,1},.half=.5f,.face=1,.side=1};
 DoorGround start={2,1};
 DoorCandidate jamb,edge,middle;
 assert(door_local_candidate(&door,(DoorGround){.75f,.5f},start,&jamb));
 assert(door_local_candidate(&door,(DoorGround){.375f,.5f},start,&edge));
 assert(door_local_candidate(&door,(DoorGround){0,.5f},start,&middle));
 assert(door_candidate_order(&jamb,&edge)<0);
 assert(door_candidate_order(&edge,&middle)<0);
 assert(!door_local_candidate(&door,(DoorGround){-.375f,.5f},start,&edge));
 door.side=-1;
 assert(door_local_candidate(&door,(DoorGround){-.375f,.5f},start,&edge));
 assert(!door_local_candidate(&door,(DoorGround){.375f,.5f},start,&edge));
}

static bool sight_test_blocked(void *finder,DoorGround from,DoorGround to,unsigned mask) {
    (void)finder;(void)to;(void)mask;
    return from.x==0||from.x==2;
}

static bool sight_test_door_cell(void *finder,DoorGround from,DoorGround to,unsigned mask) {
    (void)finder;(void)mask;
    // The original endpoint cell is blocked. On the second lane there is
    // also an obstruction along the ray to the fallback endpoint.
    return to.z==.25f || (from.x==1 && to.z==.5f);
}

static void test_door_approach_look(void) {
    DoorLineBlockedFn original=door_line_blocked;
    door_line_blocked=sight_test_blocked;
    const DoorGeometry doorway={.normal={0,1}};
    const float points[]={0,0,1, 1,0,1, 2,0,1, 3,0,1, 4,0,1};
    assert(door_first_sight_waypoint(NULL,&doorway,points,0)==-1);
    assert(door_first_sight_waypoint(NULL,&doorway,points,2)==1);
    assert(door_first_sight_waypoint(NULL,&doorway,points,4)==1);
    door_line_blocked=sight_test_door_cell;
    assert(door_first_sight_waypoint(NULL,&doorway,points,0)==0);
    assert(door_first_sight_waypoint(NULL,&doorway,points+3,0)==-1);
    const DoorGeometry closed_door={.normal={0,1},.face=1};
    assert(position_buddy_has_sight(NULL,(DoorGround){0,1},(DoorGround){.3f,1},&closed_door,.30f));
    assert(!position_buddy_has_sight(NULL,(DoorGround){1,1},(DoorGround){.3f,1},&closed_door,.30f));
    assert(!position_buddy_has_sight(NULL,(DoorGround){0,1},(DoorGround){0,.8f},&closed_door,.30f));
    const float close_point[]={0,0,.4f};
    assert(door_first_sight_waypoint(NULL,&doorway,close_point,0)==-1);
    door_line_blocked=original;
    PositionPlan plan={.native_action_count=2,.has_approach_look=true};
    number(plan.native_actions,0,20);
    number(plan.native_actions,72,2);
    number(plan.native_actions+84,0,21);
    number(plan.native_actions+84,72,4);
    number(plan.approach_look,0,6);
    number(plan.approach_look,72,3);
    unsigned char actions[3*84];
    assert(position_approach_actions(&plan,actions,2)==3);
    assert(door_action_field(actions,0,0)==20);
    assert(door_action_field(actions,1,0)==6 && door_action_field(actions,1,72)==3);
    assert(door_action_field(actions,2,0)==21);
}

// Paired Open has ended, but the sync barrier still precedes pie 320.
static void test_door_retreat_trace(void) {
    unsigned char actor[0x1540]={0}, barrier[0x190]={0}, pie[0x190]={0};
    unsigned char server[16]={0}, local_client[0x30]={0}, brain[0x60]={0}, target[0x30]={0};
    uintptr_t actions[]={(uintptr_t)barrier,(uintptr_t)pie};
    uintptr_t server_ptr=(uintptr_t)server, local_ptr=(uintptr_t)local_client;
    uintptr_t old_image=image, old_slot=door_client_slot;
    image=(uintptr_t)&server_ptr-0x1110df8;
    door_client_slot=(uintptr_t)&local_ptr;
    ptr(local_client,0x28,server);
    number(server,8,3234);
    number(actor,16,315);
    number(actor,0x200,318);
    ptr(actor,0x1530,actions);
    number(actor,0x1538,2);
    door_triggered_offset=0x18c; // Synthetic field for this fixture.
    barrier[door_triggered_offset]=1;
    number(barrier,16,326);
    number(barrier,0x13c,18);
    number(pie,16,320);
    number(pie,0x13c,6);
    number(pie,0x184,50);
    const float point[]={-.276f,0,4.880f};
    memcpy(pie+0x144,point,12);
    DoorSyncPlan plan={.owner=315,.door=92,.opening_id=319,.barrier_id=326};
    door_trace_ready=true;
    door_trace_begin(0,&plan,(uintptr_t)actor,server_ptr,server_ptr,3234);
    DoorTrace *trace=&door_traces[0];
    assert(!door_trace_enabled());
    door_trace_sample((uintptr_t)actor,"off",NULL,true);
    assert(!trace->records);
    atomic_store(&door_retreat_logging,true);
    door_trace_sample((uintptr_t)actor,"hold-start",NULL,true);
    assert(trace->records==1 && trace->previous.queue[0].type==18);
    assert(trace->previous.queue[0].triggered && !trace->previous.queue[1].triggered);
    assert(trace->previous.pie==320 && trace->previous.pie_point[2]==point[2]);
    assert(trace->previous.lock==318 && !trace->previous.target);
    number(server,8,3354);
    door_trace_sample((uintptr_t)actor,"timeout",NULL,true);
    ptr(actor,0x14c0,brain);
    number(brain,0x10,2);
    ptr(brain,0x58,target);
    number(target,16,123);
    number(actor,0x200,320);
    ptr(actor,0x1530,actions+1);
    number(actor,0x1538,1);
    DK2ML_Regs regs={.rcx=(uintptr_t)actor};
    door_trace_before(&regs,"orientation-before",false);
    regs.rcx=0;
    const float away=-1.0f;
    memcpy(actor+0x24c,&away,4);
    door_trace_orientation_post(&regs,NULL);
    assert(trace->records==4 && trace->previous.goal[0]==away);
    assert(trace->previous.target==123 && trace->previous.lock==320);
    assert(trace->previous.queue[0].id==320 && trace->previous.queue[0].index==50);
    number(server,8,5735);
    door_trace_sample((uintptr_t)actor,"expired",NULL,true);
    assert(!trace->human && trace->records==4);
    door_retreat_option=false;
    door_retreat_logging_changed(NULL,NULL);
    assert(!door_trace_enabled() && !trace->records);
    door_trace_ready=false;
    image=old_image;
    door_client_slot=old_slot;
}

static unsigned diagnostic_messages;
static void mock_log(const char *format, ...) { if (strncmp(format,"X-DIAG",6)==0) ++diagnostic_messages; }

static wchar_t fixture_config_dir[MAX_PATH];
static const wchar_t *mock_config_dir(void){return fixture_config_dir;}
static void *mock_setting_symbol(const char *name){(void)name;return (void*)(uintptr_t)1;}
static DK2ML_Status mock_setting_option(const DK2ML_Option *option){
    if(option->type==DK2ML_OPTION_BOOL){
        assert(strcmp(option->label,QOL_HOTKEY_MUTE_LABEL)==0);
        assert(option->value==&qol_hotkeys_disabled);
    }
    return DK2ML_OK;
}
static DK2ML_Status mock_setting_interface(const char *name,uint32_t version,const void *table){
    (void)version;(void)table;
    assert(strcmp(name,"Rake5000.Settings.CursorHotkeys")==0);
    return DK2ML_OK;
}
static void test_hotkey_mute_migration(void){
    static const DK2ML_API loader={.GetConfigDir=mock_config_dir,.ResolveSymbol=mock_setting_symbol,
        .AddOption=mock_setting_option,.PublishInterface=mock_setting_interface};
    wchar_t temp[MAX_PATH],unique[MAX_PATH],ini[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,temp)&&GetTempFileNameW(temp,L"qol",0,unique));
    assert(DeleteFileW(unique)&&CreateDirectoryW(unique,NULL));
    assert(swprintf(fixture_config_dir,MAX_PATH,L"%ls\\",unique)>0);
    assert(swprintf(ini,MAX_PATH,L"%lssettings.ini",fixture_config_dir)>0);
    assert(!configure(&loader,QOL_HOTKEY_MUTE_LABEL,"",&qol_hotkeys_disabled));
    assert(!qol_hotkeys_disabled);
    for(unsigned legacy=0;legacy<2;legacy++){
        assert(WritePrivateProfileStringW(L"Plugin",L"Enabled",legacy?L"1":L"0",ini));
        assert(WritePrivateProfileStringW(L"Plugin",L"DisableAllHotkeys",NULL,ini));
        assert(!configure(&loader,QOL_HOTKEY_MUTE_LABEL,"",&qol_hotkeys_disabled));
        assert(qol_hotkeys_disabled==!legacy);
        assert(GetPrivateProfileIntW(L"Plugin",L"DisableAllHotkeys",2,ini)==!legacy);
        qol_hotkeys_disabled=legacy!=0;
        settings_changed(NULL,NULL);
        assert(!configure(&loader,QOL_HOTKEY_MUTE_LABEL,"",&qol_hotkeys_disabled));
        assert(qol_hotkeys_disabled==(legacy!=0));
    }
    assert(DeleteFileW(ini)&&RemoveDirectoryW(unique));
    settings_path[0]=0;
    qol_hotkeys_disabled=false;
}

int main(void){
    test_hotkey_mute_migration();
    test_door_approach_look();
    const DoorGeometry staging_door={.center={0,0}};
    DoorGround shoulder;
    assert(position_buddy_outer_shoulder(&staging_door,(DoorGround){1,.5f},(DoorGround){0,1},&shoulder));
    assert(shoulder.x<0&&shoulder.z>0);
    assert(position_buddy_outer_shoulder(&staging_door,(DoorGround){1,-.5f},(DoorGround){0,-1},&shoulder));
    assert(shoulder.x<0&&shoulder.z<0);
    float approach[]={.31f,0,-.4f, .31f,0,.4f};
    PositionPlan buddy_approach={.count=2,.arrays={approach}};
    assert(position_buddy_final_approach(&buddy_approach,(DoorGround){0,0},.30f));
    approach[0]=.27f;
    assert(!position_buddy_final_approach(&buddy_approach,(DoorGround){0,0},.30f));
    const DoorGround charge_stage={0,0};
    // The buddy starts inside the standing gap and passes close on the way out.
    float hall_approach[]={.31f,0,-.17f, .31f,0,.39f};
    buddy_approach.arrays[0]=hall_approach;
    assert(position_buddy_gap(charge_stage,(DoorGround){.31f,.39f},.40f));
    assert(position_buddy_final_approach(&buddy_approach,charge_stage,.30f));
    assert(position_buddy_final_approach(&buddy_approach,charge_stage,-1.0f));
    assert(position_buddy_final_approach(&buddy_approach,charge_stage,0));
    assert(!position_buddy_final_approach(&buddy_approach,charge_stage,.35f));
    assert(!position_buddy_final_approach(&buddy_approach,charge_stage,.40f));
    float fallback_end[]={1,0,2};
    position_request.count=1;
    position_request.arrays[0]=fallback_end;
    const DoorActionChoice fallback={.type=30,.inventory=7,.native_default=true};
    const DoorQueryResult native={.action=30,.inventory=7,.direction={0,0,-1}};
    assert(position_prepare_door_action(42,10,(float[2]){2,2},fallback,&native));
    assert(door_action_field(position_request.look,1,0)==30);
    assert(door_action_field(position_request.look,1,44)==7);
    assert(memcmp(position_request.look+84+8,native.direction,12)==0);
    memset(&position_request,0,sizeof position_request);
    test_door_selected_side_fallback();
    PositionPlan routed={.count=20};
    unsigned char generated[2*DOOR_ACTION_SIZE]={0};
    number(generated,0,20);
    number(generated,4,13);
    number(generated,72,5);
    number(generated+DOOR_ACTION_SIZE,0,20);
    number(generated+DOOR_ACTION_SIZE,4,25);
    number(generated+DOOR_ACTION_SIZE,72,19);
    assert(position_record_native_actions(&routed,0,generated,2));
    assert(!position_native_handles_door(&routed,28,(DoorActionChoice){0}));
    assert(position_native_handles_door(&routed,25,(DoorActionChoice){0}));
    assert(position_record_native_actions(&routed,9,generated,0));
    assert(routed.native_action_count==1);
    assert(!position_native_handles_door(&routed,25,(DoorActionChoice){0}));
    const DoorGeometry retreat_door={.normal={0,1},.face=1};
    const float retreat_route[]={0,0,.2f, .3f,0,.3f, .5f,0,.25f};
    const float crossing_route[]={0,0,.2f, .3f,0,-.01f, .5f,0,.25f};
    assert(door_retreat_outside(&retreat_door,retreat_route,3));
    assert(!door_retreat_outside(&retreat_door,crossing_route,3));
    float paired_route[]={0,0,.4f, 0,0,.6f, -.3f,0,.6f};
    PositionPlan opener={.geometry=retreat_door,.count=3,.staging_index=1,.arrays={paired_route}};
    assert(position_buddy_gap((DoorGround){0,.6f},(DoorGround){.3f,.8f},.225f));
    assert(!position_buddy_gap((DoorGround){0,.6f},(DoorGround){.1f,.65f},.225f));
    assert(position_buddy_off_route(&opener,(DoorGround){.3f,.8f},.225f));
    assert(!position_buddy_off_route(&opener,(DoorGround){-.35f,.65f},.225f));
    test_door_sync_solo_pie();
    test_door_sync_handoff_window();
    test_door_without_wait_for_clear();
    test_door_sync_open_anchor();
    static const DK2ML_API loader={.GetGameState=mock_state,.IsReplaying=mock_replay,
        .IsGameMenuOpen=mock_menu,.GuiShow=mock_show,.GuiIsShown=mock_shown,.GuiChildren=mock_children,.Log=mock_log};
    api=&loader;running_state=1;
    test_door_retreat_trace();
    gui_ptr=(uintptr_t)gui;manager_ptr=(uintptr_t)manager;client_ptr=(uintptr_t)client;
    global_gui=(uintptr_t)&gui_ptr;global_manager=(uintptr_t)&manager_ptr;
    global_client=(uintptr_t)&client_ptr;
    wheel_offset=8;hidden_offset=128;list_offset=120;count_offset=128;
    wheel_id_offset=856;entity_pool_offset=744;action_offset=496;
    go_code_offset=552;owner_offset=544;waypoint_type=1;
    waypoint_event=mock_event;change_waypoint_action=mock_change;
    go_code_unchecked=86;delete_waypoint=82;
    // Fixture enum values; production resolves each named event from the exact PDB.
    xml_free_events=(NativeWheelEvents){81,89,85,83,82,9};
    ptr(gui,8,wheel);ptr(gui,0xf8,base_panel);ptr(manager,120,captures);
    ptr(client,744+8,waypoint);ptr(client,744+16,human);
    ptr(waypoint,0,vtable);ptr(vtable,8,(void*)1);number(waypoint,544,2);
    number(human,0x10,2);number(human,0x32c,1);
    {
        reset();
        state s={0};
        number(manager,128,0);assert(get_state(&s)&&s.wheel_open&&!s.other_panel);
        captures[0]=(uintptr_t)base_panel;number(manager,128,1);
        assert(get_state(&s)&&!s.other_panel);
        captures[0]=(uintptr_t)wheel;assert(get_state(&s)&&!s.other_panel);
        captures[1]=(uintptr_t)modal_panel;number(manager,128,2);
        assert(get_state(&s)&&s.other_panel);
        number(manager,128,100);assert(!get_state(&s));
        number(manager,128,0);
        replay=true;memset(&s,0,sizeof s);assert(get_state(&s)&&!s.playing);replay=false;
        mock_editor_active=true;
        memset(&s,0,sizeof s);assert(get_state(&s)&&!s.playing);
        pending=1;queued_key='G';autoexec_requests=1;
        atomic_store(&native_button_request,'R');atomic_store(&clear_body_id,2);
        atomic_store(&clear_all_requested,true);position_request.active=true;
        interaction_pending.hover.input=1;
        button_input_post(NULL,NULL);
        assert(!pending&&!queued_key&&!autoexec_requests&&!atomic_load(&native_button_request));
        assert(!atomic_load(&clear_body_id)&&!atomic_load(&clear_all_requested));
        assert(!position_request.active&&!interaction_pending.hover.input);
        mock_editor_active=false;
        memset(&s,0,sizeof s);assert(get_state(&s)&&s.playing);
        const unsigned keys[]={'G','R','T','V','C','J','1','2','3','4'};
        const unsigned expected[]={81,81,89,85,83,82,85,85,85,85};
        const unsigned params[]={8,1,0,5,0,0,1,2,3,4};
        for(unsigned i=0;i<sizeof keys/sizeof keys[0];++i){
            reset();dispatch_xml_free_wheel(keys[i]);
            assert(events==1&&event_seen==expected[i]&&param_seen==params[i]&&hides==1);
        }
        // Fixture value 9 is illustrative; production uses the named PDB enum.
        reset();dispatch_xml_free_wheel(BIND_CROUCH);
        assert(events==1&&event_seen==81&&param_seen==xml_free_events.crouch_action&&hides==1);
        reset();number(waypoint,496,xml_free_events.crouch_action);dispatch_xml_free_wheel(BIND_CROUCH);
        assert(events==1&&event_seen==82&&hides==1);
        reset();number(waypoint,496,xml_free_events.crouch_action);number(waypoint,552,2);dispatch_xml_free_wheel(BIND_CROUCH);
        assert(!events&&changes==1&&hides==1);
        // A visible but disabled button, or an absent button, cannot add an action.
        reset();simple_visible&=~(1u<<2);dispatch_xml_free_wheel(BIND_CROUCH);
        assert(!events&&!changes&&!hides);
        reset();simple_buttons[1][144]=0;dispatch_xml_free_wheel('R');
        assert(!events&&!changes&&!hides);
        reset();simple_visible&=~1u;dispatch_xml_free_wheel('G');
        assert(!events&&!changes&&!hides);
        // Rejects close only the original synthetic wheel, not manual/new wheels.
        reset();pending=2;dispatch_key='R';simple_buttons[1][144]=0;
        dispatch_xml_free_wheel('R');assert(!events&&!hides);
        dismiss_temporary_hotkey_wheel('R',(uintptr_t)wheel,2);assert(!hides);
        dismiss_temporary_hotkey_wheel('G',(uintptr_t)wheel,1);assert(!hides);
        dismiss_temporary_hotkey_wheel('R',(uintptr_t)wheel,1);assert(hides==1);
        reset();pending=0;dismiss_temporary_hotkey_wheel('R',(uintptr_t)wheel,1);assert(!hides);
        reset();number(human,0x32c,8);dispatch_xml_free_wheel(BIND_CROUCH);
        assert(!events&&!changes&&!hides);
        reset();number(human,0x10,3);dispatch_xml_free_wheel(BIND_CROUCH);
        assert(!events&&!changes&&!hides);
        reset();xml_free_events.crouch_action=0;dispatch_xml_free_wheel(BIND_CROUCH);
        assert(!events&&!changes&&!hides);xml_free_events.crouch_action=9;
        reset();number(waypoint,552,1);dispatch_xml_free_wheel('1');
        assert(events==1&&event_seen==86&&!param_seen&&hides==1);
        reset();number(waypoint,496,8);dispatch_xml_free_wheel('G');
        assert(events==1&&event_seen==82&&hides==1);
        reset();number(waypoint,496,8);number(waypoint,552,2);dispatch_xml_free_wheel('G');
        assert(!events&&changes==1&&hides==1);
        // NPC Control ORs the local bit into existing owner masks. Test the
        // actual production dispatch, not just the ownership helper.
        const unsigned masks[]={9,15};
        const unsigned shared_keys[]={'G','V','1','2','3','4'};
        const unsigned shared_params[]={8,5,1,2,3,4};
        for(unsigned m=0;m<sizeof masks/sizeof masks[0];++m){
            for(unsigned k=0;k<sizeof shared_keys/sizeof shared_keys[0];++k){
                reset();number(human,0x32c,masks[m]);
                dispatch_xml_free_wheel(shared_keys[k]);
                assert(events==1&&event_seen==(k?85u:81u)&&param_seen==shared_params[k]&&hides==1);
            }
            reset();number(human,0x32c,masks[m]);number(waypoint,496,8);
            dispatch_xml_free_wheel('G');assert(events==1&&event_seen==82&&hides==1);
            reset();number(human,0x32c,masks[m]);number(waypoint,496,8);number(waypoint,552,2);
            dispatch_xml_free_wheel('G');assert(!events&&changes==1&&hides==1);
            for(unsigned code=1;code<=4;++code){
                reset();number(human,0x32c,masks[m]);number(waypoint,552,code);
                dispatch_xml_free_wheel('0'+code);assert(events==1&&event_seen==86&&hides==1);
                reset();number(human,0x32c,masks[m]);number(waypoint,552,code==4?1:code+1);
                dispatch_xml_free_wheel('0'+code);assert(events==1&&event_seen==85&&param_seen==code&&hides==1);
            }
            const unsigned strict_keys[]={'C','J','R','T'};
            for(unsigned k=0;k<sizeof strict_keys/sizeof strict_keys[0];++k){
                reset();number(human,0x32c,masks[m]);dispatch_xml_free_wheel(strict_keys[k]);
                assert(!events&&!changes&&!hides);
            }
            reset();number(human,0x32c,masks[m]);uint32_t id=0;
            assert(!friendly_human((uintptr_t)human,(uintptr_t)client,&id));
            ActionWheelContext context;assert(!read_action_wheel(&context));
        }
        // Only exact-build local, living, controlled NPCs get shared-owner deletion.
        // Other commands keep the original exclusive-owner policy.
        for(unsigned category=0;category<=3;++category){
            for(unsigned k=0;k<2;++k){
                reset();number(human,0x32c,9);
                npc_server_ptr=(uintptr_t)npc_server;
                npc_plan_server_slot=(uintptr_t)&npc_server_ptr;npc_plan_server_type=3;
                human_type=2;
                ptr(human,0,npc_client_table);ptr(npc_client_table,8,(void*)2);
                ptr(human,0x20,npc_template);number(npc_template,0x100,category);
                npc_template[0x37d]=1;human[0x332]=category==1;
                float hp=100;memcpy(human+0x28,&hp,4);
                ptr(client,0x28,base_panel);ptr(npc_server,0x28,base_panel);
                number(client,0x7e208,8);ptr(client,0xfe318,NULL);
                ptr(npc_server,0x2e8+16,npc_actor);
                ptr(npc_actor,0,npc_server_table);ptr(npc_server_table,8,(void*)3);
                number(npc_actor,0x10,2);number(npc_actor,0x138,category);
                memcpy(npc_actor+0x28,&hp,4);npc_actor[0x1520]=1;
                unsigned key=k?BIND_CLEAR_PATH:'C';uint32_t id=0;
                assert(plan_edit_human((uintptr_t)human,(uintptr_t)client,&id));
                dispatch_xml_free_wheel(key);
                assert(events==1&&hides==1);
                assert(event_seen==(k?82u:83u));
                // Alt+C uses this exact owner collector; only locally controlled
                // NPCs on the validated build participate.
                uint32_t owner_ids[4];unsigned owner_count=0;
                assert(collect_plan_owners((uintptr_t)client,owner_ids,4,&owner_count));
                assert(owner_count==1);
                if(owner_count)assert(owner_ids[0]==2);
                wheel[128]=0;events=hides=0;
                dispatch_xml_free_wheel(BIND_CROUCH);
                assert(events==1&&hides==1);
                assert(event_seen==81&&param_seen==9);
                // Rejected contexts must not dispatch the destructive event.
                wheel[128]=0;events=hides=0;ptr(client,0xfe318,base_panel);
                dispatch_xml_free_wheel(key);assert(!events&&!hides);ptr(client,0xfe318,NULL);
                number(npc_template,0x100,0);npc_template[0x37d]=0;number(npc_actor,0x138,0);
                dispatch_xml_free_wheel(key);assert(!events&&!hides);
                assert(collect_plan_owners((uintptr_t)client,owner_ids,4,&owner_count)&&owner_count==0);
                number(npc_template,0x100,category);npc_template[0x37d]=1;
                number(npc_actor,0x138,4);
                dispatch_xml_free_wheel(key);assert(!events&&!hides);number(npc_actor,0x138,category);
                npc_actor[0x1520]=0;
                dispatch_xml_free_wheel(key);assert(!events&&!hides);
                dispatch_xml_free_wheel(BIND_CROUCH);assert(!events&&!hides);
                assert(collect_plan_owners((uintptr_t)client,owner_ids,4,&owner_count)&&!owner_count);
                npc_actor[0x1520]=1;
                number(human,0x32c,8);
                dispatch_xml_free_wheel(key);assert(!events&&!hides);number(human,0x32c,9);
                human[0x333]=0;
                dispatch_xml_free_wheel(key);assert(!events&&!hides);human[0x333]=1;
                replay=true;dispatch_xml_free_wheel(key);assert(!events&&!hides);replay=false;
                dispatch_xml_free_wheel('R');assert(!events&&!hides);
                dispatch_xml_free_wheel('T');assert(!events&&!hides);
            }
        }
        reset();number(client,0x10583c,2);number(human,0x32c,12);
        dispatch_xml_free_wheel('G');assert(events==1&&event_seen==81&&hides==1);
        for(unsigned k=0;k<sizeof shared_keys/sizeof shared_keys[0];++k){
            reset();number(human,0x32c,8);dispatch_xml_free_wheel(shared_keys[k]);
            assert(!events&&!changes&&!hides);
            reset();number(human,0x32c,9);human[0x333]=0;dispatch_xml_free_wheel(shared_keys[k]);
            assert(!events&&!changes&&!hides);
            reset();number(human,0x32c,9);number(human,0x10,3);dispatch_xml_free_wheel(shared_keys[k]);
            assert(!events&&!changes&&!hides);
        }
        // Preserve the pre-NPC-fix strict wheel reader contract. The native
        // door/suppression/grenade callers did not compare the pool slot to
        // the resolved human ID. The additional NPC guard must not leak there.
        // Modified wheel regression: its indirect target is zero, but the
        // live native potential waypoint identifies the intended door.
        reset();
        ActionWheelContext door_context={0};uint32_t target_id=0;
        assert(read_action_wheel(&door_context));
        door_potential_slot=(uintptr_t)&potential_ptr;potential_ptr=(uintptr_t)waypoint;
        position_only_available=true;ptr(wheel,848,&wheel_target);
        wheel_target=26;number(waypoint,0x1f4,27);
        assert(read_door_target(&door_context,&target_id)&&target_id==26);
        wheel_target=0;
        assert(read_door_target(&door_context,&target_id)&&target_id==27);
        potential_ptr=(uintptr_t)human;
        assert(!read_door_target(&door_context,&target_id));
        potential_ptr=(uintptr_t)waypoint;number(waypoint,0x220,3);
        assert(!read_door_target(&door_context,&target_id));
        number(waypoint,0x220,2);number(waypoint,0x1f4,0);
        assert(!read_door_target(&door_context,&target_id));
        number(waypoint,0x1f4,27);position_only_available=false;
        assert(!read_door_target(&door_context,&target_id));
        position_only_available=true;door_potential_slot=0;potential_ptr=0;
        // A live path preview with a usable door action wins over a body hit.
        unsigned char door[498]={0},door_table[16]={0},path_owner[0xdcc]={0};
        const float snapped[3]={3.0f,0.11f,5.0f};
        float anchor[3]={0};
        DoorWheelAction action;
        door_context.human=(uintptr_t)path_owner;
        door_potential_slot=(uintptr_t)&potential_ptr;potential_ptr=(uintptr_t)waypoint;
        door_type_fn=(uintptr_t)door_table;door_entity_limit=waypoint_pool_limit;
        ptr(client,0x28,base_panel);ptr(client,0x2e8+27*8,door);
        ptr(door,0,door_table);ptr(door_table,8,door_table);
        number(path_owner,0xdc8,3);
        number(waypoint,0x238,2);
        memcpy(waypoint+0x22c,snapped,sizeof snapped);
        number(simple_events[0],40,wheel_clicked_event);
        number(simple_events[0],64,21);
        assert(door_overlapping_path_action(&door_context,anchor,&action));
        assert(action.door==(uintptr_t)door&&action.choice.type==21);
        assert(!memcmp(anchor,snapped,sizeof snapped));

        // Use the ordinary body fallback for an unavailable or stale preview.
        door[496]=1;
        assert(!door_overlapping_path_action(&door_context,anchor,&action));
        door[496]=0;simple_visible=0;
        assert(!door_overlapping_path_action(&door_context,anchor,&action));
        simple_visible=15;number(waypoint,0x238,0);
        assert(!door_overlapping_path_action(&door_context,anchor,&action));
        number(waypoint,0x238,2);number(waypoint,0x220,3);
        assert(!door_overlapping_path_action(&door_context,anchor,&action));
        number(waypoint,0x220,2);potential_ptr=(uintptr_t)human;
        assert(!door_overlapping_path_action(&door_context,anchor,&action));

        door_potential_slot=0;potential_ptr=0;
        ptr(client,0x28,NULL);ptr(client,0x2e8+27*8,NULL);
        number(waypoint,0x238,0);
        ptr(wheel,848,NULL);number(waypoint,0x1f4,0);
        reset();number(human,0x10,3);
        ActionWheelContext legacy_context={0};
        assert(read_action_wheel(&legacy_context));
        assert(legacy_context.human==(uintptr_t)human&&legacy_context.human_id==3);
        assert(!read_action_wheel_owned(&legacy_context,true,true));
        reset();human[0x333]=0;assert(!read_action_wheel(&legacy_context));
        reset();number(human,0x32c,8);assert(!read_action_wheel(&legacy_context));
        reset();human[0x333]=0;dispatch_xml_free_wheel('C');assert(!events&&!hides);
        reset();number(wheel,856,3);dispatch_xml_free_wheel('R');assert(!events&&!hides);
        reset();dispatch_xml_free_wheel(VK_MENU);assert(!events&&!hides);
        reset();dispatch_xml_free_wheel(VK_ESCAPE);assert(!events&&!hides);
        atomic_store(&native_button_request,0);
        send_toggle_key(NULL,NULL,WM_KEYDOWN,'G',0,'G');
        assert(atomic_load(&native_button_request)=='G');
        atomic_store(&native_button_request,0);
    }
    test_default_interaction();
    assert(diagnostic_messages == 0);
    interaction_diagnostics_option = true;
    interaction_diagnostics_changed(NULL, NULL);
    assert(!interaction_rejected("fixture","enabled"));
    assert(diagnostic_messages > 0);
    unsigned logged = diagnostic_messages;
    interaction_diagnostics_option = false;
    interaction_diagnostics_changed(NULL, NULL);
    assert(!interaction_rejected("fixture","disabled"));
    assert(diagnostic_messages == logged);
    test_pie_capture_115();
    puts("PASS: 116 XML-free native wheel dispatch and shared NPC ownership with unchanged rejection cases.");
    puts("PASS: XML-free native wheel dispatch, all ten migrated events, toggle retention, shared NPC ownership, exclusive plan-edit guards and capture-independent scope on DK2 1.16.");
    return 0;
}

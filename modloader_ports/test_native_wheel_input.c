// Exercise the real 1.14 state reader and dispatch function without a game.
#define R5K_QOL_UI
#include <assert.h>
#include <stdio.h>
#include "cursor_hotkeys.c"

unsigned qol_resolve_key(unsigned key,unsigned mods){(void)key;(void)mods;return 0;}
unsigned qol_current_modifiers(void){return 0;}
int qol_capture_key(unsigned message,unsigned key){(void)message;(void)key;return 0;}

static unsigned char gui[0x100],manager[0x90],wheel[864],base_panel[8],modal_panel[8];
static unsigned char client[0x105840],waypoint[600],human[1200],vtable[16];
static uintptr_t gui_ptr,manager_ptr,client_ptr,captures[2],potential_ptr;
static uint32_t wheel_target;
static unsigned event_seen,param_seen,events,changes,hides;
static bool replay;
static int64_t mock_state(void){return 1;}
static int mock_replay(void){return replay;}
static int mock_menu(void){return 0;}
static int mock_shown(void *item){return item==wheel&&!wheel[128];}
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
    number(human,0x10,2);number(human,0x32c,1);number(client,0x10583c,0);
    number(waypoint,496,0);number(waypoint,552,0);
    event_seen=param_seen=events=changes=hides=0;
}
// Exercise the actual O synchronization builder: the final buddy waypoint
// must be a persistent ungated pie, not the former Wait for clear.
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
    const uint32_t types[]={6,7,6,6},codes[]={0,4,0,0},indices[]={0,1,1,2};
    for(unsigned i=0;i<4;i++){
        assert(door_action_field(position_buddy.look,i,0)==types[i]);
        assert(door_action_field(position_buddy.look,i,56)==codes[i]);
        assert(door_action_field(position_buddy.look,i,72)==indices[i]);
        assert(door_action_field(position_buddy.look,i,48)==42);
    }
    assert(memcmp(position_buddy.look+252+8,target,12)==0);
    assert(memcmp(position_buddy.look+252+60,route+6,12)==0);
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
    puts("PASS: O retains D staging, opening and arrival pie without automatic Wait for clear; solo sequence remains ungated.");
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
    assert(door_sync_hold_caller(0x2a82f5));
    assert(door_sync_hold_caller(0x2a8345));
    assert(door_sync_hold_caller(0x2a837f));
    assert(door_sync_hold_caller(0x2be758));
    assert(!door_sync_hold_caller(0x2a6ab1));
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
static unsigned char interaction_actor[1200],interaction_target_entity[0x30],interaction_table[16];
static unsigned char interaction_buttons[2][288],interaction_actions[2][80];
static void *interaction_lists[2][1];
static uintptr_t fixture_preview;
static bool fixture_control;
static unsigned fixture_action,fixture_equipment,fixture_clicks;
static int fixture_shown(void *item){
    return item==wheel?!wheel[128]:item==interaction_buttons[0]||item==interaction_buttons[1];
}
static int fixture_children(void *item,void **out,int capacity){
    if(item!=wheel||capacity<2)return 0;
    out[0]=interaction_buttons[0];out[1]=interaction_buttons[1];return 2;
}
static void *fixture_find(void *root,const char *name){(void)root;(void)name;return NULL;}
static DK2ML_Status fixture_click(void *button){
    assert(button==interaction_buttons[1]);
    ++fixture_clicks;return DK2ML_OK;
}
static bool fixture_can_control(const void *wp){assert(wp==waypoint);return fixture_control;}
static void fixture_default(const void *actor,const void *target,const float *anchor,
    uint32_t *action,uint32_t *equipment,float *direction,float *position,bool *flag){
    assert(actor==interaction_actor&&target==interaction_target_entity&&anchor[0]==4&&anchor[2]==6);
    (void)direction;(void)position;(void)flag;
    *action=fixture_action;*equipment=fixture_equipment;
}
static void test_default_interaction(void){
    static const DK2ML_API fixture={.GuiShow=mock_show,.GuiIsShown=fixture_shown,
        .GuiChildren=fixture_children,.GuiFind=fixture_find,.GuiClick=fixture_click};
    const DK2ML_API *saved=api;api=&fixture;
    interaction_default=fixture_default;interaction_can_control=fixture_can_control;
    fixture_preview=(uintptr_t)waypoint;interaction_preview_slot=(uintptr_t)&fixture_preview;
    human_type_113=2;fixture_control=true;fixture_action=21;fixture_equipment=3;
    ptr(client,744+16,interaction_actor);ptr(client,744+24,interaction_target_entity);
    ptr(interaction_actor,0,interaction_table);ptr(interaction_table,8,(void*)human_type_113);
    number(interaction_actor,0x10,2);number(interaction_actor,0x32c,9);interaction_actor[0x333]=1;
    const float hp=100,anchor[3]={4,0,6};memcpy(interaction_actor+0x28,&hp,4);
    memcpy(waypoint+0x22c,anchor,12);number(interaction_target_entity,0x10,3);
    number(waypoint,0x220,2);number(waypoint,0x1f4,3);
    number(client,0x10583c,0);number(wheel,856,1);wheel[128]=0;
    ptr(wheel,848,&wheel_target);wheel_target=3;
    for(unsigned i=0;i<2;++i){
        interaction_buttons[i][144]=1;
        interaction_lists[i][0]=interaction_actions[i];
        ptr(interaction_buttons[i],272,interaction_lists[i]);number(interaction_buttons[i],280,1);
        number(interaction_actions[i],8,6);number(interaction_actions[i],40,81);
        number(interaction_actions[i],64,21);number(interaction_actions[i],68,i?3:2);
    }
    fixture_clicks=0;dispatch_default_interaction();assert(fixture_clicks==1);
    wheel_target=0;dispatch_default_interaction();assert(fixture_clicks==2);
    fixture_preview=(uintptr_t)interaction_actor;dispatch_default_interaction();assert(fixture_clicks==2);
    fixture_preview=(uintptr_t)waypoint;wheel_target=3;
    fixture_action=22;dispatch_default_interaction();assert(fixture_clicks==2);
    fixture_action=21;fixture_equipment=7;dispatch_default_interaction();assert(fixture_clicks==2);
    fixture_equipment=3;interaction_buttons[1][144]=0;dispatch_default_interaction();assert(fixture_clicks==2);
    interaction_buttons[1][144]=1;fixture_control=false;dispatch_default_interaction();assert(fixture_clicks==2);
    fixture_control=true;ptr(client,744+24,NULL);dispatch_default_interaction();assert(fixture_clicks==2);
    ptr(client,744+24,interaction_target_entity);fixture_action=0;dispatch_default_interaction();assert(fixture_clicks==2);
    fixture_action=21;number(interaction_actor,0x32c,8);dispatch_default_interaction();assert(fixture_clicks==2);
    // An identical ghost is an addition, not a removable order.
    number(interaction_actor,0x32c,9);
    number(waypoint,0x1f0,21);number(waypoint,0x1f4,3);
    number(waypoint,0x21c,3);number(waypoint,0x228,0);
    events=changes=hides=0;wheel[128]=0;
    dispatch_default_interaction();assert(fixture_clicks==3&&!events&&!changes);
    // The exact committed action toggles off through the same native path as G.
    fixture_preview=(uintptr_t)interaction_actor;wheel_target=3;
    dispatch_default_interaction();assert(fixture_clicks==3&&events==1&&event_seen==82&&!changes&&hides==1);
    // With no indirect wheel target, the committed waypoint itself supplies it.
    wheel[128]=0;wheel_target=0;number(waypoint,0x228,2);
    dispatch_default_interaction();assert(fixture_clicks==3&&events==1&&changes==1&&hides==2);
    uint32_t stored_code=0;memcpy(&stored_code,waypoint+0x228,4);assert(stored_code==2);
    // A different equipment or action must not be deleted or assigned from
    // the existing-only fallback; with a live wheel offer normal add applies.
    wheel[128]=0;number(waypoint,0x21c,7);
    dispatch_default_interaction();assert(fixture_clicks==3&&events==1&&changes==1);
    number(waypoint,0x21c,3);number(waypoint,0x1f0,22);
    dispatch_default_interaction();assert(fixture_clicks==3&&events==1&&changes==1);
    wheel_target=3;dispatch_default_interaction();assert(fixture_clicks==4&&events==1&&changes==1);
    number(waypoint,0x1f0,21);number(waypoint,0x1f4,4);
    dispatch_default_interaction();assert(fixture_clicks==5&&events==1&&changes==1);
    // Observed custom kick: resolver 28/16, button 28/0. Keep native
    // exact equipment matches first and do not broaden other actions.
    fixture_action=28;fixture_equipment=16;wheel[128]=0;
    fixture_preview=(uintptr_t)waypoint;
    number(interaction_actions[0],64,28);number(interaction_actions[0],68,7);
    number(interaction_actions[1],64,28);number(interaction_actions[1],68,0);
    number(waypoint,0x1f0,0);number(waypoint,0x1f4,3);
    number(waypoint,0x21c,0);number(waypoint,0x228,0);
    dispatch_default_interaction();assert(fixture_clicks==6&&events==1&&changes==1);
    // Exact match wins even if a zero-equipment alias is encountered first.
    number(interaction_actions[0],68,0);number(interaction_actions[1],68,16);
    dispatch_default_interaction();assert(fixture_clicks==7&&events==1&&changes==1);
    number(interaction_actions[0],68,7);number(interaction_actions[1],68,0);
    fixture_preview=(uintptr_t)interaction_actor;number(waypoint,0x1f0,28);
    dispatch_default_interaction();assert(fixture_clicks==7&&events==2&&changes==1&&hides==3);
    wheel[128]=0;number(waypoint,0x228,2);
    dispatch_default_interaction();assert(fixture_clicks==7&&events==2&&changes==2&&hides==4);
    wheel[128]=0;fixture_preview=(uintptr_t)waypoint;
    fixture_action=27;number(interaction_actions[1],64,27);
    dispatch_default_interaction();assert(fixture_clicks==7&&events==2&&changes==2);
    interaction_default=NULL;interaction_can_control=NULL;api=saved;
    puts("PASS: default interaction matches native target/action/equipment, toggles only committed matching actions, retains go-codes, accepts shared ownership and rejects stale or unavailable offers.");
}
int main(void){
    test_door_sync_solo_pie();
    test_door_sync_handoff_window();
    test_door_without_wait_for_clear();
    test_door_sync_open_anchor();
    static const DK2ML_API loader={.GetGameState=mock_state,.IsReplaying=mock_replay,
        .IsGameMenuOpen=mock_menu,.GuiShow=mock_show,.GuiIsShown=mock_shown};
    api=&loader;basic_113=hotkeys_114=true;running_state=1;
    gui_ptr=(uintptr_t)gui;manager_ptr=(uintptr_t)manager;client_ptr=(uintptr_t)client;
    global_gui=(uintptr_t)&gui_ptr;global_manager=(uintptr_t)&manager_ptr;
    global_client_113=(uintptr_t)&client_ptr;
    wheel_offset=8;hidden_offset=128;list_offset=120;count_offset=128;
    wheel_id_offset_113=856;entity_pool_offset_113=744;action_offset_113=496;
    go_code_offset_113=552;owner_offset_113=544;waypoint_type_113=1;
    waypoint_event_113=mock_event;change_waypoint_action_113=mock_change;
    go_code_unchecked_113=86;delete_waypoint_113=82;
    // Fixture enum values; production resolves each named event from the exact PDB.
    xml_free_events=(NativeWheelEvents){81,89,85,83,82,9};
    ptr(gui,8,wheel);ptr(gui,0xf8,base_panel);ptr(manager,120,captures);
    ptr(client,744+8,waypoint);ptr(client,744+16,human);
    ptr(waypoint,0,vtable);ptr(vtable,8,(void*)1);number(waypoint,544,2);
    number(human,0x10,2);number(human,0x32c,1);
    for(unsigned profile=0;profile<2;++profile){
        qol_build_114b=profile!=0;
        reset();
        state s={0};
        number(manager,128,0);assert(get_basic_state(&s)&&s.wheel_open&&!s.other_panel);
        captures[0]=(uintptr_t)base_panel;number(manager,128,1);
        assert(get_basic_state(&s)&&!s.other_panel);
        captures[0]=(uintptr_t)wheel;assert(get_basic_state(&s)&&!s.other_panel);
        captures[1]=(uintptr_t)modal_panel;number(manager,128,2);
        assert(get_basic_state(&s)&&s.other_panel);
        number(manager,128,100);assert(!get_basic_state(&s));
        number(manager,128,0);
        replay=true;memset(&s,0,sizeof s);assert(get_basic_state(&s)&&!s.playing);replay=false;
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
        position_only_available=true;hotkeys_114=false;
        assert(!read_door_target(&door_context,&target_id));
        hotkeys_114=true;door_potential_slot=0;potential_ptr=0;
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
    puts("PASS: XML-free native wheel dispatch, all ten migrated events, toggle retention, shared NPC ownership, exclusive plan-edit guards and capture-independent scope on both 114 profiles.");
    return 0;
}

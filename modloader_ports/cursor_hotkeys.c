// Native Cursor Hotkeys plugin for dk2ml.
// Hooks and frame callbacks are managed by dk2ml.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdatomic.h>
#include "../native/bindings.h"
#include "../qol_base/qol_ui.h"
#include "toggle_actions.h"
#include "native_wheel_input.h"
#include "autoexec_defaults.h"
#include "grenade_hotkeys.h"
#include "body_hover.h"
#include "saved_plan_guard.h"
// Detailed routine diagnostics remain available in explicitly diagnostic builds.
#ifdef R5K_QOL_DIAGNOSTICS
#define QOL_TRACE(...) api->Log(__VA_ARGS__)
#else
#define QOL_TRACE(...) do { if (0) api->Log(__VA_ARGS__); } while (0)
#endif


__declspec(dllexport) const char *DESCRIPTION = "Ctrl+S suppressive fire, F Flash/9-bang, Ctrl+Shift+F Smoke, Ctrl+F Frag, G Sprint, R Reload, T movement/contact mode, V wait for clear, Shift+1-4 go codes; Ctrl+1-4 autoexecution, C clears a hovered trooper's full plan; elsewhere C/Shift+C use existing wheel cancellation.";

bool qol_hotkeys_disabled;
static uintptr_t image;
#include "port_common.h"
#include "../native/build_115.h"
#include "door_settings.h"
DK2ML_PLUGIN_MANIFEST(3, "Cursor Hotkeys", "1.4.6", "Rake5000", "",116);


static unsigned autoexec_requests;
enum { AUTOEXEC_ALL_REQUEST=16u };
static uintptr_t defaults_client, defaults_map;
static uint32_t defaults_last_time;
static AutoexecDefaults auto_defaults;
static _Thread_local bool own_autoexec;




static _Atomic unsigned pending;
static ULONGLONG deadline;
static _Atomic unsigned native_button_request;
static ULONGLONG native_button_since;
static uintptr_t native_button_wheel;
static uint32_t native_button_wp;
static unsigned native_button_updates;
static HWND request_window;
static HWND hooked_window;
static WNDPROC original_proc;
static bool swallowed[256];
static SRWLOCK queue_lock = SRWLOCK_INIT;
static unsigned queued_key, dispatch_key;
static POINT queued_point,dispatch_point;
static const UINT dispatch_message = WM_APP + 0x2d2;
static const UINT autoexec_message = WM_APP + 0x2d3;

static void log_text(int level, const char *message) {
    (void)level; api->Log("%s", message);
}

// Read only a handful of known fields, and fail closed on unreadable pointers.
static bool read_at(uintptr_t address, void *out, SIZE_T count) {
    SIZE_T actual = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), (void *)address,
        out, count, &actual) && actual == count;
}



typedef struct {
    bool wheel_open, playing, other_panel;
    int captures;
    uintptr_t wheel, manager;
} state;
static NativeWheelEvents xml_free_events;
static uintptr_t auto_toggle_current;
static bool position_only_available;
static uintptr_t global_gui,global_manager;
static uintptr_t global_client,waypoint_type,human_type;
static uintptr_t npc_plan_server_slot,npc_plan_server_type;
enum { waypoint_pool_limit=12000 };
static int wheel_id_offset,entity_pool_offset,action_offset,go_code_offset,owner_offset;
static int wheel_offset,hidden_offset,list_offset,count_offset;
static int64_t running_state;
static const void *(*find_wheel_item_under_cursor)(const void *manager, void *wheel);
static unsigned wheel_dismiss_buttons;

static bool resolve_basic_hotkeys(void) {
    global_gui=(uintptr_t)api->ResolveSymbol("g_pGameGUI");
    global_manager=(uintptr_t)api->ResolveSymbol("g_pGUIManager");
    wheel_offset=api->GetFieldOffset("GameGUI","m_pWaypointMenu");
    hidden_offset=api->GetFieldOffset("GUI::Item","m_hidden");
    int capture=api->GetFieldOffset("GUIManager","m_exclusiveInputStack");
    int items=api->GetFieldOffset("List<GUI::Item *>","m_list");
    int count=api->GetFieldOffset("List<GUI::Item *>","m_elements");
    // The 1.13 game-menu code reads the top capture through these fields.
    if(!global_gui||!global_manager||wheel_offset!=8||hidden_offset!=128||
        capture!=112||items!=8||count!=16)return false;
    list_offset=capture+items;
    count_offset=capture+count;
    find_wheel_item_under_cursor=(void*)api->ResolveSymbol(
        "?FindItemUnderCursor@GUIManager@@QEBAPEBVItem@GUI@@PEAV23@@Z");
    if(!find_wheel_item_under_cursor||!api->GuiShow)
        api->Log("Cursor Hotkeys: outside-click wheel dismissal unavailable.");
    return api->GetGameState&&api->IsReplaying&&api->IsGameMenuOpen&&
        api->GetEnumValue("GameClient::eCGameState","CGAMESTATE_RUNNING",&running_state)==DK2ML_OK;
}

static bool get_state(state *s) {
    s->playing=!qol_editor_active()&&api->GetGameState()==running_state&&!api->IsReplaying();
    if(!s->playing)return true;
    uintptr_t gui=0,manager=0,wheel=0;
    unsigned char hidden=1;
    if(!read_at(global_gui,&gui,sizeof gui)||!gui||
        !read_at(global_manager,&manager,sizeof manager)||!manager||
        !read_at(gui+wheel_offset,&wheel,sizeof wheel)||!wheel||
        !read_at(wheel+hidden_offset,&hidden,sizeof hidden)||hidden>1)return false;
    s->wheel_open=!hidden;
    s->wheel=wheel;
    s->manager=manager;
    if(!s->wheel_open){
        s->other_panel=api->IsGameMenuOpen()!=0;
        return true;
    }
    uintptr_t list=0,top=0;
    if(!read_at(manager+count_offset,&s->captures,sizeof s->captures)||s->captures<0||s->captures>=100)return false;
    if(s->captures&&(!read_at(manager+list_offset,&list,sizeof list)||!list||
        !read_at(list+(s->captures-1)*sizeof top,&top,sizeof top)))return false;
    {
        // Verified in IsAnyMenuOpened: +0xf8 is the gameplay panel.
        uintptr_t base_panel=0;
        if(!read_at(gui+0xf8,&base_panel,sizeof base_panel)||!base_panel)return false;
        s->other_panel=native_wheel_other_panel(top,wheel,base_panel);
    }
    return true;
}

static bool game_foreground(HWND *window) {
    DWORD pid = 0;
    *window = GetForegroundWindow();
    if (!*window) return false;
    GetWindowThreadProcessId(*window, &pid);
    char name[128];
    return pid == GetCurrentProcessId() &&
        GetClassNameA(*window, name, sizeof(name)) &&
        strcmp(name, "Door Kickers 2") == 0;
}

// Only the Ctrl-number bindings override an existing global shortcut.
// All requests are intercepted before the original window procedure sees them.
static unsigned binding_for(unsigned key) {
    unsigned binding=qol_resolve_key(key,qol_current_modifiers());
    if(binding==BIND_CROUCH&&(!xml_free_events.crouch_action))return 0;
    return binding>=QOL_SPEED_UP?0:binding;
}

// Hover-body clear uses the same per-human/action commands as ResetSavedPlan,
// never the mission-wide reset itself. Resolve IDs again during normal input update.
static bool try_toggle_order(unsigned binding);
static bool is_grenade_binding(unsigned binding){
    return binding==BIND_FLASH||binding==BIND_FRAG||binding==BIND_SMOKE;
}
static void dispatch_grenade(unsigned binding);
static void dispatch_door(unsigned binding);
static void dispatch_suppression(void);
static uintptr_t waypoint_event_fn;
#ifdef R5K_QOL_DIAGNOSTICS
static unsigned toggle_trace_count;
#endif
static void (*play_gui_click)(void);
static LRESULT send_toggle_key(WNDPROC forward,HWND window,UINT message,WPARAM key,LPARAM data,unsigned binding) {
    if(message==WM_KEYDOWN){
        // Native waypoints are refreshed during GameInput::Update.
        atomic_store(&native_button_request,binding);
        return 0;
    }
    return CallWindowProcW(forward,window,message,key,data);
}
static _Atomic bool clear_all_requested;
static uintptr_t protected_plan_client,protected_plan_map;
static _Atomic uint32_t clear_body_id;
static uintptr_t hovered_human_fn,delete_path_fn,remove_visuals_fn,net_event_fn,write_bits_fn,write_varuint_fn;
static bool owned_human(uintptr_t human,uintptr_t client,uint32_t *id,bool allow_shared) {
    uint32_t player=0,owners=0;unsigned char enabled_human=0;
    const unsigned player_offset=0x10583c;
    return human&&read_at(client+player_offset,&player,4)&&player<32&&
        read_at(human+0x32c,&owners,4)&&
        (allow_shared?(owners&(1u<<player))!=0:owners==(1u<<player))&&
        read_at(human+0x333,&enabled_human,1)&&enabled_human!=0&&
        read_at(human+0x10,id,4)&&*id!=0;
}
static bool friendly_human(uintptr_t human,uintptr_t client,uint32_t *id) {
    return owned_human(human,client,id,false);
}
// Keep the exclusive-owner policy for ordinary actors. NPC Control can OR the
// local bit into an existing NPC owner mask. Native VIPs can also share owners.
// Allow shared ownership only in a local
// mission and only while the matching authoritative NPC is still controllable.
static bool plan_edit_human(uintptr_t human,uintptr_t client,uint32_t *id) {
    if(friendly_human(human,client,id))return true;
    uintptr_t server=0,remote=0,client_map=0,server_map=0,table=0,fn=0,templ=0,actor=0;
    uint32_t mode=0,type=0,server_id=0,server_category=0;
    unsigned char vip=0,surrendered=0,controlled=0;
    float hp=0,server_hp=0;
    if(!npc_plan_server_slot||!npc_plan_server_type||
        !api->IsReplaying||api->IsReplaying()||
        !owned_human(human,client,id,true)||*id>=waypoint_pool_limit||
        !read_at(client+0x7e208,&mode,4)||mode!=8||
        !read_at(client+0xfe318,&remote,8)||remote||
        !read_at(npc_plan_server_slot,&server,8)||!server||
        !read_at(client+0x28,&client_map,8)||!client_map||
        !read_at(server+0x28,&server_map,8)||!server_map||
        !read_at(human,&table,8)||!table||!read_at(table+8,&fn,8)||fn!=human_type||
        !read_at(human+0x28,&hp,4)||!(hp>0)||
        !read_at(human+0x20,&templ,8)||!templ||
        !read_at(templ+0x100,&type,4)||type>3)return false;
    if(type<=1&&(!read_at(templ+0x37d,&vip,1)||!vip))return false;
    if(type==1&&(!read_at(human+0x332,&surrendered,1)||!surrendered))return false;
    return read_at(server+0x2e8+8*(uintptr_t)*id,&actor,8)&&actor&&
        read_at(actor,&table,8)&&table&&read_at(table+8,&fn,8)&&fn==npc_plan_server_type&&
        read_at(actor+0x10,&server_id,4)&&server_id==*id&&
        read_at(actor+0x138,&server_category,4)&&server_category==type&&
        read_at(actor+0x28,&server_hp,4)&&server_hp>0&&
        read_at(actor+0x1520,&controlled,1)&&controlled;
}
static bool cursor_hits_body(uintptr_t client,uintptr_t human) {
    POINT mouse;RECT area;float eye[3],view[16],projection[16],low[3],high[3];
    const unsigned camera_offset=0x107294,projection_offset=180;
    uintptr_t camera=client+camera_offset;
    if(!hooked_window||!GetCursorPos(&mouse)||!ScreenToClient(hooked_window,&mouse)||
        !GetClientRect(hooked_window,&area)||!PtInRect(&area,mouse)||area.right<1||area.bottom<1||
        !read_at(camera+24,eye,sizeof(eye))||!read_at(camera+48,view,sizeof(view))||
        !read_at(camera+projection_offset,projection,sizeof(projection))||
        !read_at(human+208,low,sizeof(low))||!read_at(human+220,high,sizeof(high))||
        !isfinite(projection[0])||!isfinite(projection[5])||projection[0]<=0||projection[5]<=0||
        fabsf(projection[15])>.001f)return false;
    float x=(2.0f*mouse.x/area.right-1)/projection[0];
    float y=(1-2.0f*mouse.y/area.bottom)/projection[5],direction[3];
    for(unsigned i=0;i<3;++i)direction[i]=view[i]*x+view[4+i]*y-view[8+i];
    return body_ray_hit(eye,direction,low,high);
}
static uint32_t body_under_cursor(void) {
    uintptr_t input=0,client=0;uint32_t slot=0,id=0;
    const uintptr_t client_slot=global_client,input_slot=image+0x10e4870;
    if(!read_at(input_slot,&input,8)||!input||
        !read_at(client_slot,&client,8)||!client)return 0;

    typedef uintptr_t (*hover_fn)(void);
    // Native GetHoveredHuman resolves both ActionWP and path proxies to their
    // owner. A pie marker may cover the body, so raw entity identity is NOT a
    // body test. The independent camera ray still rejects path-only hover.
    uintptr_t human=((hover_fn)hovered_human_fn)();
    if(!plan_edit_human(human,client,&id)||!cursor_hits_body(client,human))return 0;
    QOL_TRACE("Cursor Hotkeys 1.4.4: C body target owner=%u raw-hover=%u.",id,slot);
    return id;
}
static bool queue_empty_plan(uintptr_t human) {
 typedef void*(*event_fn)(void*,int,int);
 typedef void(*bits_fn)(void*,uint32_t,int);
 typedef void(*var_fn)(void*,uint32_t);
 void *packet=((event_fn)net_event_fn)((void*)human,0x21,0xf);
 if(!packet)return false;
 // Exact native DeletePathFromIndexOnward opcode: replace from point0 with0 points.
 // Server OnPlayerModifedPath then calls DeleteActionWaypoints, independent of IDs.
 ((bits_fn)write_bits_fn)(packet,2,3);
 ((var_fn)write_varuint_fn)(packet,0);((var_fn)write_varuint_fn)(packet,0);
 return true;
}
static bool clear_hovered_plan(uint32_t id,uintptr_t client) {
    uintptr_t human=0;uint32_t checked_id=0;
    const unsigned limit=waypoint_pool_limit,pool_offset=entity_pool_offset;
    if(!id||id>=limit||!read_at(client+pool_offset+id*8,&human,8)||
        !plan_edit_human(human,client,&checked_id)||checked_id!=id)return false;
    // Gather first: removing visuals can change the intrusive action list.
    uintptr_t waypoints[4096];unsigned count=0;
    bool snapshot_ok;
    {
        uintptr_t entities[waypoint_pool_limit];
        snapshot_ok=read_at(client+pool_offset,entities,sizeof entities);
        if(snapshot_ok)for(unsigned i=1;i<limit;i++){
            uintptr_t table=0,type=0;
            uint32_t owner_id=0;
            if(!entities[i]||!read_at(entities[i],&table,8)||!read_at(table+8,&type,8)||
                type!=waypoint_type||!read_at(entities[i]+owner_offset,&owner_id,4)||owner_id!=id)continue;
            if(count>=sizeof waypoints/sizeof waypoints[0])return false;
            waypoints[count++]=entities[i];
        }
        if(!snapshot_ok)return false;
    }
    typedef void (*remove_fn)(void*);
    typedef void* (*event_fn)(void*,int,int);
    typedef void (*bits_fn)(void*,uint32_t,int);
    typedef void (*delete_fn)(void*,int,float,float);
    bool removed=false;
    for(unsigned i=0;i<count;++i) {
        uint32_t action_id=0;int ignore=0;
        if(!read_at(waypoints[i]+0x10,&action_id,4))continue;
        SIZE_T written=0;
        if(!WriteProcessMemory(GetCurrentProcess(),(void*)(waypoints[i]+0x1f0),&ignore,4,&written)||written!=4)continue;
        WriteProcessMemory(GetCurrentProcess(),(void*)(waypoints[i]+0x228),&ignore,4,&written);
        ((remove_fn)remove_visuals_fn)((void*)waypoints[i]);
        void *packet=((event_fn)net_event_fn)((void*)human,0x23,0xf);
        if(packet){((bits_fn)write_bits_fn)(packet,action_id,32);removed=true;}
    }
    int points=-1;bool have_count=read_at(human+0xd90+56,&points,4);
    ((delete_fn)delete_path_fn)((void*)human,0,0,0);
    // Native helper returns without sending anything for point counts0/1.
    // Always clear authoritative owner orders in that case, even unseen late pies.
    bool empty_sent=false;if(!have_count||points<=1)empty_sent=queue_empty_plan(human);
    QOL_TRACE("Cursor Hotkeys 1.4.4: full clear owner=%u actions=%u points=%d snapshot=%d empty-request=%d.",id,count,points,snapshot_ok,empty_sent);
    return removed||(have_count&&points>1);
}
static bool collect_plan_owners(uintptr_t client,uint32_t *ids,unsigned capacity,unsigned *count){
    uintptr_t entities[waypoint_pool_limit];
    *count=0;
    if(!read_at(client+entity_pool_offset,entities,sizeof entities))return false;
    for(unsigned i=1;i<waypoint_pool_limit;i++){
        uintptr_t table=0,type=0;uint32_t id=0;
        if(!entities[i]||!read_at(entities[i],&table,8)||!read_at(table+8,&type,8)||
           type!=human_type||!plan_edit_human(entities[i],client,&id)||id!=i)continue;
        if(*count>=capacity)return false;
        ids[(*count)++]=id;
    }
    return true;
}
static bool clear_every_plan(uintptr_t client,uintptr_t map) {
    int saved_size=0;
    if(!read_at(client+0xfe280,&saved_size,4)||saved_size<=0||saved_size>524288) {
        api->Log("Alt+C: no saved planning-stage plan available; orders left unchanged.");return false;
    }
    uint32_t ids[1024];unsigned count=0;
    {
        if(!collect_plan_owners(client,ids,sizeof ids/sizeof ids[0],&count))return false;
    }
    protected_plan_client=client;protected_plan_map=map;
    bool changed=false;
    for(unsigned i=0;i<count;++i)changed|=clear_hovered_plan(ids[i],client);
    QOL_TRACE("Alt+C: cleared live orders for %u controlled characters; saved plan preserved (%d bytes).",count,saved_size);
    return changed;
}
static int preserve_plan_save(DK2ML_Regs *regs,void *user) {
    (void)user;
    uintptr_t client=0,map=0;
    const uintptr_t client_slot=global_client;
    if(!protected_plan_client||!regs->stack||!read_at(client_slot,&client,8)||
        !read_at(client+0x28,&map,8))return DK2ML_CALL_ORIGINAL;
    if(client!=protected_plan_client||map!=protected_plan_map) {
        protected_plan_client=protected_plan_map=0;return DK2ML_CALL_ORIGINAL;
    }
    uintptr_t caller=(uintptr_t)regs->stack[0]-image;
    {
        if(caller==(0x1a3644)&&(uintptr_t)DK2ML_Arg(regs,3)==client+0x7e280)return DK2ML_SKIP_ORIGINAL;
    }
    // Explicit saves to this plan are user intent; unrelated save buffers are untouched.
    if((uintptr_t)DK2ML_Arg(regs,3)==client+0x7e280)protected_plan_client=protected_plan_map=0;
    return DK2ML_CALL_ORIGINAL;
}
static bool (*waypoint_event)(void*,unsigned,const void*);
static void (*change_waypoint_action)(void*,unsigned,unsigned,uint32_t);
static unsigned go_code_unchecked,delete_waypoint;
static bool resolve_xml_free_wheel(void){
    if(!api->GuiShow||!api->GuiIsShown||
       api->GetFieldOffset("GUI::sEventParams","owner")!=0||
       api->GetFieldOffset("GUI::sEventParams","cursor")!=8||
       api->GetFieldOffset("GUI::sEventParams","iParam1")!=16||
       api->GetFieldOffset("GUI::sEventParams","iParam2")!=20)return false;
    const char *names[]={"GUI_GAME_WAYPOINT_CLICKED","GUI_GAME_WAYPOINT_ALWAYS_WAIT_TOGGLE",
        "GUI_GAME_WAYPOINT_GOCODE_CHECKED","GUI_GAME_WAYPOINT_PATH_DELETE","GUI_GAME_WAYPOINT_DELETE"};
    unsigned values[5];
    for(unsigned i=0;i<5;++i){
        int64_t event=0;
        if(api->GetEnumValue("GUI::Events::eEventType",names[i],&event)!=DK2ML_OK||
           event<=0||event>UINT32_MAX)return false;
        values[i]=(unsigned)event;
        for(unsigned j=0;j<i;++j)if(values[j]==values[i])return false;
    }
    if(values[0]!=82||values[4]!=delete_waypoint)return false;
    // Crouch is optional: resolve its actual action enum from the matching PDB.
    // Never infer its numeric value from the order of the vanilla XML.
    int64_t crouch=0;
    if(api->GetEnumValue("eActionType","ACTION_CROUCH_TOGGLE",&crouch)!=DK2ML_OK||
       crouch<=0||crouch>INT32_MAX||crouch==1||crouch==8||crouch==11){
        crouch=0;
        api->Log("Cursor Hotkeys: crouch hotkey unavailable; ACTION_CROUCH_TOGGLE not resolved.");
    }
    xml_free_events=(NativeWheelEvents){values[0],values[1],values[2],values[3],values[4],(unsigned)crouch};
    return true;
}

static bool resolve_go_code_toggle(void) {
    global_client=(uintptr_t)api->ResolveSymbol("g_pGameClient");
    waypoint_type=(uintptr_t)api->ResolveSymbol("ActionWP_Client::GetType");
    waypoint_event=(void*)api->ResolveSymbol("GameGUI::WaypointMenu_OnEvent");
    int user_data=api->GetFieldOffset("GUI::Item","m_userData");
    int id=api->GetFieldOffset("GUI::sUserData","id");
    int action=api->GetFieldOffset("ActionWP_Client","m_action");
    int go_code=api->GetFieldOffset("sActionWP","gocode");
    int owner=api->GetFieldOffset("sActionWP","ownerId");
    entity_pool_offset=api->GetFieldOffset("GameCommon","m_entityPool");
    int64_t unchecked=0;
    // These layouts and the unchecked case were checked against the 1.16 handler.
    if(!global_client||!waypoint_type||!waypoint_event||
        ((uintptr_t)waypoint_event!=image+0xf7dc0)||
        (waypoint_type!=image+0x9d400)||
        user_data!=848||id!=8||action!=496||go_code!=56||owner!=48||entity_pool_offset!=744||
        api->GetTypeSize("GUI::sEventParams")!=24||
        api->GetEnumValue("GUI::Events::eEventType","GUI_GAME_WAYPOINT_GOCODE_UNCHECKED",&unchecked)!=DK2ML_OK||
        unchecked!=87)return false;
    wheel_id_offset=user_data+id;
    action_offset=action;
    go_code_offset=action+go_code;
    owner_offset=action+owner;
    go_code_unchecked=(unsigned)unchecked;
    return true;
}

static bool resolve_action_toggle(void) {
    int64_t remove=0,ignore=-1,none=-1;
    change_waypoint_action=(void*)api->ResolveSymbol("ActionWP_Client::OnChangeAction");
    if(!change_waypoint_action||
        ((uintptr_t)change_waypoint_action!=image+0xa18b0)||
        api->GetEnumValue("GUI::Events::eEventType","GUI_GAME_WAYPOINT_DELETE",&remove)!=DK2ML_OK||remove!=83||
        api->GetEnumValue("eActionType","ACTION_IGNORE",&ignore)!=DK2ML_OK||ignore!=0||
        api->GetEnumValue("Inventory::eType","NONE",&none)!=DK2ML_OK||none!=0)return false;
    delete_waypoint=(unsigned)remove;
    return true;
}

// Shared native removal path: clear only the action when a go-code remains.
static bool remove_action(uintptr_t gui,uintptr_t waypoint,uint32_t go_code) {
    if(!go_code){
        const uint64_t parameters[3]={0};
        return waypoint_event&&waypoint_event((void*)gui,delete_waypoint,parameters);
    }
    if(!change_waypoint_action)return false;
    change_waypoint_action((void*)waypoint,0,0,0);
    return true;
}

static bool try_toggle_order(unsigned binding) {
    unsigned requested_code=waypoint_order_code(binding);
    unsigned requested_action=binding==BIND_CROUCH?xml_free_events.crouch_action:waypoint_order_action(binding);
    if(!go_code_unchecked||(!requested_code&&(!requested_action||!delete_waypoint)))return false;
    uintptr_t gui=0,wheel=0,client=0,waypoint=0,vtable=0,type=0,owner=0;
    uint32_t id=0,go_code=0,owner_id=0;
    if(!read_at(global_gui,&gui,sizeof gui)||!gui||
        !read_at(gui+wheel_offset,&wheel,sizeof wheel)||!wheel||
        !read_at(wheel+wheel_id_offset,&id,sizeof id)||!id||id>=waypoint_pool_limit||
        !read_at(global_client,&client,sizeof client)||!client||
        !read_at(client+entity_pool_offset+id*sizeof waypoint,&waypoint,sizeof waypoint)||!waypoint||
        !read_at(waypoint,&vtable,sizeof vtable)||!vtable||
        !read_at(vtable+sizeof type,&type,sizeof type)||type!=waypoint_type||
        !read_at(waypoint+go_code_offset,&go_code,sizeof go_code)||
        !read_at(waypoint+owner_offset,&owner_id,sizeof owner_id)||!owner_id||owner_id>=waypoint_pool_limit||
        !read_at(client+entity_pool_offset+owner_id*sizeof owner,&owner,sizeof owner)||!owner)return false;
    const uint64_t parameters[3]={0};
    if(requested_code)
        return go_code==requested_code&&waypoint_event((void*)gui,go_code_unchecked,parameters);
    uint32_t action=0;
    if(!read_at(waypoint+action_offset,&action,sizeof action)||action!=requested_action)return false;
    return remove_action(gui,waypoint,go_code);
}

typedef struct {
    uintptr_t human;
    unsigned desired;
    int slot;
    void *button;
    char name[192];
    unsigned visited;
    bool merged, prefer_attached;
    float radius;
} GrenadeChoice;
static unsigned wheel_clicked_event=73;
static bool grenade_diagnostics_option;
static _Atomic bool grenade_diagnostics_enabled;

#define GRENADE_DIAG(...) do { \
    if (atomic_load_explicit(&grenade_diagnostics_enabled, memory_order_relaxed)) \
        api->Log(__VA_ARGS__); \
} while (0)

static void grenade_diagnostics_changed(const DK2ML_Option *option, void *user) {
    (void)option;
    (void)user;
    atomic_store_explicit(&grenade_diagnostics_enabled, grenade_diagnostics_option, memory_order_relaxed);
    if (settings_path[0])
        WritePrivateProfileStringW(L"Diagnostics", L"GrenadeHotkeys",
            grenade_diagnostics_option ? L"1" : L"0", settings_path);
}

static bool configure_grenade_diagnostics(void) {
    grenade_diagnostics_option = settings_path[0] &&
        GetPrivateProfileIntW(L"Diagnostics", L"GrenadeHotkeys", 0, settings_path) != 0;
    atomic_store_explicit(&grenade_diagnostics_enabled, grenade_diagnostics_option, memory_order_relaxed);
    const DK2ML_Option option = {
        .structSize = sizeof(option), .type = DK2ML_OPTION_BOOL,
        .label = "Log grenade hotkey diagnostics",
        .tooltip = "Log grenade hotkey facing, wheel choices and clicks in dk2ml.log.",
        .value = &grenade_diagnostics_option,
        .onChange = grenade_diagnostics_changed
    };
#ifdef R5K_QOL_UI
    return qol_collect_diagnostic_option(&option) == DK2ML_OK;
#else
    return api->AddOption(&option) == DK2ML_OK;
#endif
}

static int wheel_origin_offset;
static bool grenade_facing_available;
static uintptr_t grenade_door_type, grenade_window_type;
static bool read_item_name(uintptr_t item,char name[192]) {
    uintptr_t text=0;
    if(!read_at(item+40,&text,8)||!text)return false;
    for(unsigned i=0;i<192;++i) {
        if(!read_at(text+i,name+i,1))return false;
        if(!name[i])return true;
    }
    return false;
}
static void scan_grenade_buttons(void *node,unsigned depth,GrenadeChoice *best) {
    if(!node||depth>12||++best->visited>512||!api->GuiIsShown(node))return;
    unsigned char accepts=0;int count=0;uintptr_t actions=0;
    // EVENT_CLICK=2; GUI::Item::sItemEventProperties has a List<sAction*> at +0.
    uintptr_t click=(uintptr_t)node+168+2*48;
    if(read_at((uintptr_t)node+144,&accepts,1)&&accepts&&
        read_at(click+16,&count,4)&&count>0&&count<=32&&read_at(click+8,&actions,8)) {
        for(int i=0;i<count;++i) {
            uintptr_t action=0;uint32_t kind=0,event=0,type=0;int slot=0;
            if(!read_at(actions+i*8,&action,8)||!action||!read_at(action+8,&kind,4)||kind!=6||
                !read_at(action+40,&event,4)||event!=wheel_clicked_event||!read_at(action+64,&type,4)||type!=23||
                !read_at(action+68,&slot,4)||slot<=0||slot>=27)continue;
            float radius=0;
            if(best->merged) {
                // Era puts target-page buttons 128 GUI units outside the path ring.
                // The door badge is an unnamed clone and only marks paired slots.
                float origin[2];
                if(read_at((uintptr_t)node+wheel_origin_offset,origin,sizeof origin))
                    radius=hypotf(origin[0],origin[1]);
            }
            float priority_delta=best->prefer_attached?radius-best->radius:best->radius-radius;
            GRENADE_DIAG("Grenade: candidate slot=%d radius=%.1f previous_slot=%d delta=%.1f lower_priority=%d",
                         slot,radius,best->slot,priority_delta,best->button&&priority_delta < -64);
            if(best->button&&priority_delta < -64)continue;
            int best_slot=priority_delta > 64?27:best->slot;
            uintptr_t equipment=best->human+1072+(uintptr_t)slot*88,item=0;int quantity=0;unsigned equipment_type=0;
            char name[192];
            if(!read_at(equipment,&item,8)||!item||!read_at(item+32,&equipment_type,4)||equipment_type!=3||
                !read_at(equipment+12,&quantity,4)||
                !read_item_name(item,name)||!grenade_candidate(best->desired,name,quantity,true,slot,best_slot))continue;
            GRENADE_DIAG("Grenade: new best item=%s slot=%d radius=%.1f",name,slot,radius);
            best->button=node;memcpy(best->name,name,strlen(name)+1);best->slot=slot;
            best->radius=radius;
        }
    }
    void *children[128];int n=api->GuiChildren(node,children,128);
    if(n<0||n>128)return;
    for(int i=0;i<n;++i)scan_grenade_buttons(children[i],depth+1,best);
}
typedef struct {
    uintptr_t wheel,client,waypoint,human;
    uint32_t waypoint_id,human_id;
} ActionWheelContext;

static bool read_action_wheel_owned(ActionWheelContext *context,bool allow_shared,bool require_matching_owner) {
    uintptr_t gui=0,table=0,fn=0;
    uint32_t owner=0;
    ActionWheelContext c={0};
    uintptr_t gui_slot=global_gui,client_slot=global_client,type=waypoint_type;
    unsigned pool=entity_pool_offset,limit=waypoint_pool_limit;
    const unsigned wheel_id=wheel_id_offset;
    if(!type||!read_at(gui_slot,&gui,8)||!gui||!read_at(gui+8,&c.wheel,8)||!c.wheel||
        !api->GuiIsShown((void*)c.wheel)||
        !read_at(c.wheel+wheel_id,&c.waypoint_id,4)||!c.waypoint_id||c.waypoint_id>=limit||
        !read_at(client_slot,&c.client,8)||!c.client||
        !read_at(c.client+pool+c.waypoint_id*8,&c.waypoint,8)||!c.waypoint||
        !read_at(c.waypoint,&table,8)||!table||!read_at(table+8,&fn,8)||fn!=type||
        !read_at(c.waypoint+owner_offset,&owner,4)||owner>=limit||
        !read_at(c.client+pool+owner*8,&c.human,8)||
        !owned_human(c.human,c.client,&c.human_id,allow_shared)||
        (require_matching_owner&&c.human_id!=owner))
        return false;
    *context=c;
    return true;
}

static bool read_action_wheel(ActionWheelContext *context) {
    return read_action_wheel_owned(context,false,false);
}

static bool switch_action_wheel(uintptr_t wheel);

// The native wheel already contains the enabled actions for this context.
// Reuse the same verified GUI event fields as the grenade/suppression scanners.
static bool has_native_action_button(void *node,unsigned depth,unsigned *visited,NativeWheelCommand command){
    if(!node||depth>12||++*visited>512||!api->GuiIsShown(node))return false;
    uintptr_t click=(uintptr_t)node+264,actions=0;int count=0;unsigned char accepts=0;
    if(read_at((uintptr_t)node+144,&accepts,1)&&accepts&&
       read_at(click+16,&count,4)&&count>0&&count<=32&&read_at(click+8,&actions,8))
        for(int i=0;i<count;i++){
            uintptr_t a=0;uint32_t kind=0,event=0;int32_t param=0;
            if(read_at(actions+i*8,&a,8)&&a&&read_at(a+8,&kind,4)&&kind==6&&
               read_at(a+40,&event,4)&&event==command.event&&
               read_at(a+64,&param,4)&&param==command.param)return true;
        }
    void *children[128];int n=api->GuiChildren(node,children,128);
    if(n<0||n>128)return false;
    for(int i=0;i<n;i++)if(has_native_action_button(children[i],depth+1,visited,command))return true;
    return false;
}
static bool simple_action_available(ActionWheelContext *context,NativeWheelCommand command,
                                    bool allow_shared,bool require_matching_owner,bool npc_edit){
    if(!api->GuiChildren)return false;
    unsigned visited=0;
    if(has_native_action_button((void*)context->wheel,0,&visited,command))return true;
    // The target/path pages are native alternatives for the same waypoint.
    if(!api->GuiFind||!api->GuiClick||!switch_action_wheel(context->wheel))return false;
    ActionWheelContext next;
    if(!read_action_wheel_owned(&next,allow_shared,require_matching_owner)||
       next.client!=context->client||next.waypoint_id!=context->waypoint_id||
       next.waypoint!=context->waypoint||next.human!=context->human||next.human_id!=context->human_id||
       (npc_edit&&!plan_edit_human(next.human,next.client,&next.human_id)))return false;
    *context=next;visited=0;
    if(has_native_action_button((void*)context->wheel,0,&visited,command))return true;
    // Don't leave a manually opened wheel on another page on a failed hotkey.
    if(pending!=2)switch_action_wheel(context->wheel);
    return false;
}
static void dispatch_xml_free_wheel(unsigned binding){
    NativeWheelCommand command=native_wheel_command(&xml_free_events,binding);
    ActionWheelContext context;
    uintptr_t gui=0;
    // Existing shared Run/go-code rules remain intact. Crouch uses the
    // same authoritative local NPC eligibility as individual plan edits.
    bool npc_edit=binding=='C'||binding==BIND_CLEAR_PATH||binding==BIND_CROUCH;
    bool allow_shared=npc_edit||binding=='G'||waypoint_order_code(binding)!=0;
    if(!command.event||!read_action_wheel_owned(&context,allow_shared,allow_shared)||
       (npc_edit&&!plan_edit_human(context.human,context.client,&context.human_id))||
       !read_at(global_gui,&gui,sizeof gui)||!gui)return;
    // Matching existing orders remain removable, including retained go-codes.
    if(!try_toggle_order(binding)){
        bool simple=binding=='G'||binding=='R'||binding=='T'||binding==BIND_CROUCH;
        if(simple&&!simple_action_available(&context,command,allow_shared,allow_shared,npc_edit))return;
        if(!read_at(global_gui,&gui,sizeof gui)||!gui)return;
        NativeWheelParams parameters={.owner=context.wheel,.iParam1=command.param};
        waypoint_event((void*)gui,command.event,&parameters);
    }
    uintptr_t current=0;
    if(read_at(gui+wheel_offset,&current,sizeof current)&&current==context.wheel&&
       api->GuiIsShown((void*)current))api->GuiShow((void*)current,0);
}

// Only close the wheel opened by this hotkey, not a manually opened menu
// or a different waypoint. Native Hide runs the usual OnClose cleanup.
static void dismiss_temporary_hotkey_wheel(unsigned binding,uintptr_t wheel,uint32_t wp){
    if(pending!=2||dispatch_key!=binding||!wheel||!wp)return;
    state current={0};uint32_t current_wp=0;
    if(get_state(&current)&&current.playing&&!current.other_panel&&current.wheel_open&&
       current.wheel==wheel&&read_at(wheel+wheel_id_offset,&current_wp,4)&&current_wp==wp)
        api->GuiShow((void*)wheel,0);
}

static void *visible_wheel_item(uintptr_t wheel,const char *name) {
    void *item=api->GuiFind((void*)wheel,name);
    return item&&api->GuiIsShown(item)?item:NULL;
}

static bool switch_action_wheel(uintptr_t wheel) {
    static const char *const switches[]={"#switch_to_path_options","#switch_to_target_options"};
    for(unsigned i=0;i<sizeof(switches)/sizeof(switches[0]);++i) {
        void *button=visible_wheel_item(wheel,switches[i]);
        unsigned char accepts=0;
        if(button&&read_at((uintptr_t)button+144,&accepts,1)&&accepts)
            return api->GuiClick(button)==DK2ML_OK;
    }
    return false;
}

static bool refresh_action_wheel(ActionWheelContext *context) {
    // Switching pages can rebuild the GUI tree. Keep the original order target.
    ActionWheelContext next;
    if(!read_action_wheel(&next)||next.client!=context->client||
        next.waypoint_id!=context->waypoint_id||next.waypoint!=context->waypoint||
        next.human!=context->human||next.human_id!=context->human_id)return false;
    *context=next;
    return true;
}

static bool read_wheel_target_id(const ActionWheelContext *context,uint32_t *id) {
    uintptr_t target=0;
    *id=0;
    return read_at(context->wheel+848,&target,sizeof target)&&target&&
        read_at(target,id,sizeof *id)&&*id;
}

static int64_t grenade_path_page;
static ActionWheelContext grenade_target_context;
static uint32_t grenade_merged_target;

static int capture_grenade_wheel_target(DK2ML_Regs *regs,void *user) {
    (void)user;
    grenade_merged_target=0;
    if((int32_t)DK2ML_Arg(regs,2)==grenade_path_page){
        ActionWheelContext current;
        // Era builds the target page first, then rebuilds the same waypoint
        // as a path page. The rebuild clears the wheel's native target slot.
        if(read_action_wheel(&current)&&current.waypoint==(uintptr_t)DK2ML_Arg(regs,1)&&
           visible_wheel_item(current.wheel,"#switch_to_path_options")&&
           read_wheel_target_id(&current,&grenade_merged_target))
            grenade_target_context=current;
    }
    return DK2ML_CALL_ORIGINAL;
}

static uint32_t read_merged_grenade_target(const ActionWheelContext *context) {
    if(grenade_merged_target&&context->client==grenade_target_context.client&&
       context->wheel==grenade_target_context.wheel&&context->waypoint==grenade_target_context.waypoint&&
       context->waypoint_id==grenade_target_context.waypoint_id&&context->human==grenade_target_context.human&&
       context->human_id==grenade_target_context.human_id&&
       visible_wheel_item(context->wheel,"#dk2ml_wm_outer"))
        return grenade_merged_target;
    return 0;
}

static bool prefer_attached_grenade(const ActionWheelContext *context) {
    GRENADE_DIAG("Grenade: owner=%u waypoint=%u facing_available=%d origin_offset=%d",
                 context->human_id,context->waypoint_id,grenade_facing_available,wheel_origin_offset);
    if(!grenade_facing_available){
        GRENADE_DIAG("Grenade: prefer attached (layout or type guard failed)");
        return true;
    }
    uint32_t target_id=0,live_id=0;
    bool wheel_target=read_wheel_target_id(context,&target_id);
    bool merged_target=false;
    if(!wheel_target){
        target_id=read_merged_grenade_target(context);
        merged_target=target_id!=0;
        if(!merged_target)read_at(context->waypoint+0x1f4,&target_id,sizeof target_id);
    }
    GRENADE_DIAG("Grenade: target=%u source=%s",target_id,
                 wheel_target?"wheel":merged_target?"pre-merge wheel":"waypoint");
    uintptr_t target=0,vtable=0,type=0;
    if(!target_id||target_id>=waypoint_pool_limit||
       !read_at(context->client+entity_pool_offset+(uintptr_t)target_id*8,&target,sizeof target)||!target||
       !read_at(target+0x10,&live_id,sizeof live_id)||live_id!=target_id||
       !read_at(target,&vtable,sizeof vtable)||!vtable||
       !read_at(vtable+8,&type,sizeof type)||!type||(type!=grenade_door_type&&type!=grenade_window_type)){
        GRENADE_DIAG("Grenade: prefer attached (target unresolved) entity_found=%d live_id=%u type_read=%d",
                     target!=0,live_id,type!=0);
        return true;
    }

    float origin[3],forward[3],opening[3];
    if(!read_at(context->human+108,origin,sizeof origin)||!read_at(context->human+144,forward,sizeof forward)||
       !read_at(target+108,opening,sizeof opening)){
        GRENADE_DIAG("Grenade: prefer attached (geometry read failed)");
        return true;
    }
    if(atomic_load_explicit(&grenade_diagnostics_enabled,memory_order_relaxed)){
        float aim[3]={0};
        bool valid_aim=api->GetFieldOffset&&api->GetFieldOffset("Human_Client","m_aimDirection")==824&&
                       read_at(context->human+824,aim,sizeof aim);
        api->Log("Grenade: %s=(%.3f,%.3f) trooper=(%.3f,%.3f) forward=(%.3f,%.3f) aim_valid=%d aim=(%.3f,%.3f)",
                 type==grenade_door_type?"door":"window",opening[0],opening[2],origin[0],origin[2],
                 forward[0],forward[2],valid_aim,aim[0],aim[2]);
    }
    float dx=opening[0]-origin[0],dz=opening[2]-origin[2];
    float distance=hypotf(dx,dz),facing_length=hypotf(forward[0],forward[2]);
    if(!isfinite(distance)||!isfinite(facing_length)||distance<=0.001f||facing_length<=0.001f){
        GRENADE_DIAG("Grenade: prefer attached (invalid vectors) distance=%.3f facing_length=%.3f",distance,facing_length);
        return true;
    }
    float alignment=(dx/distance)*(forward[0]/facing_length)+(dz/distance)*(forward[2]/facing_length);
    bool attached=alignment>=0.70710678f; // cos(45 degrees)
    GRENADE_DIAG("Grenade: angle=%.2f degrees threshold=45 prefer=%s",
                 acosf(fminf(1.f,fmaxf(-1.f,alignment)))*57.29578f,attached?"attached":"free");
    return attached;
}

static GrenadeChoice find_grenade(const ActionWheelContext *context,unsigned desired,bool prefer_attached) {
    GrenadeChoice best={.human=context->human,.slot=27,.desired=desired,.prefer_attached=prefer_attached,
        .merged=wheel_origin_offset>0&&visible_wheel_item(context->wheel,"#dk2ml_wm_outer")};
    GRENADE_DIAG("Grenade: scan merged=%d desired=%u prefer=%s",best.merged,desired,prefer_attached?"attached":"free");
    scan_grenade_buttons((void*)context->wheel,0,&best);
    return best;
}

static void dispatch_grenade(unsigned binding) {
    ActionWheelContext context;
    if(!read_action_wheel(&context)) {
        api->Log("Grenade hotkey: no valid friendly trooper context; no order placed.");return;
    }
    unsigned desired=binding==BIND_SMOKE?3:binding==BIND_FRAG?2:1;
    bool prefer_attached=prefer_attached_grenade(&context);
    GrenadeChoice best=find_grenade(&context,desired,prefer_attached);
    const char *preferred_switch=prefer_attached?"#switch_to_target_options":"#switch_to_path_options";
    bool prefer_other_page=visible_wheel_item(context.wheel,preferred_switch)!=NULL;
    if((prefer_other_page||!best.button)&&switch_action_wheel(context.wheel)) {
        GRENADE_DIAG("Grenade: switched page (preferred page available=%d)",prefer_other_page);
        bool has_fallback=prefer_other_page&&best.button;
        if(!refresh_action_wheel(&context))return;
        best=find_grenade(&context,desired,prefer_attached);
        // Switching rebuilds the wheel. Reacquire the fallback on its own page.
        if(!best.button&&has_fallback&&switch_action_wheel(context.wheel)) {
            GRENADE_DIAG("Grenade: no match on preferred page, returning to fallback");
            if(!refresh_action_wheel(&context))return;
            best=find_grenade(&context,desired,prefer_attached);
        }
    }
    if(!best.button) {
        api->Log("Grenade hotkey: no available %s action; no order placed.",best.desired==1?"flash/9-bang":best.desired==2?"frag":"smoke");
        api->GuiShow((void*)context.wheel,0);
        return;
    }
    uintptr_t wp=context.waypoint;
    uint32_t before=0,after=0;read_at(wp+0x1f0,&before,4);
    DK2ML_Status result=api->GuiClick(best.button);
    read_at(wp+0x1f0,&after,4);
    GRENADE_DIAG("Grenade: clicked=%s slot=%d radius=%.1f merged=%d status=%d action=%u->%u",
                 best.name,best.slot,best.radius,best.merged,result,before,after);
    QOL_TRACE("Grenade hotkey: native click %s slot=%d trooper=%u status=%d action before=%u after=%u.",best.name,best.slot,context.human_id,result,before,after);
}

#include "suppression_hotkey.h"
#include "door_sequence.h"
#include "default_interaction.h"

/* Cancel only unsubmitted hotkey work. Keep settings, existing plans and
   the current mission's autoexecution choices intact. */
static void cancel_queued_hotkeys(void) {
    cancel_interaction();
    atomic_store(&native_button_request,0);
    native_button_since=0;
    native_button_updates=0;
    pending=0;
    AcquireSRWLockExclusive(&queue_lock);
    queued_key=0;
    ReleaseSRWLockExclusive(&queue_lock);
    autoexec_requests=0;
    atomic_store(&clear_body_id,0);
    atomic_store(&clear_all_requested,false);
}

static void cancel_editor_hotkeys(void) {
    cancel_queued_hotkeys();
    if(position_request.active||position_buddy.active)position_discard();
    memset(door_retreats,0,sizeof door_retreats);
}

// Only inspect/execute this request on the native input-update boundary.
static void button_input_post(DK2ML_Regs *regs,void *user) {
    (void)regs;(void)user;
    if(qol_editor_active()){cancel_editor_hotkeys();return;}
    interaction_post();
    if(position_request.active){position_only_post();return;}
    door_retreat_post();
    unsigned binding=atomic_load(&native_button_request);
    if(!binding){native_button_since=0;native_button_updates=0;return;}
    state s={0};HWND window=NULL;uintptr_t gui=0,wheel=0;uint32_t wp=0;
    const uintptr_t gui_slot=global_gui;
    const unsigned wheel_id=wheel_id_offset;
    if(qol_hotkeys_disabled||!game_foreground(&window)||window!=hooked_window||
       !get_state(&s)||!s.playing||!s.wheel_open||
       (s.other_panel)||
       !read_at(gui_slot,&gui,8)||!read_at(gui+8,&wheel,8)||
       !read_at(wheel+wheel_id,&wp,4)||!wp) {
        #ifdef R5K_QOL_DIAGNOSTICS
        if(binding==BIND_DOOR||binding==BIND_DOOR_SOLO)api->Log("O-DIAG 01 request cancelled before dispatch: muted=%d playing=%d wheel_open=%d waypoint=%u",qol_hotkeys_disabled,s.playing,s.wheel_open,wp);
#endif
        atomic_store(&native_button_request,0);native_button_since=0;
        native_button_updates=0;return;
    }
    ULONGLONG now=GetTickCount64();
    if(!native_button_since||native_button_wheel!=wheel||native_button_wp!=wp) {
        native_button_since=now;native_button_wheel=wheel;
        native_button_wp=wp;native_button_updates=0;
    }
    ++native_button_updates;
    if(now-native_button_since<100||native_button_updates<3)return;
    // Never repeat a native click: that could toggle or confirm an order twice.
    atomic_store(&native_button_request,0);
    QOL_TRACE("Cursor native button: stable waypoint=%u after %llu ms / %u input updates; dispatch key=%u.",
        wp,(unsigned long long)(now-native_button_since),native_button_updates,binding);
    native_button_since=0;native_button_updates=0;
    if(is_grenade_binding(binding))dispatch_grenade(binding);
    else if(binding==BIND_SUPPRESSION)dispatch_suppression();
    else if((binding==BIND_CROUCH||native_wheel_command(&xml_free_events,binding).event))
        dispatch_xml_free_wheel(binding);
    else if(binding==BIND_DOOR||binding==BIND_DOOR_SOLO)dispatch_door(binding);
    // Normal clicks own their cleanup. Rejected requests may return before
    // Hide; close only the original synthetic wheel, never a new context.
    dismiss_temporary_hotkey_wheel(binding,wheel,wp);
}



static bool toggle_autoexecution(unsigned code) {
    uintptr_t client = 0;
    if(code<1||code>4||!read_at(global_client,&client,sizeof client)||!client)return false;
    bool saved_own=own_autoexec;
    own_autoexec=true;
    // ExecuteGoCode's Shift branch tail-calls this command with the client and code.
    ((void (*)(void*,int))auto_toggle_current)((void*)client,(int)code);
    own_autoexec=saved_own;
    return true;
}

static void defaults_loaded(const DK2ML_Event *event,void *user) {
    (void)event;(void)user;defaults_reset(&auto_defaults);
    if (door_trace_enabled()) door_trace_reset();
    cancel_interaction();
    memset(door_retreats,0,sizeof door_retreats);
    protected_plan_client=protected_plan_map=0;atomic_store(&clear_all_requested,false);
    QOL_TRACE("Cursor Hotkeys: mission load; autoexecution defaults pending.");
}
static void saved_plan_loaded(DK2ML_Regs *regs,void *user) {
    (void)regs;(void)user;defaults_reset(&auto_defaults);
    cancel_interaction();
    protected_plan_client=protected_plan_map=0;atomic_store(&clear_all_requested,false);
    QOL_TRACE("Cursor Hotkeys: saved plan loaded; autoexecution defaults pending.");
}
static int observe_go_code(DK2ML_Regs *regs,void *user) {
    (void)user;
    if(!qol_editor_active()&&!own_autoexec)
        defaults_manual(&auto_defaults,(unsigned)DK2ML_Arg(regs,1));
    return DK2ML_CALL_ORIGINAL;
}
static void input_post(DK2ML_Regs *regs, void *user) {
    (void)regs; (void)user;
    if(qol_editor_active()){cancel_editor_hotkeys();return;}
    uint32_t clear_id=atomic_exchange(&clear_body_id,0);
    bool clear_all=atomic_exchange(&clear_all_requested,false);
    unsigned requests = qol_hotkeys_disabled ? 0 : autoexec_requests;
    if(qol_hotkeys_disabled){clear_id=0;clear_all=false;}
    autoexec_requests = 0;
    HWND window;
    state s = {0};
    uintptr_t client = 0, map = 0;
    uint32_t game_time = 0;
    const uintptr_t client_slot=global_client;
    const unsigned auto_mask_offset=0xfe2c0;
    if (!get_state(&s) ||
        !read_at(client_slot, &client, sizeof(client)) ||
        !read_at(client + 0x28, &map, sizeof(map)) ||
        !read_at(client + 8, &game_time, sizeof(game_time))) return;
    if (!s.playing || !map) {
        atomic_store(&clear_body_id,0);
        defaults_reset(&auto_defaults);
        return;
    }
    if (client != defaults_client || map != defaults_map || game_time < defaults_last_time)
        defaults_reset(&auto_defaults);
    defaults_client = client;
    defaults_map = map;
    defaults_last_time = game_time;
    if (!game_foreground(&window) || window != hooked_window ||
        s.wheel_open || s.other_panel) {atomic_store(&clear_body_id,0);return;}


    if(clear_all||clear_id)position_cancel_user_clear(clear_id,clear_all);
    if(clear_all){
        if(clear_every_plan(client,map)&&play_gui_click)play_gui_click();
    }else if(clear_id){
        if(clear_hovered_plan(clear_id,client)&&play_gui_click)play_gui_click();
    }

    if(atomic_exchange(&autoexecute_reapply,false))defaults_reset(&auto_defaults);
    if(requests&AUTOEXEC_ALL_REQUEST){
        uint32_t flags=0;
        if(!read_at(client+auto_mask_offset,&flags,sizeof(flags)))return;
        requests=autoexec_all_changes(flags);
        // Keep the mission preset from overwriting this explicit choice.
        for(unsigned code=1;code<=4;++code)defaults_manual(&auto_defaults,code);
    }
    for(unsigned code=1;code<=4;++code)
        if(requests&(1u<<(code-1)))defaults_manual(&auto_defaults,code);
    if (!auto_defaults.initialized) {
        uint32_t flags=0;
        if(!read_at(client+auto_mask_offset,&flags,sizeof(flags)))return;
        unsigned target=autoexecute_go_codes?15u:0u;
        unsigned missing=defaults_missing_for(&auto_defaults,flags,target);
        for(unsigned code=1;code<=4;++code)
            if(missing&(1u<<(code-1)))toggle_autoexecution(code);
        // Recheck on the next normal input update rather than counting a call as success.
        if(!missing) {
            defaults_observe_for(&auto_defaults,flags,target);
            if(auto_defaults.initialized)QOL_TRACE("Cursor Hotkeys: mission autoexecution defaults verified (mask=%x, manual=%x).",flags,auto_defaults.manual);
        }
    }
    for (unsigned code = 1; code <= 4; ++code)
        if (requests & (1u << (code - 1))) toggle_autoexecution(code);
}

#include "window_bridge.h"

static bool dismiss_wheel_on_mouse(HWND window, UINT message) {
    if(message==WM_KILLFOCUS || message==WM_CANCELMODE || message==WM_CAPTURECHANGED){
        wheel_dismiss_buttons=0;
        return false;
    }

    unsigned button;
    switch(message){
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
        button=message==WM_LBUTTONUP?1u:2u;
        if(!(wheel_dismiss_buttons&button))return false;
        wheel_dismiss_buttons&=~button;
        return true;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: button=1u; break;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK: button=2u; break;
    default: return false;
    }
    wheel_dismiss_buttons&=~button;
    // Native Alt+click is not a generic outside-click dismissal.
    if(button==1u&&(GetKeyState(VK_MENU)&0x8000))return false;
    HWND active;
    state s={0};
    if(!find_wheel_item_under_cursor || !api->GuiShow ||
        !game_foreground(&active) || active!=window || !get_state(&s) ||
        !s.playing || !s.wheel_open || s.other_panel ||
        find_wheel_item_under_cursor((const void*)s.manager,(void*)s.wheel))
        return false;

    // Let the game run the wheel's normal OnClose handlers. Consume the pair
    // so the dismissal does not also select a trooper or start a map order.
    wheel_dismiss_buttons|=button;
    api->GuiShow((void*)s.wheel,0);
    return true;
}

static LRESULT CALLBACK hotkey_proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    WNDPROC forward = original_proc;
    if(message==WM_KILLFOCUS||message==WM_CANCELMODE||message==WM_CAPTURECHANGED||
       message==WM_LBUTTONDOWN||message==WM_RBUTTONDOWN||message==WM_NCDESTROY)
        cancel_interaction();
    if(dismiss_wheel_on_mouse(window,message))return 0;
    if (message == autoexec_message) {
        HWND active;
        state s = {0};
        if (!qol_hotkeys_disabled && game_foreground(&active) && active == window &&
            get_state(&s) && s.playing && !s.wheel_open && !s.other_panel)
        {
            if (wp >= 1 && wp <= 4) autoexec_requests ^= 1u << (wp - 1);
            else if(wp==5)autoexec_requests^=AUTOEXEC_ALL_REQUEST;
        }
        return 0;
    }
    if (message == dispatch_message) {
        // Dispatch on the normal window thread and bypass our physical-key
        // interception. Recheck scope if focus or the wheel changed in between.
        HWND active;
        state s = {0};
        if (!qol_hotkeys_disabled && forward && game_foreground(&active) && active == window &&
            get_state(&s) && s.playing && s.wheel_open
            && !s.other_panel
        ) {
            LPARAM scan = (LPARAM)MapVirtualKeyW((UINT)wp, MAPVK_VK_TO_VSC) << 16;
            send_toggle_key(forward, window, WM_KEYDOWN, wp, scan | 1,(unsigned)wp);
            if(
                !
                !is_grenade_binding((unsigned)wp)&&wp!=BIND_DOOR&&wp!=BIND_DOOR_SOLO&&wp!=BIND_SUPPRESSION)
                CallWindowProcW(forward, window, WM_KEYUP, wp, scan | 0xc0000001u);
        }
        return 0;
    }
    if ((message == WM_KEYUP || message == WM_SYSKEYUP) && wp < 256 && swallowed[wp]) {
        swallowed[wp] = false;
        return 0;
    }
    if (!qol_hotkeys_disabled && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && wp < 256) {
        if (swallowed[wp]) return 0; // Ignore physical key repeat.
        unsigned action=binding_for((unsigned)wp);
        if(action==BIND_DEFAULT_INTERACTION){
            HWND active=NULL;state s={0};
            if(!(lp&((LPARAM)1<<30))){
                X_DIAG("X-DIAG key: Default Interaction pressed");
                if(!interaction_create)interaction_rejected("key","native binding unavailable");
                else if(!game_foreground(&active)||active!=window)interaction_rejected("key","game window not active");
                else if(!get_state(&s)||!s.playing||s.wheel_open||s.other_panel)
                    X_DIAG("X-DIAG key: invalid UI state playing=%d wheel=%d panel=%d",s.playing,s.wheel_open,s.other_panel);
                else if(position_request.active)interaction_rejected("key","position request active");
                else if((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON))&0x8000)
                    interaction_rejected("key","mouse button held");
                else if(queue_interaction(window)){
                    swallowed[wp]=true;return 0;
                }
                X_DIAG("X-DIAG key: forwarded to native WndProc");
            }
            // Never route X into the generic wheel opener. Outside its idle
            // controlled-hover scope, preserve the original game binding.
            return CallWindowProcW(forward,window,message,wp,lp);
        }
        if(action==QOL_CLEAR_ALL) {
            HWND active;state s={0};
            if(game_foreground(&active)&&active==window&&get_state(&s)&&s.playing&&
                !s.wheel_open&&!s.other_panel&&!pending&&
                !((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON))&0x8000)) {
                atomic_store(&clear_all_requested,true);swallowed[wp]=true;return 0;
            }
        }
        if((action>=QOL_AUTO_A&&action<QOL_AUTO_A+4)||action==QOL_AUTO_ALL) {
            HWND active;
            state s = {0};
            if (game_foreground(&active) && active == window &&
                get_state(&s) && s.playing && !s.wheel_open && !s.other_panel) {
                if (!(lp & ((LPARAM)1 << 30)) &&
                    PostMessageW(window, autoexec_message,
                        action==QOL_AUTO_ALL?5:action-QOL_AUTO_A+1,
                        0))
                    swallowed[wp] = true;
                return 0;
            }
        }
        if(action=='C') {
            HWND active;state s={0};
            if(game_foreground(&active)&&active==window&&get_state(&s)&&s.playing&&
                !s.wheel_open&&!s.other_panel&&!pending&&
                !((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON))&0x8000)) {
                uint32_t id=body_under_cursor();
                if(id){atomic_store(&clear_body_id,id);swallowed[wp]=true;return 0;}
            }
        }
        unsigned binding = binding_for((unsigned)wp);
        if(binding>=QOL_CLEAR_ALL)binding=0;
        HWND active;
        state s = {0};
        if (binding && game_foreground(&active) && active == window &&
            get_state(&s) && s.playing
            && !s.other_panel
        ) {
            if ((lp & ((LPARAM)1 << 30)) && (s.wheel_open || !s.other_panel)) return 0;
            // Resolve Shift+C before dispatch so releasing Shift cannot change
            // the selected action while the wheel is being opened.
            if (s.wheel_open && binding == BIND_CLEAR_PATH) {
                if (PostMessageW(window, dispatch_message, binding, 0)) swallowed[wp] = true;
                return 0;
            }
            if (s.wheel_open) {
                LPARAM scan=(LPARAM)MapVirtualKeyW(binding,MAPVK_VK_TO_VSC)<<16;
                send_toggle_key(bridge_direct,window,WM_KEYDOWN,binding,scan|1,binding);

                swallowed[wp]=true;return 0;
            }
            if (!s.other_panel &&
                !((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000)) {
                POINT point;
                RECT bounds;
                if (GetCursorPos(&point) && ScreenToClient(window, &point) &&
                    GetClientRect(window, &bounds) && PtInRect(&bounds, point)) {
                    AcquireSRWLockExclusive(&queue_lock);
                    if (!queued_key && !pending) {
                        queued_point = point;
                        queued_key = binding;
                    }
                    ReleaseSRWLockExclusive(&queue_lock);
                    swallowed[wp] = true;
                    return 0;
                }
            }
        }
    }
    // Old XML wheel shortcuts must not survive a remap. Canonical synthetic
    // dispatch above bypasses this physical-key filter.
    if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&wp<256){
        state old_scope={0};HWND active=NULL;
        bool xml_key=wp=='G'||wp=='R'||wp=='T'||wp=='V'||wp=='C'||wp=='J'||(wp>='1'&&wp<='4');
        if(xml_key&&game_foreground(&active)&&active==window&&get_state(&old_scope)&&old_scope.playing&&old_scope.wheel_open&&!old_scope.other_panel){swallowed[wp]=true;return 0;}
    }
    LRESULT result = CallWindowProcW(forward, window, message, wp, lp);
    if (message == WM_NCDESTROY) {
        // Restore the procedure while the original window still exists.
        hooked_window = NULL;
        original_proc = NULL;
    }
    return result;
}



static void on_present(void *runtime) {
    (void)runtime;
    HWND window = NULL;
    state s = {0};
    if (!game_foreground(&window)) {
        cancel_interaction();
        atomic_store(&native_button_request,0);
        pending = 0;
        AcquireSRWLockExclusive(&queue_lock);
        queued_key = 0;
        ReleaseSRWLockExclusive(&queue_lock);
        return;
    }
    hooked_window = window;
    if(qol_hotkeys_disabled){cancel_queued_hotkeys();return;}
    if (!get_state(&s)) return;
    if (!s.playing) {
        cancel_interaction();
        atomic_store(&native_button_request,0);
        pending = 0;
        AcquireSRWLockExclusive(&queue_lock);
        queued_key = 0;
        ReleaseSRWLockExclusive(&queue_lock);
        return;
    }
    ULONGLONG now = GetTickCount64();
    if (pending) {
        if (window != request_window) { pending = 0; return; }
        if (pending == 1 && s.wheel_open
            && !s.other_panel
        ) {
            if (!PostMessageW(window, dispatch_message, dispatch_key, 0)) {
                log_text(2, "DK2 Hotkeys v4: could not queue action key.");
                pending = 0;
                return;
            }
            pending = 2;
            deadline = now + 1500;
            return;
        }
        if (pending == 2 && !s.wheel_open) {
            QOL_TRACE("Cursor Hotkeys: wheel closed after action dispatch.");
            pending = 0;
            return;
        }
        if (now >= deadline) {
            atomic_store(&native_button_request,0);
            log_text(2, pending == 1 ?
                "DK2 Hotkeys v4: no wheel opened; no action sent." :
                "Cursor Hotkeys: action wheel stayed open; request timed out.");
            pending = 0;
        }
        return;
    }
    POINT point;
    unsigned key;
    AcquireSRWLockExclusive(&queue_lock);
    key = queued_key;
    point = queued_point;
    queued_key = 0;
    ReleaseSRWLockExclusive(&queue_lock);
    if (!key || s.wheel_open || s.other_panel) return;
    atomic_store(&native_button_request,0);
    LPARAM xy = MAKELPARAM(point.x, point.y);
    if (!PostMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, xy) ||
        !PostMessageW(window, WM_RBUTTONUP, 0, xy)) {
        log_text(2, "DK2 Hotkeys v4: could not queue right-click.");
        return;
    }
    dispatch_key = key;
    dispatch_point = point;
    request_window = window;
    pending = 1;
    deadline = now + 750;
    QOL_TRACE("Cursor Hotkeys: %c at cursor; waiting for wheel.",key==BIND_SUPPRESSION?'S':(key==BIND_FRAG||key==BIND_SMOKE)?'F':(key==BIND_DOOR||key==BIND_DOOR_SOLO)?'O':(char)key);
}


#include "pie_right_drag.h"

static int window_pre(DK2ML_Regs *regs, void *user) {
    (void)user;
    if(qol_capture_key((unsigned)DK2ML_Arg(regs,1),(unsigned)DK2ML_Arg(regs,2))){cancel_interaction();regs->rax=0;return DK2ML_SKIP_ORIGINAL;}
    if(qol_editor_active()){
        /* Physical editor input must reach the native WndProc unchanged.
           Consume only our own queued private messages. */
        memset(swallowed,0,sizeof swallowed);
        wheel_dismiss_buttons=0;
        UINT message=(UINT)DK2ML_Arg(regs,1);
        if((HWND)(uintptr_t)DK2ML_Arg(regs,0)==hooked_window){
            if(message==dispatch_message||message==autoexec_message){regs->rax=0;return DK2ML_SKIP_ORIGINAL;}
            if(message==WM_NCDESTROY){hooked_window=NULL;original_proc=NULL;}
        }
        return DK2ML_CALL_ORIGINAL;
    }
    if (forwarding_window ||
        (HWND)(uintptr_t)DK2ML_Arg(regs, 0) != hooked_window) return DK2ML_CALL_ORIGINAL;
    current_message = (UINT)DK2ML_Arg(regs, 1);
    pie_input_message(current_message);
    current_wp = (WPARAM)DK2ML_Arg(regs, 2);
    current_lp = (LPARAM)DK2ML_Arg(regs, 3);
    window_forwarded = false;
    LRESULT result = hotkey_proc(hooked_window, current_message, current_wp, current_lp);
    if (window_forwarded) return DK2ML_CALL_ORIGINAL;
    regs->rax = (uint64_t)result;
    return DK2ML_SKIP_ORIGINAL;
}
static bool install_window_bridge(void) {
    native_window_proc = (WNDPROC)api->ResolveSymbol("WndProc");
    if (!native_window_proc) return false;
    if((uintptr_t)native_window_proc!=image+0x26cea0)return false;
    original_proc = bridge_forward;
    return api->CreateSafeHook((void *)native_window_proc, window_pre, NULL, NULL) == DK2ML_OK &&
        api->EnableHook((void *)native_window_proc) == DK2ML_OK;
}

static void frame(const DK2ML_Event *event, void *user) {
    (void)event; (void)user;
    on_present(NULL);
}
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API *loader, const DK2ML_PluginInfo *info) {
    (void)info;
    api=loader;
    if(!qol_select_115(loader,&image))return 1;
    wheel_origin_offset=api->GetFieldOffset("GUI::Item","m_localOrigin");
    grenade_door_type=(uintptr_t)api->ResolveSymbol("Door_Client::GetType");
    grenade_window_type=(uintptr_t)api->ResolveSymbol("Window_Client::GetType");
    grenade_facing_available=(grenade_door_type||grenade_window_type)&&
        api->GetFieldOffset("GUI::Item","m_userData")==848&&
        api->GetFieldOffset("ActionWP_Client","m_action")==496&&
        api->GetFieldOffset("sActionWP","targetId")==4&&
        api->GetFieldOffset("Entity_Common","m_id")==16&&
        api->GetFieldOffset("Entity_Common","m_origin")==108&&
        api->GetFieldOffset("Entity_Common","m_forward")==144&&api->GetTypeSize("Vector3")==12;
    {
        {
            if((uintptr_t)api->ResolveSymbol("g_pGameInput")!=image+0x10e4870||
               (uintptr_t)api->ResolveSymbol("g_pGameGUI")!=image+0x10e2fa8||
               (uintptr_t)api->ResolveSymbol("g_pGUIManager")!=image+0x10e2300||
               api->GetFieldOffset("GameClient","m_autoGoCodes")!=0xfe2c0||
               api->GetFieldOffset("Human_Client","m_ownerMask")!=0x32c||
               api->GetFieldOffset("Human_Client","m_isControlable")!=0x333||
               api->GetFieldOffset("Entity_Common","m_id")!=0x10||
               api->GetFieldOffset("Entity_Common","m_minWorld")!=208||
               api->GetFieldOffset("Entity_Common","m_maxWorld")!=220||
               api->GetFieldOffset("GameCommon","m_pMap")!=0x28||
               api->GetFieldOffset("GameCommon","m_gameTime")!=8||
               api->GetFieldOffset("Camera","m_actualPos")!=24||
               api->GetFieldOffset("Camera","m_matView")!=48)return 1;
            if(image==(uintptr_t)GetModuleHandleW(NULL)){
                IMAGE_DOS_HEADER dos;IMAGE_NT_HEADERS64 nt;
                static const unsigned char save_call_115[]={0xe8,0xac,0x70,0x05,0x00};
                unsigned char check[sizeof save_call_115];
                if(!read_at(image,&dos,sizeof dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||
                   !read_at(image+dos.e_lfanew,&nt,sizeof nt)||nt.Signature!=IMAGE_NT_SIGNATURE||
                   nt.FileHeader.TimeDateStamp!=0x6b2bada8||nt.OptionalHeader.SizeOfImage!=0x1586000||
                   !read_at(image+0x1a363f,check,sizeof check)||memcmp(check,save_call_115,sizeof check))return 1;
            }
        }
        if(!resolve_basic_hotkeys()){
            api->Log("Cursor Hotkeys: waypoint menu or input layout unavailable.");
            return 1;
        }
        if(!resolve_go_code_toggle()||!resolve_action_toggle())return 1;
        if(!resolve_xml_free_wheel()){
            api->Log("Cursor Hotkeys: XML-free wheel event contract unavailable.");
            return 1;
        }
        int64_t clicked=0;
        if(api->GetEnumValue("GUI::Events::eEventType","GUI_GAME_WAYPOINT_CLICKED",&clicked)!=DK2ML_OK||clicked!=82||
            api->GetFieldOffset("GUI::Item","m_eventProperties")!=168||
            api->GetFieldOffset("GUI::Item","m_bAcceptInput")!=144||
            api->GetFieldOffset("GUI::sAction","eventId")!=40||api->GetTypeSize("GUI::sAction")!=80||
            api->GetFieldOffset("Human_Client","m_inventory")!=1072||
            api->GetTypeSize("Equipment_Client")!=88)return 1;
        wheel_clicked_event=(unsigned)clicked;
        human_type=(uintptr_t)api->ResolveSymbol("Human_Client::GetType");
        npc_plan_server_slot=npc_plan_server_type=0;
        {
            uintptr_t slot=(uintptr_t)api->ResolveSymbol("g_pGameServer");
            uintptr_t type=(uintptr_t)api->ResolveSymbol("Human_Server::GetType");
            if(slot==image+0x1110df8&&type==image+0x2dbda0){
                npc_plan_server_slot=slot;npc_plan_server_type=type;
            }
        }
        hovered_human_fn=(uintptr_t)api->ResolveSymbol("GameInput::GetHoveredHuman");
        delete_path_fn=(uintptr_t)api->ResolveSymbol("Human_Client::DeletePathFromIndexOnward");
        remove_visuals_fn=(uintptr_t)api->ResolveSymbol("ActionWP_Client::RemoveVisuals");
        net_event_fn=(uintptr_t)api->ResolveSymbol("Entity_Common::Net_AddReliableEvent");
        write_bits_fn=(uintptr_t)api->ResolveSymbol("BitPacker::WriteBits");
        write_varuint_fn=(uintptr_t)api->ResolveSymbol("BitPacker::WriteVarUInt");
        if(human_type!=image+0xb32d0||hovered_human_fn!=image+0x14c430||
            delete_path_fn!=image+0xc2e30||remove_visuals_fn!=image+0xa31f0||
            net_event_fn!=image+0x226390||write_bits_fn!=image+0x2512a0||write_varuint_fn!=image+0x251950||
            api->GetFieldOffset("Human_Client","m_path")!=3472||
            api->GetFieldOffset("GameClient","m_savedPlan")!=0x7e280||
            api->GetFieldOffset("GameClient","m_savedPlanSize")!=0xfe280||
            api->GetFieldOffset("GameClient","m_camera")!=0x107294||
            api->GetFieldOffset("Camera","m_matProjection")!=180)return 1;
        void *click=api->ResolveSymbol("PlayGUIClicked");
        if(click)play_gui_click=(void (*)(void))click;
        // Anchor the internal autoexecution command to the verified Shift branch.
        static const unsigned char shift_branch_115[]={0xe9,0xfe,0x14,0x00,0x00};
        auto_toggle_current=(uintptr_t)api->ResolveSymbol("GameClient::ToggleAutoGo");
        void *auto_toggle=(void*)auto_toggle_current;
        if(global_client!=image+0x110ede0||
            (auto_toggle_current!=image+0x1a84b0)||
            (uintptr_t)api->ResolveSymbol("GameClient::ExecuteGoCode")!=image+0x1a6f90||
            (image==(uintptr_t)GetModuleHandleW(NULL)&&memcmp((void*)(image+0x1a6fad),shift_branch_115,sizeof shift_branch_115)))return 1;
        // Keep the tested core usable even if an experimental binding fails.
        if(configure(loader,QOL_HOTKEY_MUTE_LABEL,"Mutes QOL keyboard shortcuts, including game speed shortcuts, while preserving your bindings.",&qol_hotkeys_disabled)||
            !configure_door_settings()||
            !configure_grenade_diagnostics()||
            !init_door_sequence()||

            api->CreateSafeHook(auto_toggle,observe_go_code,NULL,NULL)!=DK2ML_OK||
            api->EnableHook(auto_toggle)!=DK2ML_OK||
            !hook_named("GameInput::CheckKeyboardEvents",0x1419b0,NULL,input_post)||
            !hook_named("GameInput::Update",0x144800,NULL,button_input_post)||
            api->GetEnumValue("GameGUI::eOpenWaypointsType","OPEN_WAYPOINTS_PATH",&grenade_path_page)!=DK2ML_OK||
            !hook_named("GameGUI::OpenWaypointMenu",0x110bf0,capture_grenade_wheel_target,NULL)||
            !hook_named("SavedPlan::Save",0x1fa6f0,preserve_plan_save,NULL)||
            !hook_named("SavedPlan::Load",0x1fb2a0,NULL,saved_plan_loaded)||
            api->Subscribe(DK2ML_EVENT_MAP_LOADED,defaults_loaded,NULL)!=DK2ML_OK||
            !install_window_bridge()||
            api->Subscribe(DK2ML_EVENT_FRAME,frame,NULL)!=DK2ML_OK||
            !configure_pie_right_drag())return 1;
        {
            position_only_available=init_position_only();
            if(!position_only_available)
                api->Log("Automated door opening unavailable: binding or layout guard failed.");
            const char *interaction_error=init_default_interaction();
            if(interaction_error)
                api->Log("Default Interaction unavailable: %s.",interaction_error);
            else if(!configure_interaction_diagnostics())
                atomic_store(&interaction_diagnostics_enabled,false);
        }
        return 0;
    }
}

#ifndef R5K_DEFAULT_INTERACTION_H
#define R5K_DEFAULT_INTERACTION_H
// Use the native idle hover preview and standalone main-path request.
// Empty body previews can also use the target lookup mode used by the wheel.
#include "door_query.h"
static bool interaction_diagnostics_option;
static _Atomic bool interaction_diagnostics_enabled;

#define X_DIAG(...) do { \
    if (atomic_load_explicit(&interaction_diagnostics_enabled, memory_order_relaxed)) \
        api->Log(__VA_ARGS__); \
} while (0)

static void interaction_diagnostics_changed(const DK2ML_Option *option, void *user) {
    (void)option;
    (void)user;
    atomic_store_explicit(&interaction_diagnostics_enabled, interaction_diagnostics_option, memory_order_relaxed);
    if (settings_path[0])
        WritePrivateProfileStringW(L"Diagnostics", L"DefaultInteraction",
            interaction_diagnostics_option ? L"1" : L"0", settings_path);
}

static bool configure_interaction_diagnostics(void) {
    interaction_diagnostics_option = settings_path[0] &&
        GetPrivateProfileIntW(L"Diagnostics", L"DefaultInteraction", 0, settings_path) != 0;
    atomic_store_explicit(&interaction_diagnostics_enabled, interaction_diagnostics_option, memory_order_relaxed);
    const DK2ML_Option option = {
        .structSize = sizeof(option), .type = DK2ML_OPTION_BOOL,
        .label = "Log Default Interaction diagnostics",
        .tooltip = "Record Default Interaction (X) attempts and rejection reasons in dk2ml.log.",
        .value = &interaction_diagnostics_option,
        .onChange = interaction_diagnostics_changed
    };
#ifdef R5K_QOL_UI
    return qol_collect_diagnostic_option(&option) == DK2ML_OK;
#else
    return api->AddOption(&option) == DK2ML_OK;
#endif
}

static uintptr_t interaction_input_slot,interaction_preview_slot;
static uintptr_t interaction_hover_origin,interaction_hover_index;
static bool (*interaction_build)(void *,const void *,float *,int);
static void (*interaction_create)(void *);
static void (*interaction_delete)(void *);
static void (*interaction_default)(const void *,const void *,const float *,
    uint32_t *,uint32_t *,float *,float *,bool *);
static bool (*interaction_can_control)(const void *);
static DoorQueryFn interaction_query;
static uintptr_t interaction_waypoint_list;

static bool interaction_matches_original_creation(HMODULE game, uintptr_t rva) {
    static const unsigned char expected[] = {
        0x48,0x8b,0xc4,0x55,0x53,0x48,0x8d,0x68,0xa1,0x48,0x81,0xec,0xb8,0,0,0
    };
    wchar_t path[32768];
    const DWORD capacity = sizeof path / sizeof *path;
    DWORD length = GetModuleFileNameW(game, path, capacity);
    if (!length || length >= capacity) return false;

    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return false;

    HANDLE mapping = CreateFileMappingW(file, NULL, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, NULL);
    CloseHandle(file);
    if (!mapping) return false;

    uintptr_t original = (uintptr_t)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    CloseHandle(mapping);
    if (!original) return false;

    unsigned char actual[sizeof expected];
    bool matches = qol115_mapped_identity(original, &qol115) &&
        rva <= qol115.image_size - sizeof expected &&
        read_at(original + rva, actual, sizeof actual) &&
        memcmp(actual, expected, sizeof actual) == 0;
    UnmapViewOfFile((void *)original);
    return matches;
}

static const char *init_default_interaction(void) {
    const uintptr_t create_rva = 0xa2410;

    uintptr_t input=(uintptr_t)api->ResolveSymbol("g_pGameInput");
    uintptr_t preview=(uintptr_t)api->ResolveSymbol("ActionWP_Client::s_potential");
    uintptr_t build=(uintptr_t)api->ResolveSymbol("GameInput::UpdatePotentialActionWaypoint");
    uintptr_t create=(uintptr_t)api->ResolveSymbol("ActionWP_Client::RequestActionWaypointCreation");
    uintptr_t remove=(uintptr_t)api->ResolveSymbol("ActionWP_Client::OnDelete");
    uintptr_t resolve=(uintptr_t)api->ResolveSymbol("ActionWP_Client::GetDefaultAction");
    uintptr_t query=(uintptr_t)api->ResolveSymbol("ActionWP_Client::GetClosestInteractibleTarget");
    uintptr_t control=(uintptr_t)api->ResolveSymbol("ActionWP_Client::Net_CanLocalClientControl");
    if(input!=image+0x10e4870||global_client!=image+0x110ede0||
       preview!=image+0x10e20c0||build!=image+0x145380||create!=image+create_rva||
       remove!=image+0xa1830||resolve!=image+0x9fad0||control!=image+0xa6ec0||
       (uintptr_t)change_waypoint_action!=image+0xa18b0||
       human_type!=image+0xb32d0||waypoint_type!=image+0x9d400||
       hovered_human_fn!=image+0x14c430)return "native symbol binding mismatch";
    if(api->GetTypeSize("sActionWP")!=84||
       api->GetFieldOffset("ActionWP_Client","m_action")!=0x1f0||
       api->GetFieldOffset("sActionWP","ownerId")!=48||
       api->GetFieldOffset("sActionWP","gocode")!=56||
       api->GetFieldOffset("Human_Client","m_path")!=0xd90||
       api->GetFieldOffset("GameCommon","m_entityPool")!=0x2e8)return "native structure layout mismatch";
    HMODULE game = GetModuleHandleW(NULL);
    if(image==(uintptr_t)game){
        static const unsigned char control_bytes[]={0x40,0x53,0x48,0x83,0xec,0x20,0x8b,0x91,0x20,0x02,0x00,0x00};
        unsigned char actual[12];
        if(!read_at(control,actual,sizeof actual)||memcmp(actual,control_bytes,sizeof actual))
            return "local-control entry mismatch";
        // Earlier plugins can hook creation. Verify the original bytes on disk
        // and keep calling the live entry so its registered hooks still run.
        if(!interaction_matches_original_creation(game,create_rva))
            return "original waypoint creation entry could not be verified";
        {
            static const unsigned char hover_leas[]={0x48,0x8d,0x05,0xa2,0x52,0x34,0x01,0x48,0x89,0x44,0x24,0x28,0x4c,0x8d,0x0d,0xd6,0xc3,0x34,0x01};
            static const unsigned char hover_reads[]={0xf2,0x0f,0x10,0x05,0x09,0xc3,0x34,0x01,0x48,0x8b,0xd6,0x8b,0x05,0x08,0xc3,0x34,0x01,0x44,0x8b,0x0d,0xb9,0x51,0x34,0x01};
            unsigned char check[sizeof hover_reads];
            if(!read_at(image+0x144ef7,check,sizeof hover_leas)||memcmp(check,hover_leas,sizeof hover_leas)||
               !read_at(image+0x144fcf,check,sizeof hover_reads)||memcmp(check,hover_reads,sizeof hover_reads))
                return "hover preview layout mismatch";
        }
    }
    interaction_query=query==image+0xa6f30?(DoorQueryFn)query:NULL;
    interaction_waypoint_list=image+0x8b5e18;
    interaction_input_slot=input;interaction_preview_slot=preview;
    interaction_hover_origin=image+0x14912e0;interaction_hover_index=image+0x148a1a0;
    interaction_build=(bool (*)(void *,const void *,float *,int))build;
    interaction_create=(void (*)(void *))create;
    interaction_delete=(void (*)(void *))remove;
    interaction_default=(void (*)(const void *,const void *,const float *,uint32_t *,uint32_t *,float *,float *,bool *))resolve;
    interaction_can_control=(bool (*)(const void *))control;
    return NULL;
}
static bool interaction_entity(uintptr_t client,uint32_t id,uintptr_t *entity) {
    uint32_t actual=0;
    return id&&id<waypoint_pool_limit&&
        read_at(client+0x2e8+(uintptr_t)id*8,entity,8)&&*entity&&
        read_at(*entity+0x10,&actual,4)&&actual==id;
}
static bool interaction_type(uintptr_t entity,uintptr_t expected) {
    uintptr_t table=0,type=0;
    return entity&&expected&&read_at(entity,&table,8)&&table&&
        read_at(table+8,&type,8)&&type==expected;
}
static bool interaction_human(uintptr_t human) {
    float health=0;
    return interaction_type(human,human_type)&&
        read_at(human+0x28,&health,4)&&isfinite(health)&&health>0;
}
static bool interaction_finite(const float p[3]){
    return isfinite(p[0])&&isfinite(p[1])&&isfinite(p[2]);
}
typedef struct {
    uintptr_t input,client,map,human,raw;
    uint32_t owner,raw_id;
} InteractionHover;
typedef struct {
    uint32_t action,target,equipment,owner,go_code;
    float origin[3];
    int index;
} InteractionRecord;
static bool interaction_record(uintptr_t wp,InteractionRecord *out){
    InteractionRecord rec={0};uintptr_t link=0;
    if(!interaction_type(wp,waypoint_type)||
       !read_at(wp+0x1d0,&link,8)||!link||link==wp+0x1d0||
       !read_at(wp+0x1f0,&rec.action,4)||!read_at(wp+0x1f4,&rec.target,4)||
       !read_at(wp+0x21c,&rec.equipment,4)||!read_at(wp+0x220,&rec.owner,4)||
       !read_at(wp+0x228,&rec.go_code,4)||!read_at(wp+0x22c,rec.origin,12)||
       !read_at(wp+0x238,&rec.index,4)||!interaction_finite(rec.origin))return false;
    *out=rec;return true;
}
static bool interaction_main_index(uintptr_t human,int index,bool body){
    int mode=0,first=-1,count=-1;
    if(!read_at(human+0xd84,&mode,4)||mode==2||
       !read_at(human+0xda4,&first,4)||!read_at(human+0xdc8,&count,4)||
       count<0||count>8192||index<0)return false;
    // The native body menu uses the zero anchor even without a drawn path.
    if(body&&index==0)return true;
    return first>=0&&first<=count&&index>=first&&index<count;
}
/* Temporary diagnostic build for #39: emit only on X requests, never per frame. */
static bool interaction_rejected(const char *stage,const char *reason){
    X_DIAG("X-DIAG %s: %s",stage,reason);
    return false;
}
static bool interaction_read_hover(InteractionHover *out){
    InteractionHover c={0};uintptr_t checked=0;int capture=-1,mode=0;
    if(!interaction_create||!interaction_build||!interaction_delete||
       !interaction_default||!interaction_can_control||!hovered_human_fn)
        return interaction_rejected("hover","native bindings unavailable");
    if(!read_at(interaction_input_slot,&c.input,8)||!c.input)
        return interaction_rejected("hover","game input unavailable");
    if(!read_at(c.input+0x130,&capture,4)||capture!=0){
        X_DIAG("X-DIAG hover: input capture=%d",capture);return false;
    }
    if(!read_at(global_client,&c.client,8)||!c.client||
       !read_at(c.client+0x28,&c.map,8)||!c.map)
        return interaction_rejected("hover","client or map unavailable");
    if(!read_at(c.input+0xc,&c.raw_id,4)||
       !interaction_entity(c.client,c.raw_id,&c.raw)){
        X_DIAG("X-DIAG hover: invalid hovered entity id=%u",c.raw_id);return false;
    }
    c.human=((uintptr_t (*)(void))hovered_human_fn)();
    if(!interaction_human(c.human)||!owned_human(c.human,c.client,&c.owner,true)||
       !interaction_entity(c.client,c.owner,&checked)||checked!=c.human){
        X_DIAG("X-DIAG hover: no eligible controlled trooper, raw=%u owner=%u",c.raw_id,c.owner);return false;
    }
    if(!read_at(c.human+0xd84,&mode,4)||mode==2)
        return interaction_rejected("hover","invalid path mode");
    *out=c;return true;
}
static bool interaction_same_hover(const InteractionHover *a,const InteractionHover *b){
    return a->input==b->input&&a->client==b->client&&a->map==b->map&&
        a->human==b->human&&a->raw==b->raw&&a->owner==b->owner&&a->raw_id==b->raw_id;
}
static bool interaction_matches_default(const InteractionHover *hover,const InteractionRecord *rec){
    uintptr_t target=0;
    uint32_t action=0,equipment=0;float direction[3]={0},position[3]={0};bool automatic=false;
    if(!rec->action||!interaction_entity(hover->client,rec->target,&target))
        return interaction_rejected("toggle","existing action or target invalid");
    interaction_default((const void *)hover->human,(const void *)target,rec->origin,
        &action,&equipment,direction,position,&automatic);
    // The automatic-placement flag belongs to Path::AddToPath; X is a
    // standalone explicit order. Match the complete stored native tuple.
    if(action!=rec->action||equipment!=rec->equipment)
        X_DIAG("X-DIAG toggle: target=%u existing action=%u equipment=%u default action=%u equipment=%u",
                 rec->target,rec->action,rec->equipment,action,equipment);
    return action==rec->action&&equipment==rec->equipment;
}
static bool interaction_same_anchor(const float a[3],const float b[3]){
    return fabsf(a[0]-b[0])<=0.02f&&fabsf(a[2]-b[2])<=0.02f;
}
static bool interaction_preview_record(const InteractionHover *hover,int index,bool body,
    uintptr_t *preview,InteractionRecord *rec){
    return read_at(interaction_preview_slot,preview,8)&&*preview&&
        interaction_record(*preview,rec)&&rec->owner==hover->owner&&rec->index==index&&
        interaction_main_index(hover->human,rec->index,body);
}
// Use the same native list as the target lookup. Fail closed if its links
// cannot be read. The current preview also lives in this list.
static bool interaction_can_add_body_order(uintptr_t preview,uint32_t owner,uint32_t target,uint32_t action){
    uintptr_t link=0;
    if(!read_at(interaction_waypoint_list+8,&link,8))return false;
    for(unsigned count=0;link&&link!=interaction_waypoint_list&&count<waypoint_pool_limit;++count){
        uintptr_t waypoint=0;
        if(!read_at(link+0x18,&waypoint,8)||!waypoint)return false;
        if(waypoint!=preview){
            uint32_t existing_action=0,existing_target=0,existing_owner=0;
            if(!read_at(waypoint+0x1f0,&existing_action,4)||
               !read_at(waypoint+0x1f4,&existing_target,4)||
               !read_at(waypoint+0x220,&existing_owner,4))return false;
            if(existing_owner==owner&&existing_target==target&&existing_action==action)return false;
        }
        if(!read_at(link+8,&link,8))return false;
    }
    return link==interaction_waypoint_list||!link;
}

static bool interaction_try_body_order(const InteractionHover *hover,uintptr_t preview,const InteractionRecord *rec){
    if(!interaction_query||!interaction_can_control((const void *)preview))return false;
    DoorQueryResult result={0};
    uint32_t target=door_query_candidate(interaction_query,(void *)hover->human,false,
        rec->origin[0],rec->origin[1],rec->origin[2],&result);
    X_DIAG("X-DIAG body lookup: owner=%u action=%u target=%u",hover->owner,result.action,target);
    // 33 is the native Free Hostage action. Keep other defaults on the idle path.
    const uint32_t free_hostage=33;
    uintptr_t entity=0;
    if(result.action!=free_hostage||!interaction_entity(hover->client,target,&entity)||
       !interaction_can_add_body_order(preview,hover->owner,target,result.action))return false;
    for(unsigned i=0;i<6;++i)if(!isfinite(result.vectors[i]))return false;
    if(!interaction_finite(result.direction))return false;

    unsigned char saved[84],payload[84];
    if(!read_at(preview+0x1f0,saved,sizeof saved))return false;
    memcpy(payload,saved,sizeof payload);
    memcpy(payload,&result.action,4);
    memcpy(payload+4,&target,4);
    memcpy(payload+8,result.direction,sizeof result.direction);
    memcpy(payload+20,result.vectors,sizeof result.vectors);
    memcpy(payload+44,&result.inventory,4);
    memcpy((void *)(preview+0x1f0),payload,sizeof payload);
    interaction_create((void *)preview);
    memcpy((void *)(preview+0x1f0),saved,sizeof saved);
    X_DIAG("X-DIAG body dispatch: Free Hostage request called (target=%u owner=%u)",target,hover->owner);
    if(play_gui_click)play_gui_click();
    return true;
}

static void interaction_apply(const InteractionHover *hover,bool body){
    uintptr_t preview=0,target=0;InteractionRecord rec={0};
    if(!read_at(interaction_preview_slot,&preview,8)){
        interaction_rejected("apply","could not read native preview");return;
    }
    if(hover->raw!=preview&&interaction_type(hover->raw,waypoint_type)){
        // A committed action under the cursor takes precedence over any ghost.
        if(!interaction_record(hover->raw,&rec)||rec.owner!=hover->owner||
           !interaction_main_index(hover->human,rec.index,rec.index==0)||
           !interaction_can_control((const void *)hover->raw)){
            X_DIAG("X-DIAG apply: existing waypoint rejected, raw=%u expected owner=%u actual owner=%u index=%d",
                     hover->raw_id,hover->owner,rec.owner,rec.index);return;
        }
        if(rec.action){
            if(!interaction_matches_default(hover,&rec)){
                return;
            }
            X_DIAG("X-DIAG dispatch: remove action=%u target=%u owner=%u index=%d goCode=%u equipment=%u",
                     rec.action,rec.target,rec.owner,rec.index,rec.go_code,rec.equipment);
            if(rec.go_code)change_waypoint_action((void *)hover->raw,0,0,0);
            else interaction_delete((void *)hover->raw);
            if(play_gui_click)play_gui_click();
            return;
        }
        // An existing code-only marker is not a new path hover. Leave it
        // untouched until native combination behavior has been verified.
        interaction_rejected("apply","existing go-code-only waypoint");return;
    }
    int index=0;float anchor[3]={0};
    if(body){
        // The trooper's hit area can overlap a path point. Honor an offered
        // action on the current native path preview before using the body anchor.
        int path_index=0;float path_anchor[3]={0};InteractionRecord path={0};
        if(read_at(interaction_hover_index,&path_index,4)&&path_index>0&&
           read_at(interaction_hover_origin,path_anchor,12)&&interaction_finite(path_anchor)&&
           interaction_preview_record(hover,path_index,false,&preview,&path)&&
           interaction_same_anchor(path.origin,path_anchor)&&path.action&&
           interaction_entity(hover->client,path.target,&target)&&
           interaction_can_control((const void *)preview)){
            body=false;
        }
    }
    if(body){
        if(hover->raw!=hover->human||!read_at(hover->human+108,anchor,12)){
            interaction_rejected("apply","invalid body anchor");return;
        }
    }else if(!read_at(interaction_hover_origin,anchor,12)||
             !read_at(interaction_hover_index,&index,4)){
        interaction_rejected("apply","could not read path anchor");return;
    }
    if(!interaction_finite(anchor)||!interaction_main_index(hover->human,index,body)){
        X_DIAG("X-DIAG apply: invalid anchor, owner=%u index=%d body=%d",hover->owner,index,body);
        return;
    }
    // Prefer the preview just refreshed by the native idle update. Rebuild
    // only for a valid current anchor whose preview does not match.
    if(!interaction_preview_record(hover,index,body,&preview,&rec)||
       !interaction_same_anchor(rec.origin,anchor)){
        float copy[3];memcpy(copy,anchor,sizeof copy);
        const void *entity=(const void *)(body||hover->raw==preview?hover->human:hover->raw);
        X_DIAG("X-DIAG preview: rebuild owner=%u raw=%u index=%d body=%d",hover->owner,hover->raw_id,index,body);
        if(!interaction_build((void *)hover->input,entity,copy,index)){
            interaction_rejected("preview","native preview build returned false");return;
        }
        if(!interaction_preview_record(hover,index,body,&preview,&rec)){
            interaction_rejected("preview","rebuilt preview missing or mismatched");return;
        }
    }
    X_DIAG("X-DIAG preview: owner=%u raw=%u index=%d action=%u target=%u equipment=%u goCode=%u body=%d",
             rec.owner,hover->raw_id,rec.index,rec.action,rec.target,rec.equipment,rec.go_code,body);
    if(!rec.action){
        if(!body||!interaction_try_body_order(hover,preview,&rec))
            interaction_rejected("apply","no offered action");
        return;
    }
    if(!interaction_entity(hover->client,rec.target,&target)){
        interaction_rejected("apply","offered target missing");return;
    }
    if(!interaction_can_control((const void *)preview)){
        interaction_rejected("apply","native local-control check failed");return;
    }
    // The exact singleton's full native 84-byte payload remains untouched.
    // Standalone event 34 sends the main-path branch bit. No path-edit event.
    interaction_create((void *)preview);
    X_DIAG("X-DIAG dispatch: native creation request called (action=%u target=%u owner=%u)",rec.action,rec.target,rec.owner);
    if(play_gui_click)play_gui_click();
}
typedef struct {InteractionHover hover;POINT point;} InteractionRequest;
static InteractionRequest interaction_pending;
static void cancel_interaction(void){
    AcquireSRWLockExclusive(&queue_lock);
    bool had_request=interaction_pending.hover.input!=0;
    memset(&interaction_pending,0,sizeof interaction_pending);
    ReleaseSRWLockExclusive(&queue_lock);
    if(had_request)interaction_rejected("queue","pending request cancelled");
}
static bool queue_interaction(HWND window){
    InteractionRequest request={0};RECT bounds;
    if(!GetCursorPos(&request.point)||!ScreenToClient(window,&request.point)||
       !GetClientRect(window,&bounds)||!PtInRect(&bounds,request.point))
        return interaction_rejected("queue","cursor outside client area or unavailable");
    if(!interaction_read_hover(&request.hover))return false;
    AcquireSRWLockExclusive(&queue_lock);
    bool accepted=!interaction_pending.hover.input&&!queued_key&&!pending&&!atomic_load(&native_button_request);
    if(accepted)interaction_pending=request;
    ReleaseSRWLockExclusive(&queue_lock);
    if(accepted)
        X_DIAG("X-DIAG queue: accepted owner=%u raw=%u",request.hover.owner,request.hover.raw_id);
    else interaction_rejected("queue","another hotkey request is pending");
    return true;
}
static void interaction_post(void){
    InteractionRequest request={0};
    AcquireSRWLockExclusive(&queue_lock);
    request=interaction_pending;memset(&interaction_pending,0,sizeof interaction_pending);
    ReleaseSRWLockExclusive(&queue_lock);
    if(!request.hover.input)return;
    HWND window=NULL;state s={0};POINT point;InteractionHover live={0};
    if(qol_hotkeys_disabled||!game_foreground(&window)||window!=hooked_window){
        interaction_rejected("post","disabled or game window changed");return;
    }
    if(!get_state(&s)||!s.playing||s.wheel_open||s.other_panel){
        X_DIAG("X-DIAG post: invalid UI state playing=%d wheel=%d panel=%d",s.playing,s.wheel_open,s.other_panel);return;
    }
    if(position_request.active||pending||atomic_load(&native_button_request)){
        interaction_rejected("post","another hotkey request became active");return;
    }
    if((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON))&0x8000){
        interaction_rejected("post","mouse button held");return;
    }
    if(!GetCursorPos(&point)||!ScreenToClient(window,&point)){
        interaction_rejected("post","cursor unavailable");return;
    }
    if(point.x!=request.point.x||point.y!=request.point.y){
        X_DIAG("X-DIAG post: cursor moved (%ld,%ld) -> (%ld,%ld)",
                 request.point.x,request.point.y,point.x,point.y);return;
    }
    if(!interaction_read_hover(&live))return;
    if(!interaction_same_hover(&request.hover,&live)){
        X_DIAG("X-DIAG post: hover changed owner=%u->%u raw=%u->%u",
                 request.hover.owner,live.owner,request.hover.raw_id,live.raw_id);return;
    }
    bool body=live.raw==live.human&&cursor_hits_body(live.client,live.human);
    interaction_apply(&live,body);
}
#endif

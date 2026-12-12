#ifndef R5K_DEFAULT_INTERACTION_H
#define R5K_DEFAULT_INTERACTION_H
// 114-B: use the same staged native wheel as the other contextual hotkeys.
// Resolve the default for its own target and snapped waypoint position.
static uintptr_t interaction_preview_slot;
static void (*interaction_default)(const void *,const void *,const float *,
    uint32_t *,uint32_t *,float *,float *,bool *);
static bool (*interaction_can_control)(const void *);

static bool init_default_interaction(void) {
    if(!hotkeys_114||!qol_build_114b)return false;
    uintptr_t preview=(uintptr_t)api->ResolveSymbol("ActionWP_Client::s_potential");
    uintptr_t resolve=(uintptr_t)api->ResolveSymbol("ActionWP_Client::GetDefaultAction");
    uintptr_t control=(uintptr_t)api->ResolveSymbol("ActionWP_Client::Net_CanLocalClientControl");
    if(preview!=image+0x100cf58||resolve!=image+0x997c0||control!=image+0x9ff70||
       human_type_113!=image+0xaa3b0||api->GetTypeSize("sActionWP")!=84||
       api->GetFieldOffset("ActionWP_Client","m_action")!=0x1f0||
       api->GetFieldOffset("GameCommon","m_entityPool")!=0x2e8||
       !api->GuiChildren||!api->GuiClick||!api->GuiFind)return false;
    if(image==(uintptr_t)GetModuleHandleW(NULL)){
        static const unsigned char expected[]={0x40,0x53,0x48,0x83,0xec,0x20,0x8b,0x91,0x20,0x02,0x00,0x00};
        unsigned char actual[sizeof expected];
        if(!read_at(control,actual,sizeof actual)||memcmp(actual,expected,sizeof actual))return false;
    }
    interaction_preview_slot=preview;
    interaction_default=(void (*)(const void *,const void *,const float *,uint32_t *,uint32_t *,float *,float *,bool *))resolve;
    interaction_can_control=(bool (*)(const void *))control;
    return true;
}
static bool interaction_entity(uintptr_t client,uint32_t id,uintptr_t *entity) {
    uint32_t actual=0;
    return id&&id<waypoint_pool_limit_113&&
        read_at(client+0x2e8+(uintptr_t)id*8,entity,8)&&*entity&&
        read_at(*entity+0x10,&actual,4)&&actual==id;
}
static bool interaction_human(uintptr_t human) {
    uintptr_t table=0,type=0;float health=0;
    return human&&read_at(human,&table,8)&&table&&
        read_at(table+8,&type,8)&&type==human_type_113&&
        read_at(human+0x28,&health,4)&&isfinite(health)&&health>0;
}
static bool interaction_target(const ActionWheelContext *context,uint32_t *id,uintptr_t *entity,bool *existing_only) {
    uintptr_t indirect=0,potential=0;uint32_t owner=0,action=0;
    *id=0;*existing_only=false;
    // The vanilla wheel target is authoritative. Without it, read only the
    // wheel's own waypoint. A committed interaction's target is sufficient
    // for matching/removing that action, but not for inventing a new offer.
    if(!read_at(context->wheel+848,&indirect,8)||!indirect||
       !read_at(indirect,id,4)||!*id){
        if(!read_at(interaction_preview_slot,&potential,8)||!potential||
           !read_at(context->waypoint+0x220,&owner,4)||owner!=context->human_id||
           !read_at(context->waypoint+0x1f4,id,4))return false;
        if(potential!=context->waypoint){
            if(!read_at(context->waypoint+0x1f0,&action,4)||!action)return false;
            *existing_only=true;
        }
    }
    return interaction_entity(context->client,*id,entity);
}
typedef struct {uint32_t target,action,equipment;uintptr_t entity;bool existing_only;} InteractionChoice;
static bool interaction_choice(const ActionWheelContext *context,InteractionChoice *choice) {
    InteractionChoice result={0};
    float anchor[3],direction[3]={0},position[3]={0};bool flag=false;
    if(!interaction_default||!interaction_can_control||!interaction_human(context->human)||
       !interaction_can_control((const void *)context->waypoint)||
       !interaction_target(context,&result.target,&result.entity,&result.existing_only)||
       !read_at(context->waypoint+0x22c,anchor,sizeof anchor)||
       !isfinite(anchor[0])||!isfinite(anchor[1])||!isfinite(anchor[2]))return false;
    interaction_default((const void *)context->human,(const void *)result.entity,anchor,
        &result.action,&result.equipment,direction,position,&flag);
    if(!result.action)return false;
    *choice=result;return true;
}
static void *interaction_button(void *node,const InteractionChoice *choice,unsigned depth,unsigned *visited,unsigned *diagnostics) {
    if(!node||depth>12||++*visited>512||!api->GuiIsShown(node))return NULL;
    unsigned char accepts=0;uintptr_t actions=0;int count=0;
    uintptr_t click=(uintptr_t)node+168+2*48;
    if(read_at((uintptr_t)node+144,&accepts,1)&&accepts&&
       read_at(click+16,&count,4)&&count>0&&count<=32&&read_at(click+8,&actions,8)&&actions){
        for(int i=0;i<count;++i){
            uintptr_t a=0;uint32_t kind=0,event=0,type=0,equipment=0;
            if(read_at(actions+i*8,&a,8)&&a&&read_at(a+8,&kind,4)&&kind==6&&
               read_at(a+40,&event,4)&&event==xml_free_events.clicked&&
               read_at(a+64,&type,4)&&read_at(a+68,&equipment,4)){
                if(diagnostics&&*diagnostics<40&&api->Log){
                    ++*diagnostics;
                    api->Log("DIAG-X available button: action=%u equipment=%u.",type,equipment);
                }
                if(type==choice->action&&equipment==choice->equipment&&!diagnostics)return node;
            }
        }
    }
    void *children[128];int n=api->GuiChildren(node,children,128);
    if(n<0||n>128)return NULL;
    for(int i=0;i<n;++i){
        void *found=interaction_button(children[i],choice,depth+1,visited,diagnostics);
        if(found)return found;
    }
    return NULL;
}
// Observed on 114-B: the locked-door kick default returns action 28 /
// equipment 16, while the modded native wheel exposes action 28 / 0.
// Do not treat zero as a wildcard for any other action or equipment.
static bool interaction_kick_equivalent(const InteractionChoice *choice,uint32_t equipment) {
    return choice->action==28&&choice->equipment==16&&equipment==0;
}
static void *interaction_find_button(void *wheel,const InteractionChoice *choice,unsigned *visited) {
    void *button=interaction_button(wheel,choice,0,visited,NULL);
    if(button||!interaction_kick_equivalent(choice,0))return button;
    InteractionChoice alias=*choice;
    alias.equipment=0;*visited=0;
    button=interaction_button(wheel,&alias,0,visited,NULL);
    if(button&&api->Log)api->Log("DIAG-X kick: native default equipment 16 matched available equipment 0.");
    return button;
}
static bool interaction_cursor_scope(bool wheel_open) {
    if(!interaction_default||!interaction_can_control)return false;
    if(wheel_open){
        ActionWheelContext context;uint32_t target;uintptr_t entity;bool existing_only;
        return read_action_wheel_owned(&context,true,true)&&interaction_target(&context,&target,&entity,&existing_only);
    }
    uintptr_t client=0,human=0,checked=0;uint32_t id=0;
    if(!hovered_human_fn||!read_at(global_client_113,&client,8)||!client)return false;
    human=((uintptr_t (*)(void))hovered_human_fn)();
    return interaction_human(human)&&owned_human(human,client,&id,true)&&
        interaction_entity(client,id,&checked)&&checked==human;
}
// Only a real planned waypoint can be toggled off. A potential waypoint
// may already contain the default in its ghost payload; it is not an order.
typedef enum { INTERACTION_ADD,INTERACTION_REMOVE,INTERACTION_REJECT } InteractionToggle;
static InteractionToggle interaction_toggle(const ActionWheelContext *context,const InteractionChoice *choice,uint32_t *go_code) {
    uintptr_t potential=0;uint32_t action=0,target=0,equipment=0;
    if(!read_at(interaction_preview_slot,&potential,8)||!potential)return INTERACTION_REJECT;
    if(context->waypoint==potential)return choice->existing_only?INTERACTION_REJECT:INTERACTION_ADD;
    if(!read_at(context->waypoint+0x1f0,&action,4)||
       !read_at(context->waypoint+0x1f4,&target,4)||
       !read_at(context->waypoint+0x21c,&equipment,4)||
       !read_at(context->waypoint+0x228,go_code,4))return INTERACTION_REJECT;
    if(action==choice->action&&target==choice->target&&
       (equipment==choice->equipment||interaction_kick_equivalent(choice,equipment)))
        return INTERACTION_REMOVE;
    return choice->existing_only?INTERACTION_REJECT:INTERACTION_ADD;
}
static void dispatch_default_interaction(void) {
    ActionWheelContext context={0};
    InteractionChoice choice={0};unsigned visited=0;void *button=NULL;
    bool opened_by_hotkey=pending==2&&dispatch_key==BIND_DEFAULT_INTERACTION;
    bool have_context=read_action_wheel_owned(&context,true,true);
    if(!have_context||!interaction_choice(&context,&choice)){
        if(api->Log)api->Log("DIAG-X no native default in wheel (context=%d).",have_context);
        goto finish;
    }
    if(api->Log)api->Log("DIAG-X default: owner=%u target=%u action=%u equipment=%u.",
        context.human_id,choice.target,choice.action,choice.equipment);
    uint32_t go_code=0;
    InteractionToggle toggle=interaction_toggle(&context,&choice,&go_code);
    if(toggle==INTERACTION_REMOVE){
        uintptr_t gui=0,current=0;
        bool removed=read_at(global_gui,&gui,8)&&gui&&
            read_at(gui+wheel_offset,&current,8)&&current==context.wheel&&
            remove_action_113(gui,context.waypoint,go_code);
        if(api->Log)api->Log("DIAG-X toggle off: action=%u target=%u equipment=%u retained code=%u accepted=%d.",
            choice.action,choice.target,choice.equipment,go_code,removed);
        if(removed&&read_at(gui+wheel_offset,&current,8)&&current==context.wheel&&api->GuiIsShown((void *)current))
            api->GuiShow((void *)current,0);
        // Never fall through to adding after a failed removal.
        goto finish;
    }
    if(toggle!=INTERACTION_ADD){
        if(api->Log)api->Log("DIAG-X toggle rejected: existing-only=%d.",choice.existing_only);
        goto finish;
    }
    button=interaction_find_button((void *)context.wheel,&choice,&visited);
    if(!button&&api->Log){
        unsigned listed=0;visited=0;
        api->Log("DIAG-X first page mismatch: available button parameters follow.");
        interaction_button((void *)context.wheel,&choice,0,&visited,&listed);
        api->Log("DIAG-X first page scan: visited=%u listed=%u.",visited,listed);
    }
    if(!button&&switch_action_wheel(context.wheel)){
        ActionWheelContext next={0};InteractionChoice resolved={0};
        if(!read_action_wheel_owned(&next,true,true)||next.client!=context.client||
           next.human!=context.human||next.waypoint!=context.waypoint||next.waypoint_id!=context.waypoint_id||
           !interaction_choice(&next,&resolved)||resolved.entity!=choice.entity||
           resolved.target!=choice.target||resolved.action!=choice.action||
           resolved.equipment!=choice.equipment||
           interaction_toggle(&next,&resolved,&go_code)!=INTERACTION_ADD)goto finish;
        context=next;visited=0;
        button=interaction_find_button((void *)context.wheel,&choice,&visited);
        if(!button&&api->Log){
            unsigned listed=0;visited=0;
            api->Log("DIAG-X alternate page mismatch: available button parameters follow.");
            interaction_button((void *)context.wheel,&choice,0,&visited,&listed);
            api->Log("DIAG-X alternate page scan: visited=%u listed=%u.",visited,listed);
        }
    }
    if(button){
        DK2ML_Status status=api->GuiClick(button);
        if(api->Log)api->Log("DIAG-X native wheel click status=%d.",status);
        if(status==DK2ML_OK)return;
    }else if(api->Log)api->Log("DIAG-X no matching available action/equipment button.");
finish:
    if(opened_by_hotkey){
        state s={0};
        if(get_state(&s)&&s.playing&&s.wheel_open&&!s.other_panel)api->GuiShow((void *)s.wheel,0);
    }
}
#endif

#ifndef R5K_DEFAULT_INTERACTION_H
#define R5K_DEFAULT_INTERACTION_H
// 114-B only. The game owns the ghost action and its complete request payload.
// No synthetic wheel, target lookup by proximity, or mutation of native fields.
typedef struct {
    uintptr_t client,map,input,preview,human,target;
    unsigned char payload[84];
} InteractionOffer;
static uintptr_t interaction_input_slot,interaction_client_slot,interaction_preview_slot;
static void (*interaction_create)(void *);
static bool (*interaction_can_control)(const void *);
static InteractionOffer interaction_pending;
static SRWLOCK interaction_lock=SRWLOCK_INIT;

static bool init_default_interaction(void) {
    if(!hotkeys_114||!qol_build_114b)return false;
    uintptr_t input=(uintptr_t)api->ResolveSymbol("g_pGameInput");
    uintptr_t client=(uintptr_t)api->ResolveSymbol("g_pGameClient");
    uintptr_t preview=(uintptr_t)api->ResolveSymbol("ActionWP_Client::s_potential");
    uintptr_t create=(uintptr_t)api->ResolveSymbol("ActionWP_Client::RequestActionWaypointCreation");
    uintptr_t control=(uintptr_t)api->ResolveSymbol("ActionWP_Client::Net_CanLocalClientControl");
    if(input!=image+0x100f700||client!=image+0x1039c60||preview!=image+0x100cf58||
       create!=image+0x9bab0||control!=image+0x9ff70||
       human_type_113!=image+0xaa3b0||api->GetTypeSize("sActionWP")!=84||
       api->GetFieldOffset("ActionWP_Client","m_action")!=0x1f0||
       api->GetFieldOffset("Human_Client","m_path")!=0xd90||
       api->GetFieldOffset("GameCommon","m_entityPool")!=0x2e8)return false;
    if(image==(uintptr_t)GetModuleHandleW(NULL)){
        static const unsigned char create_bytes[]={0x48,0x8b,0xc4,0x55,0x53,0x48,0x8d,0x68,0xa1,0x48,0x81,0xec};
        static const unsigned char control_bytes[]={0x40,0x53,0x48,0x83,0xec,0x20,0x8b,0x91,0x20,0x02,0x00,0x00};
        unsigned char actual[12];
        if(!read_at(create,actual,sizeof actual)||memcmp(actual,create_bytes,sizeof actual)||
           !read_at(control,actual,sizeof actual)||memcmp(actual,control_bytes,sizeof actual))return false;
    }
    interaction_input_slot=input;interaction_client_slot=client;interaction_preview_slot=preview;
    interaction_create=(void (*)(void *))create;
    interaction_can_control=(bool (*)(const void *))control;
    return true;
}
static bool interaction_entity(uintptr_t client,uint32_t id,uintptr_t *entity) {
    uint32_t actual=0;
    return id&&id<waypoint_pool_limit_113&&
        read_at(client+0x2e8+(uintptr_t)id*8,entity,8)&&*entity&&
        read_at(*entity+0x10,&actual,4)&&actual==id;
}
static bool read_interaction_offer(InteractionOffer *offer) {
    InteractionOffer current={0};
    uint32_t selected=0,action=0,target=0,owner=0;
    int capture_mode=0,index=-1,count=0,first_index=-1;
    uintptr_t link=0,table=0,type=0;
    float health=0;
    if(!interaction_create||!interaction_can_control||
       !read_at(interaction_client_slot,&current.client,8)||!current.client||
       !read_at(current.client+0x28,&current.map,8)||!current.map||
       !read_at(interaction_input_slot,&current.input,8)||!current.input||
       !read_at(current.input+0x130,&capture_mode,4)||capture_mode!=1||
       !read_at(current.input+8,&selected,4)||
       !interaction_entity(current.client,selected,&current.human)||
       !read_at(current.human,&table,8)||!table||
       !read_at(table+8,&type,8)||type!=human_type_113||
       !read_at(current.human+0x28,&health,4)||!isfinite(health)||health<=0||
       !read_at(interaction_preview_slot,&current.preview,8)||!current.preview||
       !read_at(current.preview+0x1d0,&link,8)||!link||link==current.preview+0x1d0||
       !read_at(current.preview+0x1f0,current.payload,sizeof current.payload))return false;
    memcpy(&action,current.payload,4);
    memcpy(&target,current.payload+4,4);
    memcpy(&owner,current.payload+48,4);
    memcpy(&index,current.payload+72,4);
    if(!action||!target||owner!=selected||
       !interaction_entity(current.client,target,&current.target)||
       !read_at(current.human+0xda4,&first_index,4)||
       !read_at(current.human+0xdc8,&count,4)||count<=0||index<0||index!=count-1||index<first_index||
       !interaction_can_control((const void *)current.preview))return false;
    *offer=current;
    return true;
}
static bool same_interaction_offer(const InteractionOffer *a,const InteractionOffer *b) {
    return a->client==b->client&&a->map==b->map&&a->input==b->input&&
        a->preview==b->preview&&a->human==b->human&&a->target==b->target&&
        !memcmp(a->payload,b->payload,sizeof a->payload);
}
static void cancel_interaction(void) {
    AcquireSRWLockExclusive(&interaction_lock);
    interaction_pending=(InteractionOffer){0};
    ReleaseSRWLockExclusive(&interaction_lock);
}
static bool queue_interaction(void) {
    InteractionOffer offer;
    if(!read_interaction_offer(&offer))return false;
    AcquireSRWLockExclusive(&interaction_lock);
    if(!interaction_pending.preview)interaction_pending=offer;
    ReleaseSRWLockExclusive(&interaction_lock);
    return true;
}
static bool dispatch_interaction(const InteractionOffer *expected) {
    InteractionOffer live;
    if(!read_interaction_offer(&live)||!same_interaction_offer(expected,&live))return false;
    interaction_create((void *)live.preview);
    return true;
}
static void interaction_post(void) {
    AcquireSRWLockExclusive(&interaction_lock);
    InteractionOffer expected=interaction_pending;
    interaction_pending=(InteractionOffer){0};
    ReleaseSRWLockExclusive(&interaction_lock);
    if(!expected.preview)return;
    HWND window=NULL;state s={0};
    if(!enabled||!game_foreground(&window)||window!=hooked_window||
       !get_state(&s)||!s.playing||s.wheel_open||s.other_panel||
       !(GetAsyncKeyState(VK_LBUTTON)&0x8000)||position_request.active||
       pending||atomic_load(&native_button_request))return;
    if(dispatch_interaction(&expected))QOL_TRACE("Default Interaction: submitted live native preview.");
}
#endif

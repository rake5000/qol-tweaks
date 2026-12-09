#ifndef R5K_DOOR_RETREAT_TRACE_H
#define R5K_DOOR_RETREAT_TRACE_H
// Temporary read-only trace, scoped to the latest O opener on verified 114.
// Sample existing frame callbacks; no new native hooks or writes.
#ifdef R5K_QOL_UI
typedef struct {
 uint32_t type,flags,code;
 int index;
 unsigned char triggered,started;
} DoorRetreatAction;
typedef struct {
 float client[3],server[3],client_forward[3],server_forward[3],next[3];
 int index,count,action_count;
 uint32_t move_flags,body_state,queue_a,queue_b;
 unsigned char on_action;
 DoorRetreatAction head,following;
} DoorRetreatSample;
static bool door_retreat_read_action(uintptr_t action,DoorRetreatAction *a){
 return action&&read_at(action+0x13c,&a->type,4)&&read_at(action+0x170,&a->flags,4)&&
  read_at(action+0x174,&a->code,4)&&read_at(action+0x184,&a->index,4)&&
  read_at(action+0x138,&a->triggered,1)&&read_at(action+0x139,&a->started,1);
}
static bool door_retreat_same_action(const DoorRetreatAction *a,const DoorRetreatAction *b){
 return a->type==b->type&&a->flags==b->flags&&a->code==b->code&&a->index==b->index&&
  a->triggered==b->triggered&&a->started==b->started;
}
static bool door_retreat_same_state(const DoorRetreatSample *a,const DoorRetreatSample *b){
 return a->index==b->index&&a->count==b->count&&a->action_count==b->action_count&&
  a->move_flags==b->move_flags&&a->body_state==b->body_state&&
  a->queue_a==b->queue_a&&a->queue_b==b->queue_b&&a->on_action==b->on_action&&
  door_retreat_same_action(&a->head,&b->head)&&door_retreat_same_action(&a->following,&b->following);
}
static struct {
 uintptr_t client,client_map,server,server_map;uint32_t owner;
 int opening,waypoints_offset;ULONGLONG started;
 unsigned samples,tail;bool active,have_sample,previous_logged;int previous_tick;DoorRetreatSample previous;
} door_retreat_trace;

static void door_retreat_trace_begin(const PositionPlan *plan){
 memset(&door_retreat_trace,0,sizeof door_retreat_trace);
 if(!hotkeys_114||!plan->owner||plan->owner>=12000)return;
 uintptr_t slot=(uintptr_t)api->ResolveSymbol("g_pGameServer"),server=0,map=0;
 int wp=api->GetFieldOffset("Human_Server","m_waypoints");
 if(slot!=image+QOL114(0x105f3b8,0x103bc18)||wp<0||wp>0x10000||
    api->GetFieldOffset("Human_Server","m_actionWaypoints")!=0x1528||
    api->GetFieldOffset("Human_Server","m_moveFlags")!=0x1fc||
    api->GetFieldOffset("Human_Server","m_onActionWaypoint")!=0x2c4||
    api->GetFieldOffset("ActionWP_Server","m_alreadyTriggered")!=0x138||
    api->GetFieldOffset("ActionWP_Server","m_actionStarted")!=0x139||
    api->GetFieldOffset("ActionWP_Server","m_action")!=0x13c||
    api->GetFieldOffset("sActionWP","flags")!=0x34||
    !read_at(slot,&server,8)||!server||!read_at(server+0x28,&map,8)||!map)return;
 int opening=-1;memcpy(&opening,plan->look+84+72,4);
 if(opening<1||opening>=plan->count-1||!plan->arrays[0]||!plan->arrays[1])return;
 const float *p=plan->arrays[0],*params=plan->arrays[1];
 float vectors[6];memcpy(vectors,plan->look+84+20,sizeof vectors);
 door_retreat_trace.client=plan->client;door_retreat_trace.client_map=plan->map;
 door_retreat_trace.server=server;door_retreat_trace.server_map=map;
 door_retreat_trace.owner=plan->owner;door_retreat_trace.opening=opening;
 door_retreat_trace.waypoints_offset=wp;door_retreat_trace.started=GetTickCount64();
 door_retreat_trace.active=true;
 api->Log("DOOR-RETREAT begin owner=%u door=%u paired=%d open_idx=%d count=%d v1=(%.4f,%.4f,%.4f) v2=(%.4f,%.4f,%.4f)",
   plan->owner,plan->door,position_buddy.active,opening,plan->count,
   vectors[0],vectors[1],vectors[2],vectors[3],vectors[4],vectors[5]);
 for(int i=opening-1;i<plan->count&&i<=opening+4;++i)
  api->Log("DOOR-RETREAT plan i=%d p=(%.4f,%.4f,%.4f) params=(%.4f,%.4f,%.4f)",
    i,p[i*3],p[i*3+1],p[i*3+2],params[i*3],params[i*3+1],params[i*3+2]);
}

static void door_retreat_emit(int tick,const DoorRetreatSample *v){
 if(door_retreat_trace.samples>=600)return;
 ++door_retreat_trace.samples;
 api->Log("DOOR-RETREAT t=%d i=%d/%d head=%u/%u@%d n=%d S=(%.4f,%.4f,%.4f) C=(%.4f,%.4f,%.4f) SF=(%.3f,%.3f) CF=(%.3f,%.3f) next=(%.4f,%.4f,%.4f) move=%08x body=%08x q=%u/%u on=%u headstate=%08x/%u/%u following=%u/%u@%d followingstate=%08x/%u/%u",
  tick,v->index,v->count,v->head.type,v->head.code,v->head.index,v->action_count,
  v->server[0],v->server[1],v->server[2],v->client[0],v->client[1],v->client[2],
  v->server_forward[0],v->server_forward[2],v->client_forward[0],v->client_forward[2],
  v->next[0],v->next[1],v->next[2],v->move_flags,v->body_state,v->queue_a,v->queue_b,(unsigned)v->on_action,
  v->head.flags,(unsigned)v->head.triggered,(unsigned)v->head.started,
  v->following.type,v->following.code,v->following.index,v->following.flags,
  (unsigned)v->following.triggered,(unsigned)v->following.started);
}
static void door_retreat_trace_frame(void){
 if(!door_retreat_trace.active)return;
 uintptr_t client=0,server=0,cm=0,sm=0,c=0,s=0,points=0,actions=0,head=0,following=0;
 uint32_t cid=0,sid=0;int tick=0;
 uint32_t owner=door_retreat_trace.owner;
 if(!enabled||GetTickCount64()-door_retreat_trace.started>300000||door_retreat_trace.samples>=600||
    !read_at(door_client_slot,&client,8)||client!=door_retreat_trace.client||
    !read_at(client+0x28,&cm,8)||cm!=door_retreat_trace.client_map||
    !read_at(image+QOL114(0x105f3b8,0x103bc18),&server,8)||server!=door_retreat_trace.server||
    !read_at(server+0x28,&sm,8)||sm!=door_retreat_trace.server_map){
  api->Log("DOOR-RETREAT end owner=%u samples=%u",owner,door_retreat_trace.samples);
  door_retreat_trace.active=false;return;
 }
 if(!read_at(client+0x2e8+(uintptr_t)owner*8,&c,8)||!c||
    !read_at(server+0x2e8+(uintptr_t)owner*8,&s,8)||!s||
    !read_at(c+16,&cid,4)||cid!=owner||!read_at(s+16,&sid,4)||sid!=owner)return;
 DoorRetreatSample v={0};v.head.index=v.following.index=-1;
 uintptr_t wp=s+door_retreat_trace.waypoints_offset;
 if(!read_at(s+108,v.server,12)||!read_at(c+108,v.client,12)||
    !read_at(s+144,v.server_forward,12)||!read_at(c+144,v.client_forward,12)||
    !read_at(wp+20,&v.index,4)||!read_at(wp+56,&v.count,4)||
    v.count<0||v.count>8192||!read_at(s+0x1538,&v.action_count,4)||
    v.action_count<0||v.action_count>4096||!read_at(server+8,&tick,4)||
    !read_at(s+0x1fc,&v.move_flags,4)||!read_at(s+0x13c,&v.body_state,4)||
    !read_at(s+0x1218,&v.queue_a,4)||!read_at(s+0x121c,&v.queue_b,4)||
    !read_at(s+0x2c4,&v.on_action,1))return;
 if(v.index>=0&&v.index<v.count&&read_at(wp+48,&points,8)&&points)
  read_at(points+(uintptr_t)v.index*12,v.next,12);
 if(v.action_count){
  if(!read_at(s+0x1530,&actions,8)||!actions||!read_at(actions,&head,8)||
     !door_retreat_read_action(head,&v.head))return;
  if(v.action_count>1&&(!read_at(actions+8,&following,8)||
     !door_retreat_read_action(following,&v.following)))return;
 }
 // Capture the last sample before each state transition and the next four
 // distinct server ticks. Unchanged animation frames consume no log budget.
 if(!door_retreat_trace.have_sample&&v.index<door_retreat_trace.opening-1&&v.count>0)return;
 bool have=door_retreat_trace.have_sample;
 bool changed=!have||!door_retreat_same_state(&v,&door_retreat_trace.previous);
 bool new_tick=!have||tick!=door_retreat_trace.previous_tick;
 if(!changed&&!new_tick)return;
 bool logged=false;
 if(changed){
  if(have&&!door_retreat_trace.previous_logged)
   door_retreat_emit(door_retreat_trace.previous_tick,&door_retreat_trace.previous);
  door_retreat_emit(tick,&v);logged=true;door_retreat_trace.tail=4;
 }else if(door_retreat_trace.tail){
  door_retreat_emit(tick,&v);logged=true;--door_retreat_trace.tail;
 }
 door_retreat_trace.previous=v;door_retreat_trace.previous_tick=tick;
 door_retreat_trace.previous_logged=logged;door_retreat_trace.have_sample=true;
}
#endif
#endif

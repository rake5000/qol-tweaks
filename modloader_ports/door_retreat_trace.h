#ifndef R5K_DOOR_RETREAT_TRACE_H
#define R5K_DOOR_RETREAT_TRACE_H
// Temporary read-only trace, scoped to the latest O opener on verified 114.
// Sample existing frame callbacks; no new native hooks or writes.
#ifdef R5K_QOL_UI
typedef struct {
 float client[3],server[3],client_forward[3],server_forward[3],next[3];
 int index,count,action_index,action_count;
 uint32_t action,code;
} DoorRetreatSample;
static struct {
 uintptr_t client,client_map,server,server_map;uint32_t owner;
 int opening,waypoints_offset;ULONGLONG started;
 unsigned samples;bool active,have_sample;DoorRetreatSample previous;
} door_retreat_trace;

static void door_retreat_trace_begin(const PositionPlan *plan){
 memset(&door_retreat_trace,0,sizeof door_retreat_trace);
 if(!hotkeys_114||!plan->owner||plan->owner>=12000)return;
 uintptr_t slot=(uintptr_t)api->ResolveSymbol("g_pGameServer"),server=0,map=0;
 int wp=api->GetFieldOffset("Human_Server","m_waypoints");
 if(slot!=image+QOL114(0x105f3b8,0x103bc18)||wp<0||wp>0x10000||
    api->GetFieldOffset("Human_Server","m_actionWaypoints")!=0x1528||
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

static void door_retreat_trace_frame(void){
 if(!door_retreat_trace.active)return;
 uintptr_t client=0,server=0,cm=0,sm=0,c=0,s=0,points=0,actions=0,head=0;
 uint32_t cid=0,sid=0;int tick=0;
 uint32_t owner=door_retreat_trace.owner;
 if(!enabled||GetTickCount64()-door_retreat_trace.started>90000||door_retreat_trace.samples>=600||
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
 DoorRetreatSample v={0};v.action_index=-1;
 uintptr_t wp=s+door_retreat_trace.waypoints_offset;
 if(!read_at(s+108,v.server,12)||!read_at(c+108,v.client,12)||
    !read_at(s+144,v.server_forward,12)||!read_at(c+144,v.client_forward,12)||
    !read_at(wp+20,&v.index,4)||!read_at(wp+56,&v.count,4)||
    v.count<0||v.count>8192||!read_at(s+0x1538,&v.action_count,4)||
    v.action_count<0||v.action_count>4096||!read_at(server+8,&tick,4))return;
 if(v.index>=0&&v.index<v.count&&read_at(wp+48,&points,8)&&points)
  read_at(points+(uintptr_t)v.index*12,v.next,12);
 if(v.action_count&&read_at(s+0x1530,&actions,8)&&actions&&read_at(actions,&head,8)&&head){
  read_at(head+0x13c,&v.action,4);read_at(head+0x174,&v.code,4);read_at(head+0x184,&v.action_index,4);
 }
 // Start slightly before Open. Continue through retreat and capture
 // changed client samples even if the authoritative server tick is unchanged.
 if(!door_retreat_trace.have_sample&&v.index<door_retreat_trace.opening-2&&v.count>0)return;
 if(door_retreat_trace.have_sample&&!memcmp(&v,&door_retreat_trace.previous,sizeof v))return;
 door_retreat_trace.previous=v;door_retreat_trace.have_sample=true;++door_retreat_trace.samples;
 api->Log("DOOR-RETREAT t=%d i=%d/%d head=%u/%u@%d n=%d S=(%.4f,%.4f,%.4f) C=(%.4f,%.4f,%.4f) SF=(%.3f,%.3f) CF=(%.3f,%.3f) next=(%.4f,%.4f,%.4f)",
  tick,v.index,v.count,v.action,v.code,v.action_index,v.action_count,
  v.server[0],v.server[1],v.server[2],v.client[0],v.client[1],v.client[2],
  v.server_forward[0],v.server_forward[2],v.client_forward[0],v.client_forward[2],v.next[0],v.next[1],v.next[2]);
}
#endif
#endif

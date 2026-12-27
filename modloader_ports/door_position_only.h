#ifndef R5K_DOOR_POSITION_ONLY_H
#define R5K_DOOR_POSITION_ONLY_H
#include "door_query.h"
static uintptr_t position_query_fn,position_resize_fn,position_bounds_fn,position_coarse_reserve_fn;
enum { DOOR_NATIVE_ACTION_CAPACITY=128, DOOR_ACTION_SIZE=84,
       DOOR_PACKET_ACTION_CAPACITY=DOOR_NATIVE_ACTION_CAPACITY+4 };
typedef struct {
 bool active,retreat_queued,native_door_action;uintptr_t client,map;uint32_t owner,door;ULONGLONG started;
 DoorActionChoice finish;
 DoorGeometry geometry;
 _Alignas(16) unsigned char path[184],look[4*84];void *arrays[3];int count,staging_index;
 unsigned char native_actions[DOOR_NATIVE_ACTION_CAPACITY*DOOR_ACTION_SIZE];
 unsigned char approach_look[DOOR_ACTION_SIZE];
 bool has_approach_look;
 int native_action_count,staging_native_count;
} PositionPlan;
static PositionPlan position_request,position_buddy;
typedef struct {
 uintptr_t client,map,human,door_entity,path_points;
 uint32_t owner,door;
 DoorGeometry geometry;
 float opening[2],first[3],middle[3];
 int count;
 ULONGLONG until,opened_since;
} DoorRetreat;
static DoorRetreat door_retreats[16];
static void position_free(PositionPlan *plan) {
 for(unsigned i=0;i<3;++i)if(plan->arrays[i])HeapFree(GetProcessHeap(),0,plan->arrays[i]);
 memset(plan,0,sizeof(*plan));
}
static void position_discard(void) {position_free(&position_request);position_free(&position_buddy);}
static void position_cancel_user_clear(uint32_t owner,bool all) {
 if(position_request.active&&(all||position_request.owner==owner||position_buddy.owner==owner))position_discard();
 for(unsigned i=0;i<sizeof door_retreats/sizeof door_retreats[0];++i)
  if(all||door_retreats[i].owner==owner)door_retreats[i].owner=0;
}
static void position_seed_door_look(PositionPlan *plan,const DoorGeometry *g,const float body[3],uint32_t owner) {
 unsigned char *look=plan->look;uint32_t type=6;
 memset(look,0,84);memcpy(look,&type,4);float target[3]={g->center[0],0,g->center[1]};
 memcpy(look+8,target,12);memcpy(look+48,&owner,4);memcpy(look+60,body,12);
 int16_t wait=500;memcpy(look+80,&wait,2);
}
// Anchor the selected door action to the final route point.
static bool position_prepare_door_action(uint32_t owner,uint32_t door,const float center[2],
                                          DoorActionChoice choice,const DoorQueryResult *result) {
 if(!owner||!door||position_request.count<1||!position_request.arrays[0])return false;
 int index=position_request.count-1;const float *end=(const float*)position_request.arrays[0]+index*3;
 float dx=center[0]-end[0],dz=center[1]-end[2],length=hypotf(dx,dz);
 if(!isfinite(length)||length<.001f)return false;
 unsigned char *action=position_request.look+84;memset(action,0,84);
 float facing[3]={dx/length,0,dz/length};int16_t wait=500;
 memcpy(action,&choice.type,4);memcpy(action+4,&door,4);
 memcpy(action+8,choice.native_default?result->direction:facing,12);
 memcpy(action+20,result->vectors,24);memcpy(action+44,&choice.inventory,4);memcpy(action+48,&owner,4);
 // GameInput::UpdatePotentialActionWaypoint sets marker origin.y to 0.11
 // (0x131eec), independently of the ground-level route point.
 float origin[3]={end[0],.11f,end[2]};
 memcpy(action+60,origin,12);memcpy(action+72,&index,4);memcpy(action+80,&wait,2);
 return true;
}
#include "door_solo_route.h"

static bool door_offered_default(uintptr_t human,uint32_t door,const float anchor[3],DoorActionChoice *choice) {
 DoorQueryResult result={0};
 uint32_t target=door_query_candidate((DoorQueryFn)position_query_fn,(void*)human,false,
                                     anchor[0],.11f,anchor[2],&result);
 DoorActionChoice fallback={.type=result.action,.inventory=result.inventory,.native_default=true};
 if(!door_query_matches_choice(door,target,&result,fallback))return false;
 *choice=fallback;
 return true;
}

static void position_log_clear_once(unsigned bit,const char *reason,uint32_t id,int count) {
#ifdef R5K_QOL_DIAGNOSTICS
 if(!(door_diag_clear_seen&bit)){door_diag_clear_seen|=bit;O_DIAG("07 waiting: %s owner=%u count=%d",reason,id,count);}
#else
 (void)bit;(void)reason;(void)id;(void)count;
#endif
}
static bool position_no_actions(uintptr_t client,uint32_t id,int count) {
 uintptr_t potential=0;
 if(!read_at(door_potential_slot,&potential,8)){position_log_clear_once(4,"potential slot unreadable",id,count);return false;}
 {
  uintptr_t entities[waypoint_pool_limit];
  if(!read_at(client+entity_pool_offset,entities,sizeof entities)){position_log_clear_once(8,"entity pool unreadable",id,count);return false;}
  for(unsigned i=1;i<waypoint_pool_limit;i++){
   uint32_t owner=0,type=0,code=0;uintptr_t table=0,kind=0,entity=entities[i];
   if(!entity||entity==potential||!read_at(entity,&table,8)||!read_at(table+8,&kind,8)||kind!=waypoint_type)continue;
   if(!read_at(entity+0x220,&owner,4)||!read_at(entity+0x1f0,&type,4)||!read_at(entity+0x228,&code,4))return false;
   if(owner==id&&(type||code)){position_log_clear_once(16,"remaining action",id,count);return false;}
  }
  return true;
 }
}
static bool position_is_cleared(uintptr_t client,uintptr_t human,uint32_t id) {
 int count=0;if(!read_at(human+0xd90+56,&count,4)||count<0||count>1){position_log_clear_once(1,"path count",id,count);return false;}
 if(count==1){uintptr_t p=0;float point[3],body[3];if(!read_at(human+0xd90+48,&p,8)||!read_at(p,point,12)||!read_at(human+108,body,12)||hypotf(point[0]-body[0],point[2]-body[2])>.1f){position_log_clear_once(2,"remaining point",id,count);return false;}}
 return position_no_actions(client,id,count);
}
static bool position_commit_plan(uintptr_t human,const PositionPlan *plan) {
 uintptr_t live=human+0xd90,points=0,params=0,coarse=0;int count=plan->count;
 typedef void(*resize_fn)(void*,int);
 ((resize_fn)position_resize_fn)((void*)live,count);
 ((resize_fn)position_coarse_reserve_fn)((void*)(live+96),2);
 int actual=0;
 if(!read_at(live+56,&actual,4)||actual!=count||!read_at(live+48,&points,8)||!points||
    !read_at(live+72,&params,8)||!params||!read_at(live+104,&coarse,8)||!coarse){O_DIAG("08 commit rejected: expected=%d actual=%d points=%d params=%d coarse=%d",count,actual,points!=0,params!=0,coarse!=0);return false;}
 // Copy only values into native-owned lists. Keep live rendering objects,
 // allocation ownership and synchronization metadata owned by the engine.
 memcpy((void*)points,plan->arrays[0],(SIZE_T)count*12);
 memcpy((void*)params,plan->arrays[1],(SIZE_T)count*12);
 float *p=(float*)plan->arrays[0];float ends[4]={p[0],p[2],p[(count-1)*3],p[(count-1)*3+2]};
 memcpy((void*)coarse,ends,sizeof ends);int two=2,zero=0;
 memcpy((void*)(live+112),&two,4);memcpy((void*)(live+120),ends+2,8);memcpy((void*)(live+20),&zero,4);
 typedef void(*bounds_fn)(void*,int);((bounds_fn)position_bounds_fn)((void*)live,0);
 memcpy((void*)(live+160),&zero,4);memcpy((void*)(live+164),&zero,4);
 unsigned char redraw=1;memcpy((void*)(live+168),&redraw,1);
 // Match Captured_PathDrag release: no active edit or rejected branch range.
 memset((void*)(human+0xd84),0,12);
 return true;
}
// Gate at staging and reapply the same aim for the center-check movement.
static bool position_prepare_sync(void) {
 uint32_t zero=0;memcpy(position_request.look+84+56,&zero,4);memcpy(position_request.look+168+56,&zero,4);
 PositionPlan *plan=&position_buddy;int stage=plan->staging_index,last=plan->count-1;
 if(!plan->active||stage<0||last<stage||!plan->arrays[0])return false;
 const float *points=(float*)plan->arrays[0];uint32_t d=4,wait_type=7;int16_t wait=500;
 unsigned char *ready=plan->look+84;memset(ready,0,84);
 float origin[3]={points[stage*3],.11f,points[stage*3+2]};
 memcpy(ready,&wait_type,4);memcpy(ready+48,&plan->owner,4);memcpy(ready+56,&d,4);
 memcpy(ready+60,origin,12);memcpy(ready+72,&stage,4);memcpy(ready+80,&wait,2);
 unsigned char *moving=plan->look+168;memcpy(moving,plan->look,84);
 memcpy(moving+60,origin,12);memcpy(moving+72,&stage,4);memcpy(moving+56,&zero,4);
 // Look types keep aiming while D waits; Open itself remains ungated.
 memcpy(position_request.look+168+56,&d,4);return true;
}
static void position_order_breacher_actions(unsigned char ordered[4*84]) {
 // Submit D-gated doorway aim before ungated Open at the shared arrival index.
 // Internal preparation slots stay stable for Open target/code bookkeeping.
 memcpy(ordered,position_request.look,84);
 memcpy(ordered+84,position_request.look+168,84);
 memcpy(ordered+168,position_request.look+84,84);
 // D-gated look ends on release. Reapply an independent, ungated pie
 // after Open so the retreat has its own persistent doorway aim.
 memcpy(ordered+252,position_request.look+168,84);
 uint32_t zero=0;memcpy(ordered+252+56,&zero,4);
}
static bool position_commit_local(uintptr_t human) {return position_commit_plan(human,&position_request);}
#include "door_completion_sync.h"
#include "door_solo_retreat.h"
static bool door_visible_surface(void *finder,const DoorGeometry *g,DoorGround from,bool diagnose,
                                 DoorGround *visible) {
 float face=(from.x-g->center[0])*g->normal[0]+(from.z-g->center[1])*g->normal[1];
 if(!isfinite(face)||fabsf(face)<g->half_depth) {
  if(diagnose)api->Log("O-DIAG approach waypoint 0 geometry rejected: from=(%.3f,%.3f) center=(%.3f,%.3f) face=%.3f half_depth=%.3f",
   (double)from.x,(double)from.z,(double)g->center[0],(double)g->center[1],(double)face,(double)g->half_depth);
  return false;
 }
 // Trace to the visible surface of the closed door. Aim at its actual center.
 float depth=copysignf(fmaxf(.25f,g->half_depth+.125f),face);
 DoorGround surface={g->center[0]+g->normal[0]*depth,g->center[1]+g->normal[1]*depth};
 bool blocked=door_line_blocked(finder,from,surface,door_vision_mask);
 bool end_blocked=(blocked||diagnose)&&door_line_blocked(finder,surface,surface,door_vision_mask);
 if(diagnose) {
  bool start_blocked=door_line_blocked(finder,from,from,door_vision_mask);
  api->Log("O-DIAG approach waypoint 0: from=(%.3f,%.3f) to=(%.3f,%.3f) center=(%.3f,%.3f) mask=%u blocked=%d start_blocked=%d end_blocked=%d",
   (double)from.x,(double)from.z,(double)surface.x,(double)surface.z,(double)g->center[0],(double)g->center[1],
   door_vision_mask,blocked,start_blocked,end_blocked);
 }
 // The closed door can occupy the sampled cell even on its approach side.
 // Retry a quarter metre outward (one navigation cell), without passing the trooper.
 float fallback_depth=depth+copysignf(.25f,depth);
 if(!blocked) {
  *visible=surface;
  return true;
 }
 if(!end_blocked||fabsf(face)<=fabsf(fallback_depth))return false;
 DoorGround fallback={g->center[0]+g->normal[0]*fallback_depth,g->center[1]+g->normal[1]*fallback_depth};
 bool fallback_blocked=door_line_blocked(finder,from,fallback,door_vision_mask);
 if(diagnose)api->Log("O-DIAG approach waypoint 0 fallback: to=(%.3f,%.3f) blocked=%d",
  (double)fallback.x,(double)fallback.z,fallback_blocked);
 if(!fallback_blocked)*visible=fallback;
 return !fallback_blocked;
}

#include "door_buddy_route.h"

static int door_first_sight_waypoint(void *finder,const DoorGeometry *g,const float *points,int setup) {
 for(int i=0;i<=setup;++i) {
  DoorGround visible;
  if(door_visible_surface(finder,g,(DoorGround){points[3*i],points[3*i+2]},
                          i==0&&door_approach_diagnostics,&visible))return i;
 }
 return -1;
}

static void position_plan_approach_look(PositionPlan *plan,uintptr_t client,const DoorGeometry *g) {
 uintptr_t finder=0;
 if(plan->staging_index<1||plan->staging_index>=plan->count||!plan->arrays[0]||
    !read_at(client+24,&finder,8)||!finder)return;
 const float *points=plan->arrays[0];
 int index=door_first_sight_waypoint((void*)finder,g,points,plan->staging_index);
 if(index<0) {
  api->Log("Door sequence: trooper=%u no clear sight through setup waypoint %d.",plan->owner,plan->staging_index);
  return;
 }
 const float *point=points+3*index;
 unsigned char *look=plan->approach_look;
 uint32_t type=6;int16_t wait=500;
 float target[3]={g->center[0],0,g->center[1]},origin[3]={point[0],.11f,point[2]};
 memcpy(look,&type,4);memcpy(look+8,target,12);memcpy(look+48,&plan->owner,4);
 memcpy(look+60,origin,12);memcpy(look+72,&index,4);memcpy(look+80,&wait,2);
 plan->has_approach_look=true;
 api->Log("Door sequence: trooper=%u first sight at waypoint %d of setup %d.",plan->owner,index,plan->staging_index);
}

static void start_position_only(uintptr_t human,uintptr_t client,uintptr_t map,uintptr_t door,uintptr_t wheel,
                                const float anchor[3],DoorActionChoice choice,bool recruit_buddy) {
 position_discard();
 float body[3];
 uint32_t id=0,door_id=0;
 if(!read_at(human+108,body,12)||!friendly_human(human,client,&id)||!read_at(door+16,&door_id,4)){
  api->GuiShow((void*)wheel,0);return;
 }
 float approach[2]={anchor[0],anchor[2]};
 DoorGeometry geometry;
 bool found=door_geometry(door,approach,&geometry)&&position_find_solo(client,human,id,door_id,&geometry,body,anchor,choice);
 api->GuiShow((void*)wheel,0);pending=0;
 if(!found){
  position_discard();
  api->Log("Door hotkey: no reachable destination for action %u; existing orders preserved.",choice.type);
  return;
 }
 PositionPlan *plan=&position_request;
 plan->client=client;plan->map=map;plan->owner=id;plan->door=door_id;plan->geometry=geometry;
 plan->finish=choice;
 plan->staging_index=plan->count-1;
 bool native_open=!plan->native_door_action&&choice.type==21;
 plan->retreat_queued=native_open&&door_queue_retreat(human);
 if(native_open&&door_sync_hold_ready)door_prepare_arrival_look();
 if(recruit_buddy)position_find_buddy(client,human,plan);
 if(position_buddy.active&&door_sync_hold_ready&&native_open&&!position_buddy.native_door_action)
  position_append_buddy_check(client,plan);
 position_plan_approach_look(plan,client,&geometry);
 if(position_buddy.active)position_plan_approach_look(&position_buddy,client,&geometry);

 // Clear only the troopers for whom replacement plans are ready.
 clear_hovered_plan(id,client);
 if(position_buddy.active)clear_hovered_plan(position_buddy.owner,client);
 plan->started=GetTickCount64();plan->active=true;
}

static void position_send_actions(uintptr_t human,const PositionPlan *plan,unsigned char *actions,int count) {
 typedef void(*notify_fn)(void*,void*,int,int,int,void*,bool);
 ((notify_fn)path_notify_fn)((void*)human,(void*)(human+0xd90),0,plan->count,count,actions,false);
}

static int position_approach_actions(const PositionPlan *plan,unsigned char *actions,int native_count) {
 int before=native_count;
 if(plan->has_approach_look) {
  int aim_index=-1;memcpy(&aim_index,plan->approach_look+72,4);
  for(int i=0;i<native_count;++i) {
   int index=-1;memcpy(&index,plan->native_actions+(size_t)i*DOOR_ACTION_SIZE+72,4);
   if(index>aim_index){before=i;break;}
  }
 }
 size_t prefix=(size_t)before*DOOR_ACTION_SIZE;
 memcpy(actions,plan->native_actions,prefix);
 if(plan->has_approach_look)memcpy(actions+prefix,plan->approach_look,DOOR_ACTION_SIZE);
 int extra=plan->has_approach_look?1:0;
 memcpy(actions+prefix+(size_t)extra*DOOR_ACTION_SIZE,plan->native_actions+prefix,
        (size_t)(native_count-before)*DOOR_ACTION_SIZE);
 return native_count+extra;
}

static void position_publish_actions(uintptr_t human,const PositionPlan *plan,
                                     const unsigned char *finish,int finish_count) {
 unsigned char actions[DOOR_PACKET_ACTION_CAPACITY*DOOR_ACTION_SIZE];
 int count=position_approach_actions(plan,actions,plan->native_action_count);
 if(finish_count)memcpy(actions+(size_t)count*DOOR_ACTION_SIZE,finish,(size_t)finish_count*DOOR_ACTION_SIZE);
 position_send_actions(human,plan,actions,count+finish_count);
}

static int position_buddy_sync_actions(const PositionPlan *plan,unsigned char *actions) {
 int before=plan->staging_native_count,after=plan->native_action_count-before;
 int approach=position_approach_actions(plan,actions,before);
 size_t prefix=(size_t)approach*DOOR_ACTION_SIZE;
 // Apply the staging pie on arrival, then wait for D. Reapply the same
 // aim on release so the center-check leg keeps the intended facing.
 memcpy(actions+prefix,plan->look+2*DOOR_ACTION_SIZE,DOOR_ACTION_SIZE);
 memcpy(actions+prefix+DOOR_ACTION_SIZE,plan->look+DOOR_ACTION_SIZE,2*DOOR_ACTION_SIZE);
 memcpy(actions+prefix+3*DOOR_ACTION_SIZE,plan->native_actions+(size_t)before*DOOR_ACTION_SIZE,
        (size_t)after*DOOR_ACTION_SIZE);
 return approach+after+3;
}

static void position_only_post(void) {
 uintptr_t client=0,map=0,human=0;uint32_t id=0;HWND window;state s={0};
 if(!game_foreground(&window)||window!=hooked_window||!get_state(&s)||!s.playing||s.other_panel||
    !read_at(door_client_slot,&client,8)||client!=position_request.client||!read_at(client+0x28,&map,8)||map!=position_request.map||
    GetTickCount64()-position_request.started>2000||!read_at(client+0x2e8+position_request.owner*8,&human,8)||
    !friendly_human(human,client,&id)||id!=position_request.owner){
  api->Log("Door hotkey: cancelled/timed out; no new plan submitted.");position_discard();return;
 }
 if(GetTickCount64()-position_request.started<100||!position_is_cleared(client,human,id))return;

 uintptr_t buddy=0;uint32_t buddy_id=0;
 if(position_buddy.active) {
  if(!read_at(client+0x2e8+position_buddy.owner*8,&buddy,8)||!friendly_human(buddy,client,&buddy_id)||buddy_id!=position_buddy.owner)
   position_free(&position_buddy);
  else if(!position_is_cleared(client,buddy,buddy_id)) {
   if(GetTickCount64()-position_request.started<800)return;
   api->Log("Door buddy: prior orders did not clear for trooper %u; using solo opening.",buddy_id);
   position_free(&position_buddy);
  }
 }
 if(!position_commit_local(human)){
  api->Log("Door hotkey: local path commit failed; no notification sent.");position_discard();return;
 }
 PositionPlan *plan=&position_request;
 bool buddy_ready=position_buddy.active&&position_commit_plan(buddy,&position_buddy);
 if(position_buddy.active&&!buddy_ready)api->Log("Door buddy: local route commit failed for trooper %u.",buddy_id);
 if(!buddy_ready)position_free(&position_buddy);
 bool paired=buddy_ready&&door_sync_hold_ready&&!plan->native_door_action&&plan->finish.type==21&&
             !position_buddy.native_door_action&&position_prepare_sync();
 door_sync_track(map,id,plan->door,plan->geometry.center,paired,plan->retreat_queued?plan->staging_index:-1);
 if(plan->retreat_queued||paired) {
  unsigned char ordered[4*DOOR_ACTION_SIZE];
  position_order_breacher_actions(ordered);
  position_publish_actions(human,plan,ordered+DOOR_ACTION_SIZE,3);
 }else{
  door_arm_retreat(client,map,human,id);
  position_publish_actions(human,plan,plan->look+DOOR_ACTION_SIZE,plan->native_door_action?0:1);
 }
 if(paired) {
  unsigned char actions[DOOR_PACKET_ACTION_CAPACITY*DOOR_ACTION_SIZE];
  int count=position_buddy_sync_actions(&position_buddy,actions);
  position_send_actions(buddy,&position_buddy,actions,count);
 }else if(buddy_ready)position_publish_actions(buddy,&position_buddy,position_buddy.look,1);
 api->Log("Door sequence: opener=%u buddy=%u%s native actions=%d finish=%u (%s, %s).",
          id,buddy_ready?buddy_id:0,paired?" on D":"",plan->native_action_count,plan->finish.type,
          plan->native_door_action?"native door action":plan->finish.native_default?"native default appended":"Open appended",
          plan->retreat_queued?"retreat queued":paired?"no viable retreat":"retreat checked after opening");
 position_discard();
}
static bool init_position_only(void) {
 {
  position_query_fn=(uintptr_t)api->ResolveSymbol("ActionWP_Client::GetClosestInteractibleTarget");
  position_resize_fn=(uintptr_t)api->ResolveSymbol("Waypoints::Resize");
  position_bounds_fn=(uintptr_t)api->ResolveSymbol("Path::UpdateWaypointsBounds");
  position_coarse_reserve_fn=(uintptr_t)api->ResolveSymbol("List<Vector2>::Reserve");
  if(position_query_fn!=image+0xa6f30||position_resize_fn!=image+0x2a4fc0||
     position_bounds_fn!=image+0x1bc3f0||position_coarse_reserve_fn!=image+0x28520||
     (uintptr_t)api->ResolveSymbol("ActionWP_Client::GetDefaultAction")!=image+0x9fad0)return false;
  static const struct {const char *type,*field;int offset;} fields[]={
   {"sActionWP","type",0},{"sActionWP","targetId",4},{"sActionWP","direction",8},
   {"sActionWP","v1",20},{"sActionWP","v2",32},{"sActionWP","inventoryItem",44},
   {"sActionWP","ownerId",48},{"sActionWP","flags",52},{"sActionWP","gocode",56},
   {"sActionWP","origin",60},{"sActionWP","wpIndex",72},{"sActionWP","state",76},
   {"sActionWP","waitForClearTime",80},{"ActionWP_Client","m_action",496},
   {"Human_Client","m_pathEditMode",3460},{"Human_Client","m_path",3472},
   {"Path","m_waypoints",0},{"Path","m_maxPoints",88},{"Path","m_coarseWaypoints",96},
   {"Path","m_pathEndPoint",120},{"Path","m_pathBounds",128},{"Path","m_waypointsRenderObject",144},
   {"Path","m_renderObjectDirtyIndex",160},{"Path","m_bPathRedrawUnconfirmed",168},
   {"Path","m_pathBlockerEntity",172},{"Path","m_pathBlockerNormal",176},
   {"Waypoints","m_iCurrentIndex",20},{"Waypoints","m_vPoints",40},{"Waypoints","m_vParams",64},
   {"List<Vector2>","m_size",0},{"List<Vector2>","m_list",8},{"List<Vector2>","m_elements",16},
   {"List<Vector2>","m_bUserMemory",20},{"Entity_Common","m_origin",108},
   {"Entity_Common","m_left",120},{"Entity_Common","m_forward",144},{"Entity_Common","m_scale",156},
   {"Entity_Common","m_min",184},{"Entity_Common","m_max",196}
  };
  for(unsigned i=0;i<sizeof fields/sizeof fields[0];++i)
   if(api->GetFieldOffset(fields[i].type,fields[i].field)!=fields[i].offset){
    api->Log("Automated door opening: layout guard rejected %s::%s",fields[i].type,fields[i].field);return false;
   }
  int64_t action=0;
  if(api->GetTypeSize("Waypoints")!=88||api->GetTypeSize("List<Vector2>")!=24||
     api->GetTypeSize("Vector3")!=12||
     api->GetEnumValue("eActionType","ACTION_DOOR_OPEN",&action)!=DK2ML_OK||action!=21)return false;
  if(image==(uintptr_t)GetModuleHandleW(NULL)){
   static const unsigned char query_call_115[]={0xe8,0x4b,0x19,0xf6,0xff};
   static const unsigned char default_call_115[]={0xe8,0xe4,0x85,0xff,0xff};
   unsigned char bytes[5];
   if(!read_at(image+0x1455e0,bytes,sizeof bytes)||memcmp(bytes,query_call_115,sizeof bytes)||
      !read_at(image+0xa74e7,bytes,sizeof bytes)||memcmp(bytes,default_call_115,sizeof bytes))return false;
  }
  if(init_door_solo_route())api->Log("Door solo: DK2 1.16 pathfinder ready.");
  else api->Log("Door solo: pathfinder binding or layout guard failed.");
  return install_door_completion_sync();
 }

}
#endif

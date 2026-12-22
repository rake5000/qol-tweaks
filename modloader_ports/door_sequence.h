#ifndef R5K_DOOR_SEQUENCE_H
#define R5K_DOOR_SEQUENCE_H
#include "door_geometry.h"
#include "door_query.h"
static uintptr_t door_type_fn,path_add_fn,path_end_fn,path_notify_fn,door_selected_fn,door_potential_fn,door_open_wheel_fn;
static uintptr_t door_client_slot,door_gui_slot,door_input_slot,door_potential_slot;
static unsigned door_entity_limit;
static unsigned door_diag_attempt,door_diag_clear_seen;
#ifdef R5K_QOL_DIAGNOSTICS
#define O_DIAG(...) api->Log("O-DIAG " __VA_ARGS__)
#else
// Keep arguments type-checked without evaluating them in normal builds.
#define O_DIAG(...) do { if (0) api->Log("O-DIAG " __VA_ARGS__); } while (0)
#endif
static bool door_geometry(uintptr_t door,const float approach[2],DoorGeometry *g) {
 float origin[3],left[3],forward[3],lo[3],hi[3],scale;
 if(!read_at(door+108,origin,12)||!read_at(door+120,left,12)||!read_at(door+144,forward,12)||
    !read_at(door+184,lo,12)||!read_at(door+196,hi,12)||!read_at(door+156,&scale,4)||!isfinite(scale)||scale<=0){O_DIAG("03 geometry read or scale rejected");return false;}
 float x=hi[0]-lo[0],z=hi[2]-lo[2];
 O_DIAG("03 geometry extents=(%.4f,%.4f) scale=%.4f origin=(%.4f,%.4f)",(double)x,(double)z,(double)scale,(double)origin[0],(double)origin[2]);
 if(x<=0||z<=0){O_DIAG("03 geometry rejected: nonpositive extent");return false;}
 float center[2]={origin[0]+scale*(left[0]*(hi[0]+lo[0])*.5f+forward[0]*(hi[2]+lo[2])*.5f),
 origin[2]+scale*(left[2]*(hi[0]+lo[0])*.5f+forward[2]*(hi[2]+lo[2])*.5f)};
 float along[2]={x>=z?left[0]:forward[0],x>=z?left[2]:forward[2]};
 bool ok=door_goal(g,center,along,fmaxf(x,z)*scale*.5f,approach,door_sidestep_distance);
 if(ok)g->half_depth=fminf(x,z)*scale*.5f;
 O_DIAG("03 geometry validation=%d center=(%.4f,%.4f) approach=(%.4f,%.4f)",ok,(double)center[0],(double)center[1],(double)approach[0],(double)approach[1]);
 return ok;
}
static void consider_door_buddy(uintptr_t human,uintptr_t breacher,uintptr_t client,
 const float origin[3],float *best_distance,uint32_t *best) {
 uint32_t id=0;float position[3],health=0;int mode=-1;
 if(human==breacher||!friendly_human(human,client,&id)||!read_at(human+40,&health,4)||!isfinite(health)||health<=0||
    !read_at(human+3460,&mode,4)||mode!=0||!read_at(human+108,position,12))return;
 float distance=door_buddy_distance(origin,position);
 if(distance>=0&&(distance<*best_distance||(distance==*best_distance&&(!*best||id<*best)))){
  *best=id;*best_distance=distance;
 }
}
static uint32_t nearest_door_buddy(uintptr_t breacher,uintptr_t client) {
 float origin[3],best_distance=INFINITY;uint32_t best=0;
 if(!read_at(breacher+108,origin,12))return 0;
 {
  uintptr_t entities[waypoint_pool_limit];
  if(!read_at(client+entity_pool_offset,entities,sizeof entities))return 0;
  for(unsigned i=1;i<waypoint_pool_limit;i++){
   uintptr_t table=0,type=0;
   if(entities[i]&&read_at(entities[i],&table,8)&&read_at(table+8,&type,8)&&type==human_type)
    consider_door_buddy(entities[i],breacher,client,origin,&best_distance,&best);
  }
  return best;
 }

}
static void *find_door_button(void *node,unsigned depth,unsigned *visited,DoorActionChoice choice) {
 if(!node||depth>12||++*visited>512||!api->GuiIsShown(node))return NULL;
 uintptr_t click=(uintptr_t)node+264,actions=0;int count=0;unsigned char accepts=0;
 if(read_at((uintptr_t)node+144,&accepts,1)&&accepts&&read_at(click+16,&count,4)&&count>0&&count<=32&&read_at(click+8,&actions,8))
  for(int i=0;i<count;++i) {
   uintptr_t a=0;uint32_t kind=0,event=0,type=0,item=0;
   if(read_at(actions+i*8,&a,8)&&a&&read_at(a+8,&kind,4)&&kind==6&&read_at(a+40,&event,4)&&event==wheel_clicked_event&&
      read_at(a+64,&type,4)&&type==choice.type&&
      (!choice.native_default||(read_at(a+68,&item,4)&&item==choice.inventory)))return node;
  }
 void *children[128];int n=api->GuiChildren(node,children,128);if(n<0||n>128)return NULL;
 for(int i=0;i<n;++i){void *button=find_door_button(children[i],depth+1,visited,choice);if(button)return button;}
 return NULL;
}
static bool door_wheel_at_body(uintptr_t client,uintptr_t human) {
 (void)client;
 uintptr_t input=0,gui=0,wheel=0,potential=0;float origin[3];uint32_t owner=0;
 if(!read_at(door_input_slot,&input,8)||!input||!read_at(door_gui_slot,&gui,8)||!gui||
    !read_at(gui+8,&wheel,8)||!wheel||!read_at(human+108,origin,12)){O_DIAG("02 body menu: input/gui/wheel/body read failed");return false;}
 api->GuiShow((void*)wheel,0);
 typedef bool(*potential_fn)(void*,void*,float*,int);
 bool potential_ok=((potential_fn)door_potential_fn)((void*)input,(void*)human,origin,0);
 O_DIAG("02 body menu: UpdatePotentialActionWaypoint returned %d",potential_ok);
 if(!potential_ok||!read_at(door_potential_slot,&potential,8)||!potential||!read_at(potential+0x220,&owner,4)){O_DIAG("02 body menu: potential waypoint unavailable");return false;}
 uint32_t id=0;if(!read_at(human+16,&id,4)||owner!=id){O_DIAG("02 body menu: owner mismatch expected=%u actual=%u",id,owner);return false;}
 // Button2_Click clears the potential default action before opening its wheel.
 uint32_t ignore=0;SIZE_T written=0;
 if(!WriteProcessMemory(GetCurrentProcess(),(void*)(potential+0x1f0),&ignore,4,&written)||written!=4){O_DIAG("02 body menu: reset failed");return false;}
 typedef void(*open_fn)(void*,void*,int);
 ((open_fn)door_open_wheel_fn)((void*)gui,(void*)potential,0);
 bool shown=api->GuiIsShown((void*)wheel)!=0;
 O_DIAG("02 body menu: reopened=%d",shown);return shown;
}
// The existing native wheel supplies the hovered path point and its owner.
// Body hits retain cursor-independent body anchoring. Path hits retain the
// engine's own snapped position/index instead of converting raw screen coordinates.
static bool door_cursor_anchor(uintptr_t human,uintptr_t wp,bool body,float anchor[3]) {
 if(body)return read_at(human+108,anchor,12)&&isfinite(anchor[0])&&isfinite(anchor[2]);
 int index=-1,count=0;
 return read_at(human+0xd90+56,&count,4)&&count>0&&count<=8192&&
  read_at(wp+0x238,&index,4)&&index>=0&&index<=count&&
  read_at(wp+0x22c,anchor,12)&&isfinite(anchor[0])&&isfinite(anchor[2]);
}
// Preserve the original target lookup on vanilla wheels. On 1.14 a
// reorganized wheel can leave its indirect target at zero while the current
// native potential waypoint still has the correct target. Only recover from
// that verified live waypoint; never search for an arbitrary nearby door.
static bool read_door_target(const ActionWheelContext *context,uint32_t *id) {
 uintptr_t target=0;
 *id=0;
 if(read_at(context->wheel+848,&target,8)&&target&&read_at(target,id,4)&&*id)
  return true;
 if(position_only_available&&door_potential_slot){
  uintptr_t potential=0;uint32_t owner=0,native_target=0;
  if(read_at(door_potential_slot,&potential,8)&&potential&&potential==context->waypoint&&
     read_at(potential+0x220,&owner,4)&&owner==context->human_id&&
     read_at(potential+0x1f4,&native_target,4)&&native_target){
   *id=native_target;return true;
  }
 }
 return false;
}
static bool door_offered_default(uintptr_t human,uint32_t door,const float anchor[3],DoorActionChoice *choice);
static void start_position_only(uintptr_t human,uintptr_t client,uintptr_t map,uintptr_t door,uintptr_t wheel,
                                const float anchor[3],DoorActionChoice choice);
static void dispatch_door(unsigned binding) {
 uintptr_t wheel=0,client=0,map=0,wp=0,door=0,human=0,table=0,fn=0;
 uint32_t door_id=0;unsigned char opened=1,locked=1;unsigned visited=0;
 float door_anchor[3]={0};
 if(binding==BIND_DOOR&&!position_only_available){
  api->Log("Automated door opening unavailable: native binding or layout guard failed. Existing orders preserved.");
  return;
 }
 if(binding==BIND_DOOR) {
#ifdef R5K_QOL_DIAGNOSTICS
  ++door_diag_attempt;door_diag_clear_seen=0;
#endif
  O_DIAG("01 begin attempt=%u game=%u",door_diag_attempt,api->GetGameVersion());
  ActionWheelContext context;
  if(!read_action_wheel(&context)){O_DIAG("END attempt=%u rejected: initial action wheel",door_diag_attempt);return;}
  client=context.client;wheel=context.wheel;wp=context.waypoint;human=context.human;
  bool body=cursor_hits_body(client,human);
  O_DIAG("02 context owner=%u waypoint=%u body_hit=%d",context.human_id,context.waypoint_id,body);
  bool anchor_ok=door_cursor_anchor(human,wp,body,door_anchor);
  O_DIAG("02 anchor valid=%d",anchor_ok);
  if(!anchor_ok|| (body&&!door_wheel_at_body(client,human))) {
   O_DIAG("END attempt=%u rejected: cursor context or body menu",door_diag_attempt);
   api->GuiShow((void*)wheel,0);api->Log("Door hotkey: invalid cursor body/path context; existing orders preserved.");return;
  }
  QOL_TRACE("Door 1.3.6: availability from %s at %.3f,%.3f for trooper %u.",body?"body":"native path point",door_anchor[0],door_anchor[2],context.human_id);
 }
 ActionWheelContext context;
 if(!read_action_wheel(&context)){
  if(binding==BIND_DOOR)O_DIAG("END attempt=%u rejected: refreshed action wheel",door_diag_attempt);
  if(wheel&&api->GuiIsShown((void*)wheel))api->GuiShow((void*)wheel,0);
  return;
 }
 wheel=context.wheel;client=context.client;human=context.human;
 if(!read_door_target(&context,&door_id)||!door_id||door_id>=door_entity_limit||
    !read_at(client+0x28,&map,8)||!map||!read_at(client+0x2e8+door_id*8,&door,8)||!door||
    !read_at(door,&table,8)||!read_at(table+8,&fn,8)||fn!=door_type_fn||
    !read_at(door+496,&opened,1)||!read_at(door+497,&locked,1)) {
  if(binding==BIND_DOOR)O_DIAG("END attempt=%u rejected: door context id=%u type_match=%d opened=%u locked=%u",door_diag_attempt,door_id,fn==door_type_fn,(unsigned)opened,(unsigned)locked);
  if(binding==BIND_DOOR&&door_approach_diagnostics)
   api->Log("O-DIAG door context: owner=%u waypoint=%u target=%u map=%d entity=%d door_type=%d",
            context.human_id,context.waypoint_id,door_id,map!=0,door!=0,fn==door_type_fn);
  api->Log("Door hotkey: no valid door context; existing orders preserved.");
  if(wheel&&api->GuiIsShown((void*)wheel))api->GuiShow((void*)wheel,0);return;
 }
 DoorActionChoice choice={.type=21};
 void *button=opened||locked?NULL:find_door_button((void*)wheel,0,&visited,choice);
 if(binding==BIND_DOOR) {
  if(!opened&&(button||door_offered_default(human,door_id,door_anchor,&choice))) {
   start_position_only(human,client,map,door,wheel,door_anchor,choice);return;
  }
 }
 if(!button) {
  api->Log("Door hotkey: no requested door action offered; existing orders preserved.");
  if(api->GuiIsShown((void*)wheel))api->GuiShow((void*)wheel,0);
  return;
 }
 if(api->GuiClick(button)!=DK2ML_OK)api->Log("Door hotkey: native action %u button rejected the request.",choice.type);
}
static bool clone_door_path(uintptr_t source,unsigned char copy[184],void *arrays[3]) {
 const unsigned offsets[3]={40,64,96},strides[3]={12,12,8};
 if(!read_at(source,copy,184)){O_DIAG("05 clone: path read failed");return false;}
 for(unsigned i=0;i<3;++i) {
  unsigned offset=offsets[i];int count=0;uintptr_t data=0;
  memcpy(&count,copy+offset+16,4);memcpy(&data,copy+offset+8,8);
  O_DIAG("05 clone: list=%u count=%d data_present=%d",i,count,data!=0);
  if(count<0||count>4096||(count&&!data)){O_DIAG("05 clone: invalid list=%u",i);return false;}
  arrays[i]=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,8192*strides[i]);if(!arrays[i]){O_DIAG("05 clone: allocation failed list=%u",i);return false;}
  if(count&&!read_at(data,arrays[i],(SIZE_T)count*strides[i])){O_DIAG("05 clone: list read failed list=%u",i);return false;}
  int capacity=8192;uintptr_t ptr=(uintptr_t)arrays[i];
  memcpy(copy+offset,&capacity,4);memcpy(copy+offset+8,&ptr,8);copy[offset+20]=1;
 }
 memset(copy+144,0,16); // Never share live render-geometry pointers with this temporary path.
 int max_points=8190;memcpy(copy+88,&max_points,4);
 return true;
}
#include "door_position_only.h"
static bool init_door_sequence(void) {
 door_client_slot=image+0x10f1df0;
 door_gui_slot=image+0x10c5fb8;
 door_input_slot=image+0x10c7880;
 door_potential_slot=image+0x10c50d0;
 door_entity_limit=12000;
 door_selected_fn=(uintptr_t)api->ResolveSymbol("GameInput::GetSelectedHuman");
 door_potential_fn=(uintptr_t)api->ResolveSymbol("GameInput::UpdatePotentialActionWaypoint");
 door_open_wheel_fn=(uintptr_t)api->ResolveSymbol("GameGUI::OpenWaypointMenu");
 door_type_fn=(uintptr_t)api->ResolveSymbol("Door_Client::GetType");
 path_add_fn=(uintptr_t)api->ResolveSymbol("Path::AddToPath");
 path_end_fn=(uintptr_t)api->ResolveSymbol("Path::AddToPath_End");
 path_notify_fn=(uintptr_t)api->ResolveSymbol("Human_Client::NotifyServerOfPathModification");
 if(((uintptr_t)api->ResolveSymbol("ActionWP_Client::s_potential")!=door_potential_slot||api->GetFieldOffset("Door_Client","m_bOpened")!=496||api->GetFieldOffset("Door_Client","m_bLocked")!=497))return false;
 return door_selected_fn==image+0x148240&&door_potential_fn==image+0x1410d0&&
 door_open_wheel_fn==image+0x10d830&&
 (door_type_fn==image+0xa9d50)&&path_add_fn==image+0x1b1c90&&
 path_end_fn==image+0x1b13a0&&path_notify_fn==image+0xc1930&&
 api->GetTypeSize("Path")==184&&api->GetTypeSize("sActionWP")==84&&api->GetTypeSize("Waypoints::sPointParams")==12;
}
#endif

#ifndef R5K_DOOR_SOLO_ROUTE_H
#define R5K_DOOR_SOLO_ROUTE_H

// DK2 1.16 client navigation, using the same grid and movement mask as Click to Move.
typedef struct { int x,z; } DoorCell;
typedef struct { float x,z; } DoorGround;
typedef struct { float x,y,z; } DoorRoutePoint;
typedef int (*DoorGetPathFn)(void *,DoorCell,DoorCell,DoorRoutePoint *,int *,int,unsigned,bool,unsigned);
typedef bool (*DoorPointClearFn)(void *,DoorGround,unsigned);
typedef bool (*DoorLineBlockedFn)(void *,DoorGround,DoorGround,unsigned);

static DoorGetPathFn door_get_path;
static DoorPointClearFn door_point_clear;
static DoorLineBlockedFn door_line_blocked;
static unsigned door_move_mask,door_vision_mask;
enum { DOOR_ROUTE_CAPACITY=256 };

static bool door_grid_cell(DoorGround point,int width,int height,DoorCell *cell) {
 float x=point.x*4+width/2,z=point.z*4+height/2;
 if(!isfinite(x)||!isfinite(z)||x<=-1||z<=-1||x>=width||z>=height)return false;
 *cell=(DoorCell){(int)x,(int)z};
 return cell->x>=0&&cell->z>=0;
}

static bool init_door_solo_route(void) {
 int64_t complete=-1,solid=0,blocked=0,vision=0;
 uintptr_t route=(uintptr_t)api->ResolveSymbol("Pathfinder::GetPath");
 uintptr_t clear=(uintptr_t)api->ResolveSymbol("Pathfinder::IsPointClear");
 uintptr_t line=(uintptr_t)api->ResolveSymbol("Pathfinder::LineHitsAny");
 if(route!=image+0x28f000||clear!=image+0x28e260||line!=image+0x28d8d0||
    api->GetFieldOffset("GameCommon","m_pPathfinder")!=24||
    api->GetFieldOffset("Pathfinder","m_width")!=0||api->GetFieldOffset("Pathfinder","m_height")!=4||
    api->GetTypeSize("Vector2i")!=sizeof(DoorCell)||api->GetTypeSize("Vector2")!=sizeof(DoorGround)||
    api->GetTypeSize("Vector3")!=sizeof(DoorRoutePoint)||
    api->GetEnumValue("Pathfinder::eResult","RESULT_ALL_GOOD",&complete)!=DK2ML_OK||complete!=0||
    api->GetEnumValue("eCollisionFlags","COL_SOLID",&solid)!=DK2ML_OK||solid!=2||
    api->GetEnumValue("eCollisionFlags","COL_MOVEMENT_BLOCK",&blocked)!=DK2ML_OK||blocked!=4||
    api->GetEnumValue("eCollisionFlags","COL_VISION_BLOCK",&vision)!=DK2ML_OK||vision!=8)return false;
 door_get_path=(DoorGetPathFn)route;
 door_point_clear=(DoorPointClearFn)clear;
 door_line_blocked=(DoorLineBlockedFn)line;
 door_move_mask=(unsigned)(solid|blocked);
 door_vision_mask=(unsigned)vision;
 return true;
}

typedef struct {DoorGround point; float lateral,approach; unsigned tier;} DoorCandidate;

static bool door_local_candidate(const DoorGeometry *g,DoorGround point,DoorGround start,DoorCandidate *out) {
 float dx=point.x-g->center[0],dz=point.z-g->center[1];
 float along=dx*g->along[0]+dz*g->along[1];
 float lateral=fabsf(along),front=(dx*g->normal[0]+dz*g->normal[1])*g->face;
 if(!isfinite(lateral)||!isfinite(front)||front<.15f||front>1.16f||lateral>g->half+1.25f)return false;
 unsigned tier=lateral<g->half?1u:0u;
 if(along*g->side<-.001f)return false;
 *out=(DoorCandidate){point,lateral,hypotf(point.x-start.x,point.z-start.z),tier};
 return true;
}

static int door_candidate_order(const void *left,const void *right) {
 const DoorCandidate *a=left,*b=right;
 if(a->tier!=b->tier)return a->tier<b->tier?-1:1;
 if(a->lateral!=b->lateral)return a->lateral>b->lateral?-1:1;
 return (a->approach>b->approach)-(a->approach<b->approach);
}

static bool door_action_at(uintptr_t human,uint32_t door,DoorGround point,DoorQueryResult *result,DoorActionChoice choice) {
 uint32_t target=door_query_candidate((DoorQueryFn)position_query_fn,(void*)human,false,
     point.x,.11f,point.z,result);
 return door_query_matches_choice(door,target,result,choice);
}

static bool door_find_move_route(void *finder,int width,int height,DoorGround start,DoorGround goal,
                                  DoorRoutePoint route[DOOR_ROUTE_CAPACITY],int *count) {
 *count=0;
 DoorCell from,to;
 if(!door_grid_cell(start,width,height,&from)||!door_grid_cell(goal,width,height,&to)||
    !door_point_clear(finder,goal,door_move_mask))return false;
 if(!door_line_blocked(finder,start,goal,door_move_mask))return true;
 if(door_get_path(finder,from,to,route,count,DOOR_ROUTE_CAPACITY,door_move_mask,true,0)!=0||
    *count<1||*count>DOOR_ROUTE_CAPACITY)return false;
 DoorGround last={route[*count-1].x,route[*count-1].z};
 return isfinite(last.x)&&isfinite(last.z)&&!door_line_blocked(finder,last,goal,door_move_mask);
}

static bool position_record_native_actions(PositionPlan *plan,int first,
                                           const unsigned char *actions,int generated) {
 if(first<0||first>=8192||generated<0||generated>32)return false;
 int kept=0;
 // A native path edit replaces the suffix beginning at first.
 for(int i=0;i<plan->native_action_count;++i) {
  unsigned char *record=plan->native_actions+(size_t)i*DOOR_ACTION_SIZE;
  int index=-1;memcpy(&index,record+72,4);
  if(index<first) {
   memmove(plan->native_actions+(size_t)kept*DOOR_ACTION_SIZE,record,DOOR_ACTION_SIZE);
   ++kept;
  }
 }
 if(generated>DOOR_NATIVE_ACTION_CAPACITY-kept)return false;
 memcpy(plan->native_actions+(size_t)kept*DOOR_ACTION_SIZE,actions,(size_t)generated*DOOR_ACTION_SIZE);
 plan->native_action_count=kept+generated;
 return true;
}

static bool position_native_handles_door(const PositionPlan *plan,uint32_t door,DoorActionChoice choice) {
 for(int i=0;i<plan->native_action_count;++i) {
  const unsigned char *action=plan->native_actions+(size_t)i*DOOR_ACTION_SIZE;
  uint32_t type=0,target=0;
  memcpy(&type,action,4);memcpy(&target,action+4,4);
  if(target!=door)continue;
  if(!choice.native_default) {
   if(type==20||type==21)return true;
   continue;
  }
  uint32_t inventory=0;
  memcpy(&inventory,action+44,4);
  if(type==choice.type&&inventory==choice.inventory)return true;
 }
 return false;
}

// Like Click to Move, feed each route leg to the native drawing code in
// evenly spaced samples no more than 0.30 m apart.
static bool position_build_solo(PositionPlan *plan,uintptr_t human,const float body[3],DoorGround goal,
                                const DoorRoutePoint route[],int count,bool fresh_approach) {
 if(!clone_door_path(human+0xd90,plan->path,plan->arrays))return false;
 unsigned char *path=plan->path;
 DoorGround start={body[0],body[2]};
 int one=1,zero=0;
 // StartPathEdit seeds the coarse list and leaves the fine points empty.
 // Preserve a body point only when Open requires no movement.
 int initial=(fresh_approach&&(count||hypotf(goal.x-start.x,goal.z-start.z)>=.005f))?0:1;
 memcpy(plan->arrays[0],body,12);memset(plan->arrays[1],0,12);memcpy(plan->arrays[2],&start,8);
 memcpy(path+20,&zero,4);memcpy(path+56,&initial,4);memcpy(path+80,&initial,4);
 memcpy(path+112,&one,4);memcpy(path+120,&start,8);
 memset(path+172,0,12);

 unsigned char actions[32*84]={0};
 typedef void(*add_fn)(void*,void*,float,float,int*,int*,void*,int,int*);
 DoorGround previous=start;
 unsigned samples=0;
 for(int i=0;i<=count;++i) {
  DoorGround next=i==count?goal:(DoorGround){route[i].x,route[i].z};
  float dx=next.x-previous.x,dz=next.z-previous.z;
  float steps=ceilf(hypotf(dx,dz)/.30f);
  if(!isfinite(steps)||steps>8190-samples)return false;
  unsigned segments=(unsigned)steps;
  samples+=segments;
  for(unsigned j=1;j<=segments;++j) {
   float t=(float)j/segments;
   int modified=0,added=0,generated=0;
   memset(actions,0,sizeof actions);
   if(fresh_approach) {
    float direction=1.0f;int16_t wait=500;
    for(unsigned k=0;k<32;++k) {
     memcpy(actions+k*DOOR_ACTION_SIZE+8,&direction,4);
     memcpy(actions+k*DOOR_ACTION_SIZE+80,&wait,2);
    }
   }
   ((add_fn)path_add_fn)(path,(void*)human,previous.x+t*dx,previous.z+t*dz,&modified,&added,actions,32,&generated);
   if(!fresh_approach&&generated)return false;
   if(fresh_approach&&added>0&&!position_record_native_actions(plan,modified,actions,generated))return false;
  }
  previous=next;
 }
 ((void(*)(void*))path_end_fn)(path);
 memcpy(&plan->count,path+56,4);
 return plan->count>=1&&plan->count<=8192;
}

static bool position_find_solo(uintptr_t client,uintptr_t human,uint32_t owner,uint32_t door,
                               const DoorGeometry *g,const float body[3],const float anchor[3],DoorActionChoice choice) {
 uintptr_t finder=0;
 int width=0,height=0;
 DoorGround start={body[0],body[2]};
 DoorCell from;
 if(!door_get_path||!read_at(client+24,&finder,8)||!finder||
    !read_at(finder,&width,4)||!read_at(finder+4,&height,4)||width<=0||height<=0||
    !door_grid_cell(start,width,height,&from)){
  api->Log("Door solo: door=%u no valid navigation grid or start cell.",door);
  return false;
 }
 if(!door_point_clear((void*)finder,start,door_move_mask)){
  api->Log("Door solo: door=%u start blocked at (%.2f,%.2f).",door,start.x,start.z);
  return false;
 }

 DoorCell center;
 if(!door_grid_cell((DoorGround){g->center[0],g->center[1]},width,height,&center))return false;
 DoorCandidate candidates[768];
 unsigned n=0;
 // Search the selected jamb and the front of the opening on the approach face.
 float extent=g->half+1.25f;
 if(door_local_candidate(g,start,start,&candidates[n]))++n;
 DoorGround cursor={anchor[0],anchor[2]};
 if(hypotf(cursor.x-start.x,cursor.z-start.z)>=.005f&&door_local_candidate(g,cursor,start,&candidates[n]))++n;
 DoorGround grid_center={(center.x-width/2+.5f)*.25f,(center.z-height/2+.5f)*.25f};
 // Check half-cell offsets for interaction reach. GetPath still uses whole cells.
 int radius=(int)ceilf(8*hypotf(extent,1.16f));
 for(int z=-radius;z<=radius;++z) {
  for(int x=-radius;x<=radius;++x) {
   DoorGround point={grid_center.x+x*.125f,grid_center.z+z*.125f};
   DoorCell cell;
   if(!door_grid_cell(point,width,height,&cell))continue;
   if(n==sizeof candidates/sizeof candidates[0])return false;
   if(door_local_candidate(g,point,start,&candidates[n]))++n;
  }
 }
 for(int step=2;step<=9;++step) {
  float clearance=step*.125f*g->face;
  DoorGround middle={g->center[0]+g->normal[0]*clearance,g->center[1]+g->normal[1]*clearance};
  if(n==sizeof candidates/sizeof candidates[0])return false;
  if(door_local_candidate(g,middle,start,&candidates[n]))++n;
 }
 qsort(candidates,n,sizeof candidates[0],door_candidate_order);
 unsigned open_valid=0,clear=0,routed=0,built=0,endpoint_valid=0;
 float closest_endpoint=INFINITY;
 for(unsigned i=0;i<n;++i) {
  DoorGround goal=candidates[i].point;
  DoorQueryResult result={0};
  if(!door_action_at(human,door,goal,&result,choice))continue;
  ++open_valid;
  if(!door_point_clear((void*)finder,goal,door_move_mask))continue;
  ++clear;
  DoorRoutePoint route[DOOR_ROUTE_CAPACITY];
  int count=0;
  if(!door_find_move_route((void*)finder,width,height,start,goal,route,&count))continue;
  ++routed;
  if(position_build_solo(&position_request,human,body,goal,route,count,true)) {
   ++built;
   bool native_handles_door=position_native_handles_door(&position_request,door,choice);
   const float *end=(const float*)position_request.arrays[0]+3*(position_request.count-1);
   DoorGround actual={end[0],end[2]};
   DoorCandidate actual_candidate;
   // Like Click to Move, allow up to 0.4 m of endpoint adjustment. The
   // adjusted endpoint must still open this exact door in the selected tier.
   float offset=hypotf(actual.x-goal.x,actual.z-goal.z);
   closest_endpoint=fminf(closest_endpoint,offset);
   bool valid=door_local_candidate(g,actual,start,&actual_candidate)&&
              actual_candidate.tier==candidates[i].tier&&
              offset<=.40f&&
              door_point_clear((void*)finder,actual,door_move_mask);
   if(valid&&!native_handles_door)valid=door_action_at(human,door,actual,&result,choice);
   if(valid)++endpoint_valid;
   if(valid&&(native_handles_door||
      position_prepare_door_action(owner,door,g->center,choice,&result))) {
    position_request.native_door_action=native_handles_door;
    api->Log("Door solo: door=%u cursor side=%+.0f setup=%s start=(%.2f,%.2f) goal=(%.2f,%.2f) endpoint=(%.2f,%.2f) lateral=%.2f route=%s waypoints=%d.",
             door,g->side,actual_candidate.tier?"front":"selected jamb",
             start.x,start.z,goal.x,goal.z,actual.x,actual.z,actual_candidate.lateral,count?"Pathfinder::GetPath":"direct",position_request.count);
    return true;
   }
  }
  position_free(&position_request);
 }
 api->Log("Door solo: door=%u cursor side=%+.0f candidates=%u open-valid=%u clear=%u routed=%u built=%u endpoint-valid=%u closest endpoint offset=%.2f; no plan accepted.",
          door,g->side,n,open_valid,clear,routed,built,endpoint_valid,closest_endpoint);
 return false;
}
#endif

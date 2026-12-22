#ifndef R5K_DOOR_BUDDY_ROUTE_H
#define R5K_DOOR_BUDDY_ROUTE_H

typedef struct {
 uint32_t struct_size;
 float (*friendly_spacing)(void);
} DoorSolidSpacing;

static float position_buddy_core_spacing(void) {
 const DoorSolidSpacing *solid=api->GetInterface?api->GetInterface("Rake5000.SolidCharacters.Spacing",1,NULL):NULL;
 if(solid&&solid->struct_size>=sizeof *solid&&solid->friendly_spacing) {
  float current=solid->friendly_spacing();
  if(isfinite(current)&&current>=0)return current;
 }
 return .20f;
}

static float door_distance_to_leg(DoorGround point,DoorGround start,DoorGround end) {
 float dx=end.x-start.x,dz=end.z-start.z,length=dx*dx+dz*dz;
 float t=length>0?((point.x-start.x)*dx+(point.z-start.z)*dz)/length:0;
 t=fminf(1,fmaxf(0,t));
 return hypotf(point.x-start.x-t*dx,point.z-start.z-t*dz);
}

static bool position_buddy_gap(DoorGround opening,DoorGround goal,float spacing) {
 float separation=hypotf(goal.x-opening.x,goal.z-opening.z);
 return isfinite(separation)&&separation>=spacing;
}

static bool position_buddy_off_route(const PositionPlan *opener,DoorGround goal,float spacing) {
 const float *route=opener->arrays[0];
 float approach_length=0;
 for(int i=opener->staging_index;i>=1&&approach_length<.75f;--i) {
  DoorGround a={route[3*(i-1)],route[3*(i-1)+2]},b={route[3*i],route[3*i+2]};
  if(door_distance_to_leg(goal,a,b)<spacing)return false;
  approach_length+=hypotf(b.x-a.x,b.z-a.z);
 }
 for(int i=opener->staging_index+1;i<opener->count;++i) {
  DoorGround a={route[3*(i-1)],route[3*(i-1)+2]},b={route[3*i],route[3*i+2]};
  if(door_distance_to_leg(goal,a,b)<spacing)return false;
 }
 return true;
}

static bool position_buddy_has_sight(void *finder,DoorGround start,DoorGround opening,
                                    const DoorGeometry *g,float spacing) {
 // The target door is closed while plotting. Check the unobstructed line
 // toward the near side of the opening, one navigation cell off the wall.
 float depth=.30f*g->face;
 DoorGround target={g->center[0]+g->normal[0]*depth,g->center[1]+g->normal[1]*depth};
 return door_distance_to_leg(opening,start,target)>=spacing*.5f+.025f&&
        !door_line_blocked(finder,start,target,door_vision_mask);
}

typedef struct {DoorGround point;float gap;unsigned ring,rank;} DoorBuddyCandidate;
static int position_buddy_distance_order(const void *left,const void *right) {
 const DoorBuddyCandidate *a=left,*b=right;
 if(a->ring!=b->ring)return a->ring<b->ring?-1:1;
 if(a->rank!=b->rank)return a->rank<b->rank?-1:1;
 return (a->gap>b->gap)-(a->gap<b->gap);
}

static unsigned position_rank_buddy(void *finder,const PositionPlan *opener,
                                    DoorGround opening,DoorGround point,float spacing) {
 const DoorGeometry *g=&opener->geometry;
 float back=(point.x-opening.x)*(opening.x-g->center[0])+(point.z-opening.z)*(opening.z-g->center[1]);
 bool off_route=position_buddy_off_route(opener,point,spacing);
 bool sight=position_buddy_has_sight(finder,point,opening,g,spacing);
 return off_route&&sight?(back>=0?0u:1u):off_route?(back>=0?2u:3u):4u;
}

static void position_find_buddy(uintptr_t client,uintptr_t human,const PositionPlan *opener) {
 uint32_t id=nearest_door_buddy(human,client),verified=0;
 uintptr_t buddy=0,finder=0;
 int width=0,height=0;
 float body[3];
 if(!id) {
  api->Log("Door buddy: no eligible teammate.");
  return;
 }
 if(id>=door_entity_limit||!read_at(client+0x2e8+id*8,&buddy,8)||
    !friendly_human(buddy,client,&verified)||verified!=id||!read_at(buddy+108,body,12)||
    !read_at(client+24,&finder,8)||!finder||!read_at(finder,&width,4)||!read_at(finder+4,&height,4)||
    width<=0||height<=0)return;

 const DoorGeometry *g=&opener->geometry;
 const float *end=(const float*)opener->arrays[0]+3*opener->staging_index;
 DoorGround start={body[0],body[2]},opening={end[0],end[2]};
 float core=position_buddy_core_spacing(),spacing=core+.05f;
 enum { SPOKES=16, RINGS=32 };
 const float ring_step=.05f, endpoint_tolerance=.40f, tie_gap=.02f;
 DoorBuddyCandidate candidates[SPOKES*RINGS+1];
 unsigned n=0;
 float start_gap=hypotf(start.x-opening.x,start.z-opening.z);
 if(start_gap>=spacing&&start_gap<=spacing+(RINGS-1)*ring_step) {
  unsigned ring=(unsigned)ceilf((start_gap-spacing)/ring_step);
  candidates[n++]=(DoorBuddyCandidate){start,start_gap,ring,position_rank_buddy((void*)finder,opener,opening,start,spacing)};
 }
 for(unsigned spoke=0;spoke<SPOKES;++spoke) {
  float angle=6.28318530718f*spoke/SPOKES;
  float x=g->normal[0]*g->face*cosf(angle)+g->along[0]*sinf(angle);
  float z=g->normal[1]*g->face*cosf(angle)+g->along[1]*sinf(angle);
  for(unsigned ring=0;ring<RINGS;++ring) {
   float gap=spacing+ring*ring_step;
   DoorGround point={opening.x+x*gap,opening.z+z*gap};
   candidates[n++]=(DoorBuddyCandidate){point,gap,ring,position_rank_buddy((void*)finder,opener,opening,point,spacing)};
  }
 }
 qsort(candidates,n,sizeof candidates[0],position_buddy_distance_order);
 unsigned routed=0,built=0,best_rank=0,best_ring=0;
 float best_gap=INFINITY;
 for(unsigned i=0;i<n;++i) {
  if(candidates[i].gap>best_gap+endpoint_tolerance+tie_gap||
     (best_gap<=spacing+tie_gap&&candidates[i].ring>best_ring))break;
  DoorGround goal=candidates[i].point;
  DoorRoutePoint route[DOOR_ROUTE_CAPACITY];
  int count=0;
  if(!door_find_move_route((void*)finder,width,height,start,goal,route,&count))continue;
  ++routed;
  PositionPlan probe={0};
  if(position_build_solo(&probe,buddy,body,goal,route,count,true)) {
   ++built;
   const float *actual=(const float*)probe.arrays[0]+3*(probe.count-1);
   DoorGround stage={actual[0],actual[2]};
   if(hypotf(stage.x-goal.x,stage.z-goal.z)<=endpoint_tolerance&&position_buddy_gap(opening,stage,spacing-.005f)) {
    float gap=hypotf(stage.x-opening.x,stage.z-opening.z);
    unsigned rank=position_rank_buddy((void*)finder,opener,opening,stage,spacing);
    if(gap+tie_gap<best_gap||(fabsf(gap-best_gap)<=tie_gap&&rank<best_rank)) {
     position_free(&position_buddy);
     position_buddy=probe;
     best_gap=gap;best_rank=rank;best_ring=candidates[i].ring;
     continue;
    }
   }
  }
  position_free(&probe);
 }
 if(position_buddy.count) {
  const float *stage=(const float*)position_buddy.arrays[0]+3*(position_buddy.count-1);
  position_buddy.owner=id;
  position_buddy.staging_index=position_buddy.count-1;
  position_buddy.staging_native_count=position_buddy.native_action_count;
  position_buddy.active=true;
  position_buddy.native_door_action=position_native_handles_door(&position_buddy,opener->door,(DoorActionChoice){0});
  position_seed_door_look(&position_buddy,g,body,id);
  float marker[3]={stage[0],.11f,stage[2]};
  memcpy(position_buddy.look+60,marker,12);
  memcpy(position_buddy.look+72,&position_buddy.staging_index,4);
  api->Log("Door buddy: trooper=%u endpoint=(%.2f,%.2f) core-spacing=%.2f requested gap=%.2f actual gap=%.2f points=%d.",
           id,stage[0],stage[2],core,spacing,best_gap,position_buddy.count);
  return;
 }
 api->Log("Door buddy: no reachable setup for trooper %u (candidates=%u routed=%u built=%u); using solo opening.",
          id,n,routed,built);
}

static bool position_append_check_leg(PositionPlan *plan,const PositionPlan *leg) {
 int index=plan->count-1;
 int count=index+leg->count;
 if(leg->count<2||index<0||count>8192||
    leg->native_action_count>DOOR_NATIVE_ACTION_CAPACITY-plan->native_action_count)return false;
 for(int i=0;i<leg->native_action_count;++i) {
  const unsigned char *action=leg->native_actions+(size_t)i*DOOR_ACTION_SIZE;
  int point=-1;memcpy(&point,action+72,4);
  if(point<0||point>=leg->count)return false;
 }
 for(unsigned i=0;i<2;++i)
  memcpy((char*)plan->arrays[i]+(size_t)plan->count*12,(char*)leg->arrays[i]+12,(size_t)(leg->count-1)*12);
 for(int i=0;i<leg->native_action_count;++i) {
  const unsigned char *action=leg->native_actions+(size_t)i*DOOR_ACTION_SIZE;
  unsigned char *copy=plan->native_actions+(size_t)plan->native_action_count++*DOOR_ACTION_SIZE;
  int point=0;
  memcpy(copy,action,DOOR_ACTION_SIZE);
  memcpy(&point,copy+72,4);point+=index;memcpy(copy+72,&point,4);
 }
 plan->count=count;
 return true;
}

static void position_append_buddy_check(uintptr_t client,const PositionPlan *opener) {
 PositionPlan *buddy=&position_buddy;
 uintptr_t human=0,finder=0;
 int width=0,height=0;
 if(!read_at(client+0x2e8+buddy->owner*8,&human,8)||!human||!read_at(client+24,&finder,8)||!finder||
    !read_at(finder,&width,4)||!read_at(finder+4,&height,4)||width<=0||height<=0)return;
 const DoorGeometry *g=&opener->geometry;
 const float *stage=(const float*)buddy->arrays[0]+3*buddy->staging_index;
 const float *end=(const float*)opener->arrays[0]+3*(opener->count-1);
 DoorGround start={stage[0],stage[2]},opener_end={end[0],end[2]};
 float spacing=fmaxf(position_buddy_core_spacing(),.025f);
 static const float depths[]={1.0f,1.25f,1.5f,.75f};
 for(unsigned i=0;i<sizeof depths/sizeof depths[0];++i) {
  float offset=depths[i]*g->face;
  DoorGround goal={g->center[0]+g->normal[0]*offset,g->center[1]+g->normal[1]*offset};
  DoorRoutePoint route[DOOR_ROUTE_CAPACITY];
  int count=0;
  if(!door_find_move_route((void*)finder,width,height,start,goal,route,&count))continue;
  PositionPlan leg={0};
  bool built=position_build_solo(&leg,human,stage,goal,route,count,true);
  bool appended=false;
  if(built&&leg.count>=2&&!position_native_handles_door(&leg,opener->door,(DoorActionChoice){0})) {
   const float *points=leg.arrays[0],*last=points+3*(leg.count-1);
   DoorGround finish={last[0],last[2]};
   appended=hypotf(finish.x-goal.x,finish.z-goal.z)<=.40f&&
       position_buddy_gap(opener_end,finish,spacing)&&door_retreat_outside(g,points,leg.count)&&
       position_append_check_leg(buddy,&leg);
  }
  position_free(&leg);
  if(appended) {
   float aim[3]={g->center[0]+g->along[0]*g->side*g->half*.5f,0,
                 g->center[1]+g->along[1]*g->side*g->half*.5f};
   memcpy(buddy->look+8,aim,12);
   api->Log("Door buddy: center-check queued for trooper %u after D.",buddy->owner);
   return;
  }
 }
 api->Log("Door buddy: center-check unavailable for trooper %u; holding at setup.",buddy->owner);
}
#endif

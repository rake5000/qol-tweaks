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

static bool position_buddy_clear(const PositionPlan *opener,DoorGround goal,float spacing) {
 const DoorGeometry *g=&opener->geometry;
 const float *route=opener->arrays[0],*end=route+3*opener->staging_index;
 DoorGround opening={end[0],end[2]};
 float separation=hypotf(goal.x-opening.x,goal.z-opening.z);
 float back=((goal.x-opening.x)*g->normal[0]+(goal.z-opening.z)*g->normal[1])*g->face;
 if(!isfinite(separation)||separation<spacing||separation>1.5f||back<-.025f)return false;

 // Leave room for the opener to finish the approach and take the retreat.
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

typedef struct {DoorGround point;float gap;} DoorBuddyCandidate;
static int position_buddy_distance_order(const void *left,const void *right) {
 const DoorBuddyCandidate *a=left,*b=right;
 return (a->gap>b->gap)-(a->gap<b->gap);
}

static void position_find_buddy(uintptr_t client,uintptr_t human,const PositionPlan *opener) {
 uint32_t id=nearest_door_buddy(human,client),verified=0;
 uintptr_t buddy=0,finder=0;
 int width=0,height=0;
 float body[3];
 if(!id) {
  api->Log("Door buddy: no eligible teammate within 1.50 m of the opener.");
  return;
 }
 if(id>=door_entity_limit||!read_at(client+0x2e8+id*8,&buddy,8)||
    !friendly_human(buddy,client,&verified)||verified!=id||!read_at(buddy+108,body,12)||
    !read_at(client+24,&finder,8)||!finder||!read_at(finder,&width,4)||!read_at(finder+4,&height,4)||
    width<=0||height<=0)return;

 const DoorGeometry *g=&opener->geometry;
 const float *end=(const float*)opener->arrays[0]+3*opener->staging_index;
 DoorGround start={body[0],body[2]},opening={end[0],end[2]};
 float core=position_buddy_core_spacing(),spacing=core+.025f;
 float preferred=fmaxf(spacing,door_buddy_spacing)*g->face;
 DoorGround ideal={opening.x+g->normal[0]*preferred,opening.z+g->normal[1]*preferred};
 DoorBuddyCandidate candidates[627];
 unsigned n=0;
 candidates[n++]=(DoorBuddyCandidate){ideal,0};
 if(position_buddy_clear(opener,start,spacing))
  candidates[n++]=(DoorBuddyCandidate){start,hypotf(start.x-opening.x,start.z-opening.z)};
 for(int z=-12;z<=12;++z)for(int x=-12;x<=12;++x) {
  DoorGround point={opening.x+x*.125f,opening.z+z*.125f};
  if(position_buddy_clear(opener,point,spacing))
   candidates[n++]=(DoorBuddyCandidate){point,hypotf(point.x-opening.x,point.z-opening.z)};
 }
 qsort(candidates+1,n-1,sizeof candidates[0],position_buddy_distance_order);
 unsigned routed=0,built=0;
 // Prefer sight at the ideal setup or a nearby alternative. If none can
 // see the closed doorway, use the closest reachable spacing-safe setup.
 for(unsigned pass=0;pass<2;++pass) {
  for(unsigned i=pass==0?0:1;i<n;++i) {
   DoorGround goal=candidates[i].point;
   DoorRoutePoint route[DOOR_ROUTE_CAPACITY];
   int count=0;
   if(!position_buddy_clear(opener,goal,spacing)||
      (pass==0&&!position_buddy_has_sight((void*)finder,goal,opening,g,spacing))||
      !door_find_move_route((void*)finder,width,height,start,goal,route,&count))continue;
   ++routed;
   if(position_build_solo(&position_buddy,buddy,body,goal,route,count,true)&&
      !position_native_handles_door(&position_buddy,opener->door)) {
    ++built;
    const float *actual=(const float*)position_buddy.arrays[0]+3*(position_buddy.count-1);
    DoorGround stage={actual[0],actual[2]};
    if(hypotf(stage.x-goal.x,stage.z-goal.z)<=.40f&&position_buddy_clear(opener,stage,spacing)&&
       (pass!=0||position_buddy_has_sight((void*)finder,stage,opening,g,spacing))) {
     position_buddy.owner=id;
     position_buddy.staging_index=position_buddy.count-1;
     position_buddy.active=true;
     position_seed_door_look(&position_buddy,g,body,id);
     api->Log("Door buddy: trooper=%u endpoint=(%.2f,%.2f) core-spacing=%.2f gap=%.2f route points=%d setup=%s.",
              id,stage.x,stage.z,core,hypotf(stage.x-opening.x,stage.z-opening.z),position_buddy.count,
              pass?"closest reachable":"clear sightline");
     return;
    }
   }
   position_free(&position_buddy);
  }
 }
 api->Log("Door buddy: no reachable setup for trooper %u (candidates=%u routed=%u built=%u); using solo opening.",
          id,n,routed,built);
}
#endif

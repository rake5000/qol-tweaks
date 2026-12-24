#ifndef R5K_DOOR_SOLO_RETREAT_H
#define R5K_DOOR_SOLO_RETREAT_H

static void door_arm_retreat(uintptr_t client,uintptr_t map,uintptr_t human,uint32_t owner) {
 int count=position_request.count;
 const float *points=position_request.arrays[0];
 uintptr_t door=0,live=0;
 if(count<1||!read_at(client+0x2e8+position_request.door*8,&door,8)||!door||
    !read_at(human+0xd90+48,&live,8)||!live)return;
 DoorRetreat *slot=NULL;
 for(unsigned i=0;i<sizeof door_retreats/sizeof door_retreats[0];++i) {
  DoorRetreat *r=&door_retreats[i];
  if(r->owner==owner){slot=r;break;}
  if(!slot&&!r->owner)slot=r;
 }
 if(!slot)return;
 const float *end=points+(count-1)*3;
 *slot=(DoorRetreat){.client=client,.map=map,.human=human,.door_entity=door,.path_points=live,
                   .owner=owner,.door=position_request.door,.geometry=position_request.geometry,
                   .opening={end[0],end[2]},.count=count,.until=GetTickCount64()+120000};
 memcpy(slot->first,points,12);
 memcpy(slot->middle,points+3*(count/2),12);
}

static bool door_retreat_same_plan(const DoorRetreat *r,const float body[3],bool opened) {
 uintptr_t path=r->human+0xd90,points=0;
 int count=0,edit=-1;
 float first[3],middle[3],end[3];
 if(!read_at(r->human+3460,&edit,4)||edit!=0||!read_at(path+56,&count,4))return false;
 if(count==0)return opened;
 if(count<0||count>8192||!read_at(path+48,&points,8)||!points||
    !read_at(points+(uintptr_t)(count-1)*12,end,12))return false;
 if(opened&&count==1&&hypotf(end[0]-body[0],end[2]-body[2])<.1f)return true;
 return count==r->count&&points==r->path_points&&
        read_at(points,first,12)&&read_at(points+(uintptr_t)(count/2)*12,middle,12)&&
        hypotf(first[0]-r->first[0],first[2]-r->first[2])<.04f&&
        hypotf(middle[0]-r->middle[0],middle[2]-r->middle[2])<.04f&&
        hypotf(end[0]-r->opening[0],end[2]-r->opening[1])<.04f;
}

static bool door_retreat_outside(const DoorGeometry *g,const float *points,int count) {
 for(int i=0;i<count;++i) {
  float dx=points[3*i]-g->center[0],dz=points[3*i+2]-g->center[1];
  float front=(dx*g->normal[0]+dz*g->normal[1])*g->face;
  if(!isfinite(front)||front<.05f)return false;
 }
 return true;
}

static bool door_plan_retreat(PositionPlan *plan,uintptr_t client,uintptr_t human,
                              const DoorGeometry *g,const float body[3]) {
 uintptr_t finder=0;
 int width=0,height=0;
 if(!door_get_path||!read_at(client+24,&finder,8)||!finder||
    !read_at(finder,&width,4)||!read_at(finder+4,&height,4)||width<=0||height<=0)return false;

 DoorGround start={body[0],body[2]};
 float distance=door_sidestep_distance;
 if(!isfinite(distance)||distance<.1f||distance>3||!door_point_clear((void*)finder,start,door_move_mask))return false;
 static const float directions[][2]={{1,0},{.7071f,.7071f},{0,1}};
 for(unsigned range=0;range<2;++range) {
  float step=distance*(range==0?1:.5f);
  if(step<.10f)break;
  for(unsigned i=0;i<sizeof directions/sizeof directions[0];++i) {
   float along=directions[i][0]*g->side*step,back=directions[i][1]*g->face*step;
   DoorGround goal={start.x+g->along[0]*along+g->normal[0]*back,
                    start.z+g->along[1]*along+g->normal[1]*back};
   DoorRoutePoint route[DOOR_ROUTE_CAPACITY];
   int count=0;
   if(!door_find_move_route((void*)finder,width,height,start,goal,route,&count))continue;
   if(position_build_solo(plan,human,body,goal,route,count,false)&&plan->count>=2) {
    const float *points=plan->arrays[0];
    const float *end=points+(plan->count-1)*3;
    if(hypotf(end[0]-goal.x,end[2]-goal.z)<.08f&&
       hypotf(end[0]-start.x,end[2]-start.z)>=step*.5f&&
       door_retreat_outside(g,points,plan->count)) {
     return true;
    }
   }
   position_free(plan);
  }
 }
 return false;
}

static void door_prepare_arrival_look(void) {
 const float *points=position_request.arrays[0];
 const DoorGeometry *g=&position_request.geometry;
 int opening=position_request.staging_index;
 position_seed_door_look(&position_request,g,points,position_request.owner);
 unsigned char *pie=position_request.look+168;
 memcpy(pie,position_request.look,84);
 memcpy(pie+60,position_request.look+84+60,12);
 memcpy(pie+72,&opening,4);
}

static bool door_queue_retreat(uintptr_t human) {
 if(!door_sync_hold_ready)return false;
 int opening=position_request.count-1;
 float *points=position_request.arrays[0];
 PositionPlan retreat={0};
 const DoorGeometry *g=&position_request.geometry;
 if(!door_plan_retreat(&retreat,position_request.client,human,g,points+opening*3))return false;
 int legs=retreat.count-1;
 if(opening+1+legs>8192){position_free(&retreat);return false;}
 memcpy(points+(opening+1)*3,(float*)retreat.arrays[0]+3,(size_t)legs*12);
 memcpy((char*)position_request.arrays[1]+(opening+1)*12,(char*)retreat.arrays[1]+12,(size_t)legs*12);
 position_request.count+=legs;
 position_free(&retreat);
 return true;
}

static void door_retreat_post(void) {
 bool pending_retreat=false;
 for(unsigned i=0;i<sizeof door_retreats/sizeof door_retreats[0];++i)
  if(door_retreats[i].owner){pending_retreat=true;break;}
 if(!pending_retreat)return;
 state s={0};HWND window=NULL;
 uintptr_t client=0,map=0;
 if(!get_state(&s)||!s.playing||!read_at(door_client_slot,&client,8)||!client||
    !read_at(client+0x28,&map,8)||!map) {
  memset(door_retreats,0,sizeof door_retreats);
  return;
 }
 bool can_issue=!s.other_panel&&!s.wheel_open&&game_foreground(&window)&&window==hooked_window;
 ULONGLONG now=GetTickCount64();
 for(unsigned i=0;i<sizeof door_retreats/sizeof door_retreats[0];++i) {
  DoorRetreat *r=&door_retreats[i];
  if(!r->owner)continue;
  uintptr_t human=0,door=0;
  unsigned char opened=0;
  uint32_t owner=0;
  float body[3];
  if(client!=r->client||map!=r->map||now>=r->until||
     !read_at(client+0x2e8+r->owner*8,&human,8)||human!=r->human||
     !friendly_human(human,client,&owner)||owner!=r->owner||
     !read_at(client+0x2e8+r->door*8,&door,8)||door!=r->door_entity||
     !read_at(door+496,&opened,1)||!read_at(human+108,body,12)) {
   r->owner=0;
   continue;
  }
  if(!door_retreat_same_plan(r,body,opened!=0)) {
   api->Log("Door solo: retreat cancelled after plan changed for trooper %u.",owner);
   r->owner=0;
   continue;
  }
  if(!opened||hypotf(body[0]-r->opening[0],body[2]-r->opening[1])>.25f)continue;
  if(!r->opened_since)r->opened_since=now;
  if(now-r->opened_since>2000) {
   api->Log("Door solo: retreat expired waiting for Open to finish for trooper %u.",owner);
   r->owner=0;
   continue;
  }
  if(!can_issue||atomic_load(&clear_all_requested)||atomic_load(&clear_body_id)==owner||
     !position_no_actions(client,owner,r->count))continue;
  r->owner=0;
  PositionPlan plan={0};
  bool sent=door_plan_retreat(&plan,client,human,&r->geometry,body)&&position_commit_plan(human,&plan);
  if(sent) {
   typedef void(*notify_fn)(void*,void*,int,int,int,void*,bool);
   ((notify_fn)path_notify_fn)((void*)human,(void*)(human+0xd90),0,plan.count,0,NULL,false);
  }
  position_free(&plan);
  api->Log("Door solo: retreat %s for trooper %u.",sent?"submitted":"unavailable",owner);
 }
}
#endif

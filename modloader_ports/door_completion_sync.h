#ifndef R5K_DOOR_COMPLETION_SYNC_H
#define R5K_DOOR_COMPLETION_SYNC_H
// Track plans published by O. Only paired plans participate in barrier relocation.
typedef struct {
 uint32_t owner,door;float target[2];
 uintptr_t human,opening,barrier;
 uint32_t opening_id,barrier_id,hold_tick;
 int opening_index;
 bool paired,hold_started,hold_expired,logged_standing,logged_facing;
} DoorSyncPlan;
static SRWLOCK door_sync_lock=SRWLOCK_INIT;
static DoorSyncPlan door_sync_plans[32];static uintptr_t door_sync_map;static unsigned door_sync_slot;
static void door_sync_track(uintptr_t map,uint32_t owner,uint32_t door,const float target[2],bool paired,int opening_index) {
 AcquireSRWLockExclusive(&door_sync_lock);
 if(map!=door_sync_map){memset(door_sync_plans,0,sizeof door_sync_plans);door_sync_map=map;door_sync_slot=0;}
 unsigned slot=32;
 for(unsigned i=0;i<32;++i)if(door_sync_plans[i].owner==owner){slot=i;break;}
 bool tracked=paired||opening_index>=0;
 if(slot==32){if(!tracked){ReleaseSRWLockExclusive(&door_sync_lock);return;}slot=door_sync_slot++%32;}
 door_sync_plans[slot]=(DoorSyncPlan){.owner=tracked?owner:0,.door=door,.target={target[0],target[1]},
  .opening_index=opening_index,.paired=paired};
 ReleaseSRWLockExclusive(&door_sync_lock);
}
static bool door_sync_reorder(uintptr_t *items,int count,uintptr_t barrier,uintptr_t opening) {
 if(count<2||count>4096||!barrier||!opening||barrier==opening)return false;
 int b=-1,o=-1;for(int i=0;i<count;++i){if(items[i]==barrier)b=i;if(items[i]==opening)o=i;}
 // Original native sync inserts ahead of the D look; move only forward.
 if(b<0||o<0||b>=o)return false;
 memmove(items+b,items+b+1,(SIZE_T)(o-b)*sizeof(*items));items[o]=barrier;return true;
}
#ifdef R5K_QOL_UI
// 114-A and B TryToSyncAfterWaypoint create the barrier at the actor's
// current origin, in both Entity_Common's transform and sActionWP::origin.
// Reordering it after Open also requires moving that saved anchor. Use the
// authoritative route point, not the elevated client action marker.
typedef void (*DoorSyncTransformFn)(void *,const float *,const float *,float);
static DoorSyncTransformFn door_sync_transform;
static bool door_sync_open_anchor(uintptr_t human,uintptr_t opening,int index,float out[3]){
 uintptr_t points=0;int count=0;float marker[3],point[3];
 if(index<0||index>=8192||!read_at(human+0x180,&count,4)||count<1||count>8192||index>=count||
    !read_at(human+0x178,&points,8)||!points||
    !read_at(points+(uintptr_t)index*12,point,12)||!read_at(opening+0x178,marker,12))return false;
 for(unsigned i=0;i<3;i++)if(!isfinite(point[i])||!isfinite(marker[i]))return false;
 // The server quantizes the route when it receives the client plan.
 // The XZ marker and the authoritative point must still agree.
 if(hypotf(point[0]-marker[0],point[2]-marker[2])>.03f)return false;
 memcpy(out,point,12);return true;
}
static bool door_sync_reanchor(uintptr_t human,uintptr_t opening,uintptr_t barrier,int index){
 if(!door_sync_transform)return false;
 float anchor[3],old[3],entity[3],basis[9],matrix[9],scale=0;
 if(!door_sync_open_anchor(human,opening,index,anchor)||
    !read_at(barrier+0x178,old,12)||!read_at(barrier+108,entity,12)||
    !read_at(barrier+120,basis,sizeof basis)||!read_at(barrier+156,&scale,4)||
    !isfinite(scale)||scale<=0)return false;
 for(unsigned i=0;i<3;i++)if(!isfinite(old[i])||!isfinite(entity[i])||fabsf(old[i]-entity[i])>.01f)return false;
 // Native transform consumes columns of the row-major 3x3 matrix.
 // Preserve the barrier's own basis and scale, only change translation.
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++){
  float v=basis[j*3+i];if(!isfinite(v))return false;matrix[i*3+j]=v;
 }
 SIZE_T written=0;
 if(!WriteProcessMemory(GetCurrentProcess(),(void*)(barrier+0x178),anchor,12,&written)||written!=12)return false;
 door_sync_transform((void*)barrier,anchor,matrix,scale);
 return true;
}
// 114-B and 115 handoff: the door command drains its queue and clears
// standing before Open is disabled/deleted. Hold through Open and the
// relocated barrier for paired O, or through Open alone for solo O.
static bool door_sync_hold_ready;
// 115 evaluates standing twice around the movement branch and once after collision.
static const uintptr_t door_sync_returns_115[]={0x2d6229,0x2d6278,0x2d62a0,0x2d6386,0x2eccbf};
static bool door_sync_hold_caller(uintptr_t caller){
 if(qol_build_115){
  for(unsigned i=0;i<sizeof door_sync_returns_115/sizeof *door_sync_returns_115;i++)
   if(door_sync_returns_115[i]==caller)return true;
  return false;
 }
 return caller==0x2a82f5||caller==0x2a8345||caller==0x2a837f||caller==0x2be758;
}
static bool door_sync_hold_window(DoorSyncPlan *p,uint32_t tick,bool start){
 if(p->hold_expired)return false;
 if(!p->hold_started){
  if(!start)return false;
  p->hold_started=true;p->hold_tick=tick;
 }
 if((uint32_t)(tick-p->hold_tick)>=120u){p->hold_expired=true;return false;}
 return true;
}
static bool door_sync_solo_pie(const DoorSyncPlan *plan,uintptr_t pie){
 uint32_t type=0,owner=0,code=0;int index=-1;float target[3];
 return pie&&read_at(pie+0x13c,&type,4)&&type==6&&
  read_at(pie+0x16c,&owner,4)&&owner==plan->owner&&
  read_at(pie+0x174,&code,4)&&code==0&&
  read_at(pie+0x184,&index,4)&&index==plan->opening_index&&
  read_at(pie+0x144,target,12)&&fabsf(target[0]-plan->target[0])<.001f&&
  fabsf(target[2]-plan->target[1])<.001f;
}
static void door_sync_arm_handoff(uintptr_t human,uintptr_t opening,uintptr_t barrier,int index){
 if(!door_sync_hold_ready)return;
 uint32_t owner=0,oid=0,bid=0;
 if(!read_at(human+16,&owner,4)||!read_at(opening+16,&oid,4)||!read_at(barrier+16,&bid,4)||!oid||!bid)return;
 AcquireSRWLockExclusive(&door_sync_lock);
 for(unsigned i=0;i<32;++i){
  DoorSyncPlan *p=&door_sync_plans[i];
  if(p->owner!=owner||!p->paired)continue;
  p->human=human;p->opening=opening;p->barrier=barrier;
  p->opening_id=oid;p->barrier_id=bid;p->opening_index=index;
  p->hold_started=false;p->hold_expired=false;p->logged_standing=p->logged_facing=false;break;
 }
 ReleaseSRWLockExclusive(&door_sync_lock);
}
static bool door_sync_hold_handoff(uintptr_t human,bool facing){
 if(!enabled||!door_sync_hold_ready||!human)return false;
 bool hold=false,started=false,expired=false,report=false,paired=false;uint32_t owner=0,tick=0;
 AcquireSRWLockExclusive(&door_sync_lock);
 for(unsigned i=0;i<32;++i){
  DoorSyncPlan *p=&door_sync_plans[i];
  if(!p->owner||(p->paired&&p->human!=human)||p->hold_expired)continue;
  if(!owner&&!read_at(human+16,&owner,4))break;
  if(owner!=p->owner)continue;
  uintptr_t client=0,map=0,server=0,list=0,head=0,next=0;
  uint32_t id=0,type=0,flags=0,q1=0,q2=0,move=0,door=0;
  int count=0,index=-1,action_index=-1;
  if(!read_at(door_client_slot,&client,8)||!client||!read_at(client+0x28,&map,8)||map!=door_sync_map||
     !read_at(image+(qol_build_115?0x10ee298:0x103bc18),&server,8)||!server||!read_at(server+8,&tick,4)||
     !read_at(human+0x1538,&count,4)||count<1||count>4096||
     !read_at(human+0x1530,&list,8)||!list||!read_at(list,&head,8)||!head||
     !read_at(head+16,&id,4)||!read_at(head+0x13c,&type,4)||
     !read_at(head+0x170,&flags,4)||!read_at(head+0x184,&action_index,4)||
     !read_at(human+0x15c,&index,4)||!read_at(human+0x1fc,&move,4)||
     !read_at(human+0x1218,&q1,4)||!read_at(human+0x121c,&q2,4))break;
  if(!p->paired&&p->hold_started&&(head!=p->opening||id!=p->opening_id)){
   p->owner=0;
   break;
  }
  if(action_index!=p->opening_index||index!=p->opening_index+1||q1!=q2)break;
  bool opening=type==21&&(flags&2)&&read_at(head+0x140,&door,4)&&door==p->door&&
    count>1&&read_at(list+8,&next,8);
  if(p->paired){
   opening=opening&&head==p->opening&&id==p->opening_id&&next==p->barrier;
   bool barrier=head==p->barrier&&id==p->barrier_id&&type==18;
   if(!opening&&!barrier)break;
  }else if(!opening||count!=2||!door_sync_solo_pie(p,next)){
   if(p->hold_started)p->owner=0;
   break;
  }
  bool was_started=p->hold_started;
  hold=door_sync_hold_window(p,tick,(move&1)==0);
  started=!was_started&&p->hold_started;expired=p->hold_expired;
  if(hold&&qol_build_115){
   bool *logged=facing?&p->logged_facing:&p->logged_standing;
   report=!*logged;*logged=true;paired=p->paired;
  }
  if(started&&!p->paired){p->opening=head;p->opening_id=id;}
  break;
 }
 ReleaseSRWLockExclusive(&door_sync_lock);
 if(report)api->Log("DOOR-115 %s %s hold active owner=%u tick=%u",paired?"paired":"solo",facing?"facing":"standing",owner,tick);
 if(expired)api->Log("DOOR-RETREAT handoff timeout owner=%u t=%u; native fallback",owner,tick);
 return hold;
}
static int door_sync_standing_pre(DK2ML_Regs *regs,void *user){
 (void)user;regs->scratch[0]=0;
 if(door_sync_hold_caller((uintptr_t)regs->stack[0]-image)&&
    door_sync_hold_handoff((uintptr_t)DK2ML_Arg(regs,0),false))regs->scratch[0]=1;
 return DK2ML_CALL_ORIGINAL;
}
static void door_sync_standing_post(DK2ML_Regs *regs,void *user){
 (void)user;if(regs->scratch[0])regs->rax=(regs->rax&~0xffull)|1;
}
static int door_sync_orientation_pre(DK2ML_Regs *regs,void *user){
 (void)user;
 // Preserve facing only during this brief, verified action handoff.
 if((uintptr_t)regs->stack[0]-image==(qol_build_115?0x2d4136:0x2a6ab1)&&
    door_sync_hold_handoff((uintptr_t)DK2ML_Arg(regs,0),true))return DK2ML_SKIP_ORIGINAL;
 return DK2ML_CALL_ORIGINAL;
}
static bool door_sync_call_matches(uintptr_t ret,uintptr_t target){
 unsigned char call[5];int32_t displacement;
 if(!read_at(image+ret-5,call,sizeof call)||call[0]!=0xe8)return false;
 memcpy(&displacement,call+1,4);
 return (intptr_t)ret+displacement==(intptr_t)target;
}
static void door_sync_install_handoff(void){
 door_sync_hold_ready=false;
 if(!qol_build_114b&&!qol_build_115)return;
 if(qol_build_115){
  for(unsigned i=0;i<sizeof door_sync_returns_115/sizeof *door_sync_returns_115;i++)
   if(!door_sync_call_matches(door_sync_returns_115[i],0x2dcca0))return;
  if(!door_sync_call_matches(0x2d4136,0x2d6ff0))return;
 }
 if(api->GetFieldOffset("Human_Server","m_moveFlags")!=0x1fc||
    api->GetFieldOffset("Human_Server","m_waypoints")!=0x148||
    api->GetFieldOffset("sActionWP","flags")!=0x34||
    (uintptr_t)api->ResolveSymbol("g_pGameServer")!=image+(qol_build_115?0x10ee298:0x103bc18))return;
 bool standing=hook_named("Human_Server::CmdMovementIsStanding",qol_build_115?0x2dcca0:0x2aede0,door_sync_standing_pre,door_sync_standing_post);
 bool orientation=hook_named("Human_Server::UpdateOrientationOnWaypoints",qol_build_115?0x2d6ff0:0x2a8fe0,door_sync_orientation_pre,NULL);
 door_sync_hold_ready=standing&&orientation;
 api->Log("Door retreat handoff guard: %s",door_sync_hold_ready?(qol_build_115?"ready (115 experimental)":"ready (114-B)"):"unavailable; native fallback");
}
static void door_sync_bind_transform(void){
 // The 115 constructor calls SetTransform. Bind the separate raw helper
 // for translation only, preserving the original 114-B correction.
 static const unsigned char entry_115[]={0x48,0x8b,0xc4,0x53,0x48,0x81,0xec,0xc0,0,0,0,0x0f,0x29,0x70,0xe8};
 static const unsigned char origin_115[]={0xf2,0x0f,0x11,0x41,0x6c};
 static const unsigned char scale_115[]={0xf3,0x0f,0x11,0x99,0x9c,0,0,0};
 // Verified from the original native constructor in both exact 114 PEs:
 // A calls 20c790 at 2d48f7; B calls 1fd8b0 at 2bcd78.
 // Both take (entity, origin, 3x3 matrix, scale) and refresh native bounds.
 static const unsigned char call_a[]={0xe8,0x94,0x7e,0xf3,0xff};
 static const unsigned char call_b[]={0xe8,0x33,0x0b,0xf4,0xff};
 static const unsigned char entry_a[]={0x40,0x55,0x53,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x8d,0x6c,0x24,0xd1};
 static const unsigned char entry_b[]={0x40,0x53,0x48,0x83,0xec,0x70,0x41,0x8b,0x00,0x48,0x8b,0xd9,0x89,0x41,0x78};
 uintptr_t fn=image+QOL_PROFILE(0x20c790,0x1fd8b0,0x21af60);
 const unsigned char *entry=QOL_PROFILE(entry_a,entry_b,entry_115);
 SIZE_T length=QOL_PROFILE(sizeof entry_a,sizeof entry_b,sizeof entry_115);
 unsigned char bytes[16];
 door_sync_transform=NULL;
 if(qol_build_115&&((uintptr_t)api->ResolveSymbol("Entity_Common::SetTransformRaw")!=fn||
    !door_sync_call_matches(0x2eaa1d,0x21a8b0)||
    !read_at(image+0x21aff8,bytes,sizeof origin_115)||memcmp(bytes,origin_115,sizeof origin_115)||
    !read_at(image+0x21b003,bytes,sizeof scale_115)||memcmp(bytes,scale_115,sizeof scale_115)))return;
 if(api->GetFieldOffset("Human_Server","m_waypoints")==0x148&&
    api->GetFieldOffset("sActionWP","origin")==60&&
    api->GetFieldOffset("Entity_Common","m_origin")==108&&
    api->GetFieldOffset("Entity_Common","m_left")==120&&
    api->GetFieldOffset("Entity_Common","m_forward")==144&&
    api->GetFieldOffset("Entity_Common","m_scale")==156&&
    (qol_build_115||(read_at(image+QOL114(0x2d48f7,0x2bcd78),bytes,5)&&!memcmp(bytes,QOL114(call_a,call_b),5)))&&
    read_at(fn,bytes,length)&&!memcmp(bytes,entry,length)){
  door_sync_transform=(DoorSyncTransformFn)fn;
 }else api->Log("Door retreat anchor correction unavailable: native transform guard rejected; retaining baseline behavior.");
}
#endif
static int door_sync_pre(DK2ML_Regs *regs,void *user) {
 (void)user;regs->scratch[0]=0;
 uintptr_t human=(uintptr_t)DK2ML_Arg(regs,0),action=(uintptr_t)DK2ML_Arg(regs,1),client=0,map=0,list=0;
 uint32_t owner=0,type=0,code=0;int count=0,index=-1;float target[3];
 if(!enabled||!read_at(door_client_slot,&client,8)||!client||!read_at(client+0x28,&map,8)||
    !read_at(action+0x13c,&type,4)||type!=6||!read_at(action+0x174,&code,4)||code!=4||
    !read_at(action+0x16c,&owner,4)||!owner||!read_at(action+0x144,target,12)||!read_at(action+0x184,&index,4))return DK2ML_CALL_ORIGINAL;
 DoorSyncPlan plan={0};
 AcquireSRWLockShared(&door_sync_lock);
 if(map&&map==door_sync_map)for(unsigned i=0;i<32;++i)if(door_sync_plans[i].paired&&door_sync_plans[i].owner==owner&&fabsf(door_sync_plans[i].target[0]-target[0])<.001f&&fabsf(door_sync_plans[i].target[1]-target[2])<.001f){plan=door_sync_plans[i];break;}
 ReleaseSRWLockShared(&door_sync_lock);
 if(!plan.owner||!read_at(human+16,&owner,4)||owner!=plan.owner||!read_at(human+0x1538,&count,4)||count<2||count>4096||!read_at(human+0x1530,&list,8)||!list)return DK2ML_CALL_ORIGINAL;
 // Only the head D look immediately followed by its same-point normal Open.
 uintptr_t first=0,opening=0;uint32_t door=0;int open_index=-1;
 if(!read_at(list,&first,8)||first!=action||!read_at(list+8,&opening,8)||!opening||
    !read_at(opening+0x13c,&type,4)||type!=21||!read_at(opening+0x140,&door,4)||door!=plan.door||
    !read_at(opening+0x184,&open_index,4)||open_index!=index)return DK2ML_CALL_ORIGINAL;
 regs->scratch[0]=human;regs->scratch[1]=opening;regs->scratch[2]=DK2ML_Arg(regs,2);regs->scratch[3]=action;
 return DK2ML_CALL_ORIGINAL;
}
static void door_sync_post(DK2ML_Regs *regs,void *user) {
 (void)user;if(!regs->scratch[0])return;
 uintptr_t human=(uintptr_t)regs->scratch[0],list=0,barrier=0;int count=0;
 if(!read_at(human+0x1538,&count,4)||count<3||count>4096||!read_at(human+0x1530,&list,8)||!list)return;
 uintptr_t items[4096];if(!read_at(list,items,(SIZE_T)count*8))return;
 for(int i=0;i<count;++i){uint32_t type=0,group=0;float sentinel=0,source=0;
  if(read_at(items[i]+0x13c,&type,4)&&type==18&&read_at(items[i]+0x188,&group,4)&&group==(uint32_t)regs->scratch[2]&&
     read_at(items[i]+0x160,&sentinel,4)&&sentinel==3.402823466e38f&&read_at(items[i]+0x164,&source,4)) {
   uint32_t id=0;if(read_at((uintptr_t)regs->scratch[3]+16,&id,4)&&source==(float)id){barrier=items[i];break;}
  }
 }
 if(!door_sync_reorder(items,count,barrier,(uintptr_t)regs->scratch[1]))return;
 // Native creation uses the owner's current/next point index. Once moved
 // after Open, retain Open's index: otherwise the following arrival-index
 // retreat pie is behind this barrier and CanTriggerWaypoint rejects it.
 int opening_index=-1,old_index=-1;
 read_at(barrier+0x184,&old_index,4);
 if(!read_at((uintptr_t)regs->scratch[1]+0x184,&opening_index,4)||opening_index<0||opening_index>=8192)return;
 SIZE_T written=0;
 if(!WriteProcessMemory(GetCurrentProcess(),(void*)(barrier+0x184),&opening_index,4,&written)||written!=4)return;
 if(WriteProcessMemory(GetCurrentProcess(),(void*)list,items,(SIZE_T)count*8,&written)&&written==(SIZE_T)count*8){
#ifdef R5K_QOL_UI
  if(hotkeys_114&&door_sync_transform){
   if(door_sync_reanchor(human,(uintptr_t)regs->scratch[1],barrier,opening_index)){
    if(qol_build_115)api->Log("DOOR-115 paired barrier reanchored index=%d",opening_index);
    door_sync_arm_handoff(human,(uintptr_t)regs->scratch[1],barrier,opening_index);
   }else api->Log("DOOR-RETREAT barrier reanchor rejected: opening route or native barrier snapshot does not match.");
  }
#endif
  QOL_TRACE("Door 1.4.2: moved native completion-sync barrier after Open (group=%u, index=%d->%d).",(unsigned)regs->scratch[2],old_index,opening_index);
 }
}
static bool install_door_completion_sync(void) {
#ifdef R5K_QOL_UI
 if(hotkeys_114){
  door_sync_bind_transform();
  bool installed=api->GetFieldOffset("Human_Server","m_actionWaypoints")==0x1528&&
  api->GetFieldOffset("ActionWP_Server","m_action")==0x13c&&
  api->GetTypeSize("List<ActionWP_Server *>")==24&&
  api->GetFieldOffset("List<ActionWP_Server *>","m_list")==8&&
  api->GetFieldOffset("List<ActionWP_Server *>","m_elements")==16&&
  hook_named("Human_Server::TryToSyncAfterWaypoint",QOL_PROFILE(0x2d46e0,0x2bcb30,0x2ea800),door_sync_pre,door_sync_post);
  if(qol_build_115)door_sync_hold_ready=false;
  if(installed&&door_sync_transform)door_sync_install_handoff();
  if(qol_build_115){
   api->Log("DOOR-115 experimental sync=%d raw=%d handoff=%d",installed,door_sync_transform!=NULL,door_sync_hold_ready);
   if(!door_sync_hold_ready)door_sync_transform=NULL;
  }
  return installed;
 }
 if(basic_113)return api->GetFieldOffset("Human_Server","m_actionWaypoints")==0x1528&&
  api->GetFieldOffset("ActionWP_Server","m_action")==0x13c&&
  hook_named("Human_Server::TryToSyncAfterWaypoint",0x2bc350,door_sync_pre,door_sync_post);
#endif
 return hook_named("Human_Server::TryToSyncAfterWaypoint",0x2ad6e0,door_sync_pre,door_sync_post);
}
#endif

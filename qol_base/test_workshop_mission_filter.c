#include <assert.h>
#include <stdlib.h>
#include "workshop_mission_filter.c"
static unsigned char card[0xa0],marker[16],table[0xc0],data[16];
static unsigned char map,stats;
static void *maps[]={&map};
static void *client;
static bool markers=true,recorded;
static void *find(void *p,const char *name){
 if(p!=card||!markers)return NULL;
 return (!strcmp(name,"#MapListIndex")||!strcmp(name,"#MapBundleIndex"))?marker:NULL;
}
static void *parent(void *p){(void)p;return NULL;}
static const void *get_data(const void *p){assert(p==marker);return data;}
static void *get_result(const void *p){assert(p==&map);return recorded?&stats:NULL;}
static void put_ptr(void *p,size_t off,void *v){memcpy((unsigned char*)p+off,&v,sizeof v);}
static void put_u32(void *p,size_t off,uint32_t v){memcpy((unsigned char*)p+off,&v,sizeof v);}
int main(void){
 DK2ML_API api={0};api.GuiFind=find;api.GuiParent=parent;mf_api=&api;
 mf_get_result=get_result;mf_client_slot=&client;
 client=calloc(1,0xfe2dc);assert(client);
 put_ptr(client,0xfe2d0,maps);put_u32(client,0xfe2d8,1);
 put_ptr(marker,0,table);put_ptr(table,0xb8,(void*)get_data);
 mf_active=true;
 assert(!mf_exclude(card));
 recorded=true;assert(mf_exclude(card)); // zeroed result still exists
 mf_active=false;assert(!mf_exclude(card));mf_active=true;
 put_u32(card,0x30,0x7c377162);assert(!mf_exclude(card));put_u32(card,0x30,0);
 markers=false;assert(!mf_exclude(card));markers=true;
 put_u32(data,8,1);assert(!mf_exclude(card));put_u32(data,8,0);
 put_u32(data,8,UINT32_MAX);assert(!mf_exclude(card));put_u32(data,8,0);
 maps[0]=NULL;assert(!mf_exclude(card));maps[0]=&map;
 put_ptr(client,0xfe2d0,NULL);assert(!mf_exclude(card));put_ptr(client,0xfe2d0,maps);
 assert(mf_exclude(card));free(client);client=NULL;assert(!mf_exclude(card));
 unsigned char jump[7];int32_t d;
 assert(mf_encode_jump(0x1000,0x2000,jump,sizeof jump));
 memcpy(&d,jump+1,4);assert(jump[0]==0xe9&&d==0xffb&&jump[5]==0x90&&jump[6]==0x90);
 assert(!mf_encode_jump(0x1000,0x90000000,jump,sizeof jump));
 puts("PASS workshop mission filter: result presence, exemptions, bounds and branch encoding");
 return 0;
}

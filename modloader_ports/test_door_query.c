#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "door_query.h"
static int token;
static bool expected_mode;
static unsigned calls;
static uint32_t default_action=20;
static uint32_t mock_query(void *human,bool mode,const float *origin,uint32_t *action,
    uint32_t *inventory,float *vectors,float *direction){
    assert(human==&token&&mode==expected_mode);
    assert(origin[0]==1.25f&&origin[1]==.11f&&origin[2]==-2.5f);
    assert(*action==0&&*inventory==0);
    for(unsigned i=0;i<6;i++)assert(vectors[i]==0);
    for(unsigned i=0;i<3;i++)assert(direction[i]==0);
    *action=default_action;*inventory=7;
    for(unsigned i=0;i<6;i++)vectors[i]=(float)(10+i);
    for(unsigned i=0;i<3;i++)direction[i]=(float)(20+i);
    calls++;return 42;
}
int main(void){
    struct {uint32_t pre;DoorQueryResult result;uint32_t post;} box={0x12345678,{0},0xabcdef01};
    for(unsigned i=0;i<2;i++){
        expected_mode=i!=0;
        default_action=i?21:20;
        assert(door_query_candidate(mock_query,&token,expected_mode,1.25f,.11f,-2.5f,&box.result)==42);
        assert(box.result.action==default_action&&box.result.inventory==7);
        assert(door_query_open_candidate(42,42,&box.result));
        assert(!door_query_open_candidate(42,43,&box.result));
        assert(!door_query_open_candidate(42,0,&box.result));
        assert(!door_query_open_candidate(0,0,&box.result));
        for(unsigned j=0;j<6;j++)assert(box.result.vectors[j]==(float)(10+j));
        for(unsigned j=0;j<3;j++)assert(box.result.direction[j]==(float)(20+j));
        assert(box.pre==0x12345678&&box.post==0xabcdef01);
    }
    assert(!door_query_candidate(NULL,&token,false,1.25f,.11f,-2.5f,&box.result));
    assert(!door_query_candidate(mock_query,NULL,false,1.25f,.11f,-2.5f,&box.result));
    assert(!door_query_candidate(mock_query,&token,false,1.25f,.11f,-2.5f,NULL));
    box.result.action=22;assert(!door_query_open_candidate(42,42,&box.result));
    box.result.action=30;assert(!door_query_open_candidate(42,42,&box.result));
    DoorActionChoice fallback={.type=30,.inventory=7,.native_default=true};
    assert(door_query_matches_choice(42,42,&box.result,fallback));
    assert(!door_query_matches_choice(42,43,&box.result,fallback));
    fallback.inventory=8;
    assert(!door_query_matches_choice(42,42,&box.result,fallback));
    fallback.inventory=7;
    box.result.direction[0]=NAN;
    assert(!door_query_matches_choice(42,42,&box.result,fallback));
    box.result.direction[0]=20;
    box.result.action=100;
    fallback.type=100;
    assert(door_query_matches_choice(42,42,&box.result,fallback));
    box.result.action=101;
    assert(!door_query_matches_choice(42,42,&box.result,fallback));
    box.result.action=0;assert(!door_query_open_candidate(42,42,&box.result));
    fallback.type=0;
    assert(!door_query_matches_choice(42,42,&box.result,fallback));
    box.result.action=20;box.result.vectors[5]=NAN;
    assert(!door_query_open_candidate(42,42,&box.result));
    assert(calls==2);
    puts("PASS: candidate seven-argument door query adapter, scratch outputs, default Kick/Open acceptance, unrelated action/target and invalid output rejection.");
    return 0;
}

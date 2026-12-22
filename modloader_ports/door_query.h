#ifndef R5K_DOOR_QUERY_H
#define R5K_DOOR_QUERY_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

// The 1.14 native waypoint builder passes a Vector3 by reference and four
// output pointers. The contiguous pair starts at sActionWP::v1; the other
// outputs correspond to type, inventoryItem and direction. Keep this scratch
// storage independent of the live potential waypoint and the existing plan.
// Enable the adapter only once callee writes and action semantics are verified.
typedef uint32_t (*DoorQueryFn)(void *,bool,const float *,uint32_t *,uint32_t *,float *,float *);
typedef struct {
    uint32_t action,inventory;
    float vectors[6];
    float direction[3];
} DoorQueryResult;
typedef struct {uint32_t type,inventory;bool native_default;} DoorActionChoice;
static inline uint32_t door_query_candidate(DoorQueryFn query,void *human,bool native_mode,
    float x,float y,float z,DoorQueryResult *out){
    if(!query||!human||!out)return 0;
    float origin[3]={x,y,z};
    DoorQueryResult result={0};
    uint32_t id=query(human,native_mode,origin,&result.action,&result.inventory,
        result.vectors,result.direction);
    *out=result;
    return id;
}
/* The native default is frequently Kick (20), even on unlocked doors.
 * The dispatch layer separately verifies the intended closed/unlocked door
 * and the presence of its normal Open button. This query only validates
 * the candidate position; the existing plan builder explicitly emits Open.
 */
static inline bool door_query_open_candidate(uint32_t expected,uint32_t detected,
    const DoorQueryResult *result){
    if(!expected||detected!=expected||!result)return false;
    if(result->action!=20&&result->action!=21)return false;
    for(unsigned i=0;i<6;++i)if(!isfinite(result->vectors[i]))return false;
    return true;
}
static inline bool door_query_matches_choice(uint32_t expected,uint32_t detected,
    const DoorQueryResult *result,DoorActionChoice choice){
    if(!choice.native_default)return door_query_open_candidate(expected,detected,result);
    if(!expected||expected!=detected||!result||!choice.type||
       result->action!=choice.type||result->inventory!=choice.inventory)return false;
    for(unsigned i=0;i<6;++i)if(!isfinite(result->vectors[i]))return false;
    for(unsigned i=0;i<3;++i)if(!isfinite(result->direction[i]))return false;
    return true;
}
#endif

#ifndef R5K_NATIVE_WHEEL_INPUT_H
#define R5K_NATIVE_WHEEL_INPUT_H
#include <stdbool.h>
#include <stdint.h>
#include "../native/bindings.h"

// Same events and iParam1 values as the former Cursor Hotkeys v4 XML.
typedef struct {
    unsigned clicked,always_wait,code_checked,path_delete,waypoint_delete,crouch_action;
} NativeWheelEvents;
typedef struct { unsigned event; int32_t param; } NativeWheelCommand;
typedef struct {
    uintptr_t owner;
    float cursor[2];
    int32_t iParam1,iParam2;
} NativeWheelParams;
_Static_assert(sizeof(NativeWheelParams)==24,"native GUI event layout");
static inline NativeWheelCommand native_wheel_command(const NativeWheelEvents *events,unsigned key){
    switch(key){
    case 'G':return (NativeWheelCommand){events->clicked,8};
    case BIND_CROUCH:return (NativeWheelCommand){events->crouch_action?events->clicked:0,(int32_t)events->crouch_action};
    case 'R':return (NativeWheelCommand){events->clicked,1};
    case 'T':return (NativeWheelCommand){events->always_wait,0};
    case 'V':return (NativeWheelCommand){events->code_checked,5};
    case 'C':return (NativeWheelCommand){events->path_delete,0};
    case BIND_CLEAR_PATH:return (NativeWheelCommand){events->waypoint_delete,0};
    case '1':case '2':case '3':case '4':
        return (NativeWheelCommand){events->code_checked,(int32_t)(key-'1'+1)};
    default:return (NativeWheelCommand){0,0};
    }
}
// In vanilla the wheel is visible without owning exclusive keyboard input.
// The old XML captured the wheel; allow that during a staged update as well.
static inline bool native_wheel_other_panel(uintptr_t top,uintptr_t wheel,uintptr_t base_panel){
    return top&&top!=wheel&&top!=base_panel;
}
#endif

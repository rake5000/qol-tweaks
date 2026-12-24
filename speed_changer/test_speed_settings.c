#undef NDEBUG
#include "speed_changer.c"
#include <assert.h>
bool qol_hotkeys_disabled;
int qol_speed_key_down(int index){(void)index;return 0;}
int qol_editor_active(void){return 0;}
static int not_replaying(void){return 0;}
int main(void){
 static const DK2ML_API loader={.IsReplaying=not_replaying};
 native_api=&loader;
 DK2ML_Regs regs={0};regs.rcx=123;
 native_enabled=true;speed_replaying=0;
 installed=false;assert(speed_gate_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL&&speed_update_armed==0);
 installed=true;assert(speed_gate_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL&&speed_update_armed==-1);
 assert(speed_server_owner==123);
 speed_gate_post(&regs,NULL);assert(speed_update_armed==0&&speed_server_owner==0);
 speed_replaying=1;speed_gate_pre(&regs,NULL);assert(speed_update_armed==0);
 speed_replaying=0;native_enabled=false;speed_gate_pre(&regs,NULL);assert(speed_update_armed==0);
 native_enabled=true;installed=false;
 assert(last_custom_percent==50&&percent==100);
 assert(change_speed(100,0,true,&last_custom_percent)==50);
 R5K_SetDefaultSlowSpeed(35);apply_default_speed();assert(last_custom_percent==35&&percent==100);
 last_custom_percent=20;apply_default_speed();assert(last_custom_percent==20);
 R5K_SetDefaultSlowSpeed(0);apply_default_speed();assert(last_custom_percent==20);
 R5K_SetDefaultSlowSpeed(100);apply_default_speed();assert(last_custom_percent==20);
 R5K_SetDefaultSlowSpeed(75);apply_default_speed();assert(last_custom_percent==75&&percent==100);
 percent=40;speed_selected_factor=0.4f;slowmo_override=true;speed_was_changed=true;
 atomic_store(&speed_hud_value,40);
 speed_map_loaded(NULL,NULL);
 assert(percent==100&&speed_selected_factor==1.0f&&last_custom_percent==75);
 assert(!slowmo_override&&!speed_was_changed&&qol_speed_hud_value()==0);
 puts("PASS: production default setting, range guards, thread handoff and remembered custom speed");return 0;
}

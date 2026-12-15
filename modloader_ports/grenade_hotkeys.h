#ifndef R5K_GRENADE_HOTKEYS_H
#define R5K_GRENADE_HOTKEYS_H
#include <stddef.h>
#include <ctype.h>
#include <stdbool.h>
#include "grenade_catalog.h"
static inline bool grenade_name_equal(const char *a,const char *b) {
 if(!a||!b)return false;
 while(*a&&*b){if(tolower((unsigned char)*a++)!=tolower((unsigned char)*b++))return false;}
 return *a==*b;
}
// Smoke is not in the original installed flash/frag catalog. Match the
// internal equipment name only after the caller validates a native grenade
// action and GRENADE equipment type. Unknown names remain unsupported.
static inline bool grenade_name_contains_smoke(const char *name) {
 if(!name)return false;
 const char *token="smoke";
 for(;*name;++name){
  size_t i=0;
  while(token[i]&&name[i]&&tolower((unsigned char)name[i])==token[i])++i;
  if(!token[i])return true;
 }
 return false;
}
static inline unsigned grenade_kind(const char *name) {
 for(size_t i=0;i<sizeof(grenade_catalog)/sizeof(grenade_catalog[0]);++i)
  if(grenade_name_equal(name,grenade_catalog[i].name))return grenade_catalog[i].kind;
 return grenade_name_contains_smoke(name)?3:0;
}
static inline bool grenade_candidate(unsigned desired,const char *name,int quantity,bool usable,int slot,int best_slot) {
 return usable&&quantity>0&&slot>0&&slot<27&&slot<best_slot&&grenade_kind(name)==desired;
}
#endif

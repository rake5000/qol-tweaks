// Exercise production capture, menu filtering, projection and submission.
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>
#include "../selected_trooper_name/native_plugin.c"

static uintptr_t chosen, hovered;
static bool broad_menu, waypoint_visible, pause_visible;
static const char *pause_names[]={"Menu_Ingame","Menu_Ingame_Campaign","Menu_Ingame_Replay","Menu_Ingame_OldReplay"};
static unsigned pause_index;
static unsigned draws[4],total;
static const char *test_names[]={"Alpha","Bravo","Enemy","Dead"};
static void *fake_selected(void *input){assert(input);return (void*)chosen;}
static void *fake_hovered(void){return (void*)hovered;}
static int fake_menu(void){return broad_menu;}
static void *fake_find(void *root,const char *name){
    (void)root;
    for(unsigned i=0;i<4;i++)if(!strcmp(name,pause_names[i]))return (void*)(uintptr_t)(i+1);
    if(!strcmp(name,"#waypoint_menu"))return (void*)(uintptr_t)5;
    return NULL;
}
static int fake_shown(void *item){
    unsigned n=(unsigned)(uintptr_t)item;
    return n==5?waypoint_visible:pause_visible&&n==pause_index+1;
}
static int fake_letters(const char *name,int length,void *font,FontVertex *vertices,uint16_t *indices,uint16_t flags){
    (void)name;(void)font;(void)indices;(void)flags;
    for(int i=0;i<length*4;i++){vertices[i]=(FontVertex){{(float)(i%4),1.f,0.f},{0.f,0.f}};}
    return length;
}
static void fake_print(const float *model,const float *projection,const float *view,void *font,uint32_t color,const char *name){
    (void)projection;(void)view;(void)font;(void)color;
    assert(isfinite(model[3])&&isfinite(model[7]));
    unsigned i;for(i=0;i<4;i++)if(!strcmp(name,test_names[i]))break;
    assert(i<4);++draws[i];++total;
}
static const DK2ML_API fake_api={.IsGameMenuOpen=fake_menu,.GuiFind=fake_find,.GuiIsShown=fake_shown};
static void putptr(uintptr_t p,uintptr_t v){memcpy((void*)p,&v,sizeof v);}
static void putu(uintptr_t p,uint32_t v){memcpy((void*)p,&v,sizeof v);}
static void putf(uintptr_t p,float v){memcpy((void*)p,&v,sizeof v);}
static void status(uintptr_t human){
    LabelList list={0};
    uint64_t stack[7]={0};stack[6]=(uintptr_t)&list;
    DK2ML_Regs regs={0};regs.rcx=human;regs.stack=stack;
    assert(before_status(&regs,NULL)==DK2ML_CALL_ORIGINAL);
    after_status(&regs,NULL);
}
static void frame(uintptr_t renderer,const uintptr_t units[4],unsigned expected){
    memset(draws,0,sizeof draws);total=0;
    for(unsigned i=0;i<4;i++)status(units[i]);
    status(units[0]); // duplicate native status calls must not duplicate names.
    DK2ML_Regs regs={0};regs.rcx=renderer;
    assert(draw_label(&regs,NULL)==DK2ML_CALL_ORIGINAL);
    for(unsigned i=0;i<4;i++)assert(draws[i]==((expected&(1u<<i))?5u:0u));
    assert(total==5u*((expected&1u)!=0)+5u*((expected&2u)!=0));
    assert(capture_count==0);
}
static void exercise(bool build_b){
    unsigned char *img=calloc(1,0x1060000),*cl=calloc(1,0x108000),*ren=calloc(1,0x1000),*humans=calloc(4,0x400);
    unsigned char manager[32]={0},font[80]={0};uintptr_t fonts[]={(uintptr_t)font};
    assert(img&&cl&&ren&&humans);
    image=(uintptr_t)img;api=&fake_api;names_113=names_114=true;qol_build_114b=build_b;
    renderer_camera=0x528;camera_view=48;camera_projection=180;camera_left=156;client_camera=0x107294;client_player=0x10583c;
    putptr(image+QOL114(0x105d400,0x1039c60),(uintptr_t)cl);
    putptr(image+QOL114(0x105d3f0,0x1039c50),(uintptr_t)ren);
    putptr(image+QOL114(0x1032ea0,0x100f700),(uintptr_t)cl);
    putptr(image+QOL114(0x105d450,0x1039cb0),(uintptr_t)manager);
    putptr((uintptr_t)manager+8,(uintptr_t)fonts);putu((uintptr_t)manager+0x10,1);
    putptr((uintptr_t)font+0x10,(uintptr_t)"paragraph_3");putu((uintptr_t)font+0x30,16);
    ren[0x13]=1;
    putf((uintptr_t)ren+renderer_camera+camera_left+4,1920.f);putf((uintptr_t)ren+renderer_camera+camera_left+12,1080.f);
    for(unsigned i=0;i<4;i++){
        putf((uintptr_t)cl+client_camera+camera_view+(i*4+i)*4,1.f);
        putf((uintptr_t)cl+client_camera+camera_projection+(i*4+i)*4,1.f);
    }
    uintptr_t units[4];
    for(unsigned i=0;i<4;i++){
        units[i]=(uintptr_t)(humans+i*0x400);
        putu(units[i]+0x32c,i==2?2:1);*(unsigned char*)(units[i]+0x333)=1;
        putf(units[i]+40,i==3?0.f:100.f);
        strcpy((char*)(units[i]+0x220),test_names[i]);
    }
    selected_human=fake_selected;hovered_human=fake_hovered;build_letters=fake_letters;print_text=fake_print;
    enabled=hover_names=true;always_names=false;chosen=units[0];hovered=0;broad_menu=waypoint_visible=pause_visible=false;
    frame((uintptr_t)ren,units,1);
    // Hover must not hide selected names or the hovered friendly's name.
    broad_menu=true;waypoint_visible=true;hovered=units[0];
    frame((uintptr_t)ren,units,1);
    hovered=units[1];frame((uintptr_t)ren,units,3);
    chosen=0;frame((uintptr_t)ren,units,2);
    chosen=units[0];hovered=units[2];frame((uintptr_t)ren,units,1);
    hovered=units[3];frame((uintptr_t)ren,units,1);
    hovered=units[1];hover_names=false;frame((uintptr_t)ren,units,1);
    always_names=true;frame((uintptr_t)ren,units,3);
    *(unsigned char*)(units[1]+0x333)=0;frame((uintptr_t)ren,units,1);
    *(unsigned char*)(units[1]+0x333)=1;frame((uintptr_t)ren,units,3);
    for(pause_index=0;pause_index<4;pause_index++){
        pause_visible=true;frame((uintptr_t)ren,units,0);
        pause_visible=false;frame((uintptr_t)ren,units,3);
    }
    enabled=false;frame((uintptr_t)ren,units,0);
    enabled=true;hover_names=true;always_names=false;
    ren[0x13]=0;frame((uintptr_t)ren,units,0);
    ren[0x13]=1;frame((uintptr_t)ren,units,3);
    free(humans);free(ren);free(cl);free(img);
}
int main(void){
    exercise(false);exercise(true);
    puts("PASS: actual 114-A/B label callbacks preserve selected and hovered names through waypoint UI, settings, eligibility, pause and resume.");
    return 0;
}

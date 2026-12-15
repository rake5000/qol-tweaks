// Production capture, native GUI phase, and ImGui foreground submission.
// This test must fail if labels revert to Render2D::PrintText_Immediate.
#undef NDEBUG
#include <assert.h>
#include <stdlib.h>
#define R5K_QOL_UI
#include "native_plugin.c"

static uintptr_t chosen,hovered,expected_viewport,expected_overlay_font,expected_native_font;
static uintptr_t modal,waypoint;
static bool broad_menu,modal_visible;
static unsigned draws[4],foreground_requests,native_prints,phase,active_label,passes;
static int speed_value;
static float expected_size,expected_y,expected_x;
static const char *test_names[]={"Alpha","Br\xc3\xa4vo","Enemy","Dead"};
static const wchar_t *wide_names[]={L"Alpha",L"Br\u00e4vo",L"Enemy",L"Dead"};
static void *fake_selected(void *input){assert(input);return (void*)chosen;}
static void *fake_hovered(void){return (void*)hovered;}
static int fake_menu(void){return broad_menu;}
static int fake_shown(void *item){return (uintptr_t)item==modal?modal_visible:(uintptr_t)item==waypoint;}
static const char *fake_localization(const char *id,bool a,const char *b){
    assert(!a&&!b&&!strcmp(id,"@RANGER"));return test_names[1];
}
static int fake_letters(const char *name,int length,void *font,FontVertex *vertices,uint16_t *indices,uint16_t flags){
    (void)indices;(void)flags;
    assert(!strcmp(name,"50%")&&font==(void*)expected_native_font);
    for(int i=0;i<length*4;i++)vertices[i]=(FontVertex){{(float)(i%4),1.f,0.f},{0.f,0.f}};
    return length;
}
static void fake_print(const float *model,const float *projection,const float *view,void *font,uint32_t color,const char *name){
    (void)projection;(void)view;(void)color;
    assert(phase==2&&!strcmp(name,"50%")&&font==(void*)expected_native_font);
    assert(isfinite(model[3])&&isfinite(model[7]));
    ++native_prints;
}
int qol_speed_hud_value(void){return speed_value;}
static void *fake_draw_list(void *viewport,unsigned index,const char *tag){
    assert(phase==3&&viewport==(void*)expected_viewport&&index==1&&!strcmp(tag,"##Foreground"));
    ++foreground_requests;return (void*)(uintptr_t)0x1234;
}
static void *fake_measure(void *font,NameVec2 *out,float font_size,float max_width,float wrap_width,const char *name,const char *end,const char **remaining){
    assert(phase==3&&font==(void*)expected_overlay_font&&!end&&!remaining&&isinf(max_width)&&wrap_width==0.f);
    assert(fabsf(font_size-expected_size)<0.001f);
    wchar_t chars[52];int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,chars,52);
    assert(len>=2);out->x=(len-1)*6.f;out->y=font_size;
    for(unsigned i=0;i<4;i++)if(!strcmp(name,test_names[i])){
        active_label=i;passes=0;assert(i<2);
        // World x=-0.4/+0.4; 1920px viewport at x=10; text width 30.
        expected_x=roundf(10.f+(i==0?0.3f:0.7f)*1920.f-out->x*.5f);
        break;
    }
    return out;
}
static void fake_char(void *font,void *draw,float font_size,NameVec2 pos,unsigned color,unsigned short ch){
    static const int offsets[5][2]={{-1,0},{1,0},{0,-1},{0,1},{0,0}};
    assert(phase==3&&font==(void*)expected_overlay_font&&draw==(void*)(uintptr_t)0x1234);
    assert(fabsf(font_size-expected_size)<0.001f&&active_label<2&&passes<25);
    unsigned pass=passes%5,glyph=passes/5;
    assert(ch==(unsigned short)wide_names[active_label][glyph]);
    assert(color==(pass==4?0xffcce3f0u:0xff080808u));
    assert(fabsf(pos.x-(expected_x+glyph*6.f+offsets[pass][0]))<0.01f);
    assert(fabsf(pos.y-(expected_y+offsets[pass][1]))<0.01f);
    ++passes;++draws[active_label];
}
static const DK2ML_API fake_api={.IsGameMenuOpen=fake_menu,.GuiIsShown=fake_shown};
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
    memset(draws,0,sizeof draws);foreground_requests=native_prints=passes=0;
    phase=1;
    for(unsigned i=0;i<4;i++)status(units[i]);
    status(units[0]); // duplicate status calls must not duplicate labels.
    const unsigned captured=capture_count;
    DK2ML_Regs regs={0};regs.rcx=renderer;
    assert(draw_label(&regs,NULL)==DK2ML_CALL_ORIGINAL);
    // Native GUI, including hover/waypoint UI, is drawn between these phases.
    assert(capture_count==captured&&!native_prints&&!foreground_requests);
    phase=2;finish_draw_labels(&regs,NULL);
    assert(native_prints==(unsigned)(speed_value!=0&&!broad_menu));
    assert(capture_count==captured&&!foreground_requests);
    phase=3;draw_name_overlay(NULL,NULL);
    for(unsigned i=0;i<4;i++)assert(draws[i]==((expected&(1u<<i))?25u:0u));
    assert(foreground_requests==(expected!=0));
    assert(capture_count==0);
    // No stale labels should survive a frame without status capture.
    draw_name_overlay(NULL,NULL);
    for(unsigned i=0;i<4;i++)assert(draws[i]==((expected&(1u<<i))?25u:0u));
    phase=0;
}
static void exercise(unsigned profile){
    unsigned char *img=calloc(1,0x10f0000),*cl=calloc(1,0x108000),*ren=calloc(1,0x1000),*humans=calloc(4,0x400);
    unsigned char *context=calloc(1,25048);
    uintptr_t manager[4]={0},native_font[10]={0},fonts[]={(uintptr_t)native_font};
    uintptr_t gui_manager[24]={0},gui[4]={0},input_stack[3]={0},viewport[16]={0},viewports[]={(uintptr_t)viewport};
    assert(img&&cl&&ren&&humans&&context);
    image=(uintptr_t)img;api=&fake_api;names_113=names_114=true;qol_build_114b=profile==1;qol_build_115=profile==2;
    renderer_camera=0x528;camera_view=48;camera_projection=180;camera_left=156;client_camera=0x107294;client_player=0x10583c;
    putptr(image+QOL_PROFILE(0x105d400,0x1039c60,0x10ec2b0),(uintptr_t)cl);
    putptr(image+QOL_PROFILE(0x105d3f0,0x1039c50,0x10ec2a0),(uintptr_t)ren);
    putptr(image+QOL_PROFILE(0x1032ea0,0x100f700,0x10c1d40),(uintptr_t)cl);
    putptr(image+QOL_PROFILE(0x105d450,0x1039cb0,0x10ec300),(uintptr_t)manager);
    putptr((uintptr_t)manager+8,(uintptr_t)fonts);putu((uintptr_t)manager+0x10,1);
    putptr((uintptr_t)native_font+0x10,(uintptr_t)"paragraph_3");putu((uintptr_t)native_font+0x30,16);
    expected_native_font=(uintptr_t)native_font;
    imgui_context_slot=image+QOL_PROFILE(0x105f400,0x103bc60,0x10ee2e0);
    gui_manager_slot=image+QOL_PROFILE(0x1030940,0x100d1a0,0x10bf7d0);
    game_gui_slot=image+QOL_PROFILE(0x10315d8,0x100de38,0x10c0478);
    putptr(imgui_context_slot,(uintptr_t)context);
    putptr(gui_manager_slot,(uintptr_t)gui_manager);putptr(game_gui_slot,(uintptr_t)gui);
    expected_viewport=(uintptr_t)viewport;expected_overlay_font=0x4321;
    putptr((uintptr_t)context+15248,expected_overlay_font);
    putu((uintptr_t)context+16424,1);putu((uintptr_t)context+16428,1);
    putptr((uintptr_t)context+16432,(uintptr_t)viewports);
    putf(expected_viewport+4,10.f);putf(expected_viewport+8,20.f);
    putf(expected_viewport+12,1920.f);putf(expected_viewport+16,1080.f);
    waypoint=0x2222;modal=0x3333;
    gui[1]=waypoint;putptr((uintptr_t)gui_manager+120,(uintptr_t)input_stack);
    ren[0x13]=1;
    putf((uintptr_t)ren+renderer_camera+camera_left+4,1920.f);
    putf((uintptr_t)ren+renderer_camera+camera_left+12,1080.f);
    for(unsigned i=0;i<4;i++){
        putf((uintptr_t)cl+client_camera+camera_view+(i*4+i)*4,1.f);
        putf((uintptr_t)cl+client_camera+camera_projection+(i*4+i)*4,1.f);
    }
    // Camera tilt makes the back/front footprint corners differ in screen y.
    putf((uintptr_t)cl+client_camera+camera_view+6*4,0.5f);
    uintptr_t units[4];
    for(unsigned i=0;i<4;i++){
        units[i]=(uintptr_t)(humans+i*0x400);
        putu(units[i]+0x32c,i==2?2:1);*(unsigned char*)(units[i]+0x333)=1;
        putf(units[i]+40,i==3?0.f:100.f);
        strcpy((char*)(units[i]+0x220),i==1?"@RANGER":test_names[i]);
        float x=i==0?-0.4f:0.4f;
        putf(units[i]+0x6c,x);
        putf(units[i]+208,x-.1f);putf(units[i]+212,-.1f);putf(units[i]+216,-.2f);
        putf(units[i]+220,x+.1f);putf(units[i]+224,.1f);putf(units[i]+228,.2f);
    }
    selected_human=fake_selected;hovered_human=fake_hovered;lookup_localized_text=fake_localization;
    build_letters=fake_letters;print_text=fake_print;
    viewport_draw_list=fake_draw_list;measure_overlay_text=fake_measure;render_overlay_char=fake_char;
    size=DEFAULT_NAME_SIZE;gap=DEFAULT_FEET_GAP;
    assert(size==13&&gap==10);expected_size=13.f;expected_y=roundf(20.f+0.6f*1080.f+10.f*1080.f/1440.f);
    enabled=hover_names=true;always_names=false;chosen=units[0];hovered=0;broad_menu=modal_visible=false;
    speed_value=50;frame((uintptr_t)ren,units,1);speed_value=0;
    // The real waypoint UI remains visible in front of the native GUI, but
    // must not suppress the labels in the foreground draw list.
    broad_menu=true;input_stack[0]=waypoint;putu((uintptr_t)gui_manager+128,1);
    hovered=units[0];frame((uintptr_t)ren,units,1);
    hovered=units[1];frame((uintptr_t)ren,units,3);
    chosen=0;frame((uintptr_t)ren,units,2);
    chosen=units[0];hovered=units[2];frame((uintptr_t)ren,units,1);
    hovered=units[3];frame((uintptr_t)ren,units,1);
    hovered=units[1];hover_names=false;frame((uintptr_t)ren,units,1);
    always_names=true;frame((uintptr_t)ren,units,3);
    *(unsigned char*)(units[1]+0x333)=0;frame((uintptr_t)ren,units,1);
    *(unsigned char*)(units[1]+0x333)=1;frame((uintptr_t)ren,units,3);
    // A real shown modal blocks the foreground; hidden or closed modal does not.
    input_stack[1]=modal;putu((uintptr_t)gui_manager+128,2);
    modal_visible=true;frame((uintptr_t)ren,units,0);
    modal_visible=false;frame((uintptr_t)ren,units,3);
    putu((uintptr_t)gui_manager+128,1);frame((uintptr_t)ren,units,3);
    enabled=false;frame((uintptr_t)ren,units,0);
    enabled=true;hover_names=true;always_names=false;
    // Invalid footprint falls back to the body position; restores next frame.
    putf(units[0]+208,NAN);expected_y=roundf(20.f+0.5f*1080.f+10.f*1080.f/1440.f);
    hovered=units[0];frame((uintptr_t)ren,units,1);
    putf(units[0]+208,-.5f);expected_y=roundf(20.f+0.6f*1080.f+10.f*1080.f/1440.f);
    frame((uintptr_t)ren,units,1);
    // Actual HUD scale changes must affect font size, not the footprint gap.
    putf((uintptr_t)ren+renderer_camera+camera_left+12,1440.f);expected_size=13.f*1080.f/1440.f;
    frame((uintptr_t)ren,units,1);
    free(context);free(humans);free(ren);free(cl);free(img);
}
int main(void){
    exercise(0);exercise(1);exercise(2);
    puts("PASS: 115 foreground overlay production callbacks with localized names, hover, modal filtering and HUD scaling.");
    puts("PASS: recovered 0.2.58 foreground overlay on exact 114-A/B profiles: native GUI cannot consume labels; localized glyphs, footprint, scaling, outline, modal and hover behavior preserved.");
    return 0;
}

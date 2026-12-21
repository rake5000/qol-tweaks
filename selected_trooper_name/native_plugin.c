#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>
#include "label_geometry.h"
#include "../enemy_autopause/sdk/include/dk2ml.h"
#include "../native/build_115.h"
#include "../enemy_autopause/sdk/include/rake_settings_api.h"
DK2ML_PLUGIN_MANIFEST(3,"Selected Trooper Name","1.2.0","Rake5000","",116);
static const DK2ML_API*api;
static uintptr_t image;
static unsigned renderer_camera, camera_view, camera_projection, camera_left, client_viewport, client_player;
static unsigned client_camera;
static bool enabled=true;
static bool hover_names=true,always_names=false;
enum { DEFAULT_NAME_SIZE=13, DEFAULT_FEET_GAP=10 };
static int size=DEFAULT_NAME_SIZE,gap=DEFAULT_FEET_GAP;
static wchar_t config[MAX_PATH];
static void*(*selected_human)(void*);
static void*(*hovered_human)(void);
static const char*(*lookup_localized_text)(const char*,bool,const char*);
static int(*build_letters)(const char*,int,void*,FontVertex*,uint16_t*,uint16_t);
static void(*print_text)(const float*,const float*,const float*,void*,uint32_t,const char*);
typedef struct {
    uintptr_t human;
    char name[52];
    union {float screen[2];float world[3];} position;
    float ground_min[3],ground_max[3];
} CapturedLabel;
static CapturedLabel captures[64];
static unsigned capture_count;
typedef struct {float x,y;} NameVec2;
static uintptr_t imgui_context_slot,gui_manager_slot,game_gui_slot;
static float name_hud_height;
static void *(*viewport_draw_list)(void*,unsigned,const char*);
static void *(*measure_overlay_text)(void*,NameVec2*,float,float,float,const char*,const char*,const char**);
static void (*render_overlay_char)(void*,void*,float,NameVec2,unsigned,unsigned short);
static bool(*checkbox)(const char*,bool*);
static bool(*slider)(const char*,int,void*,const void*,const void*,const char*,int);
static void(*text)(const char*,...);
static int integer_type;
static uintptr_t pointer(uintptr_t p){return *(uintptr_t*)p;}
static void save(const DK2ML_Option*o,void*u){
    (void)o;(void)u;wchar_t v[40];
    swprintf(v,40,L"%d",enabled);WritePrivateProfileStringW(L"Label",L"Enabled",v,config);
    WritePrivateProfileStringW(L"Label",L"BodyHover",hover_names?L"1":L"0",config);
    WritePrivateProfileStringW(L"Label",L"AlwaysShow",always_names?L"1":L"0",config);
    swprintf(v,40,L"%d",size);WritePrivateProfileStringW(L"Label",L"FontSize",v,config);
    swprintf(v,40,L"%d",gap);WritePrivateProfileStringW(L"Label",L"FeetGap",v,config);
}
static void draw_settings(void){
    text("Selected Trooper Name");
    if(checkbox("Enable trooper names",&enabled))save(NULL,NULL);
    if(checkbox("Show names on trooper or path hover",&hover_names))save(NULL,NULL);
    if(checkbox("Always show trooper names",&always_names))save(NULL,NULL);
    int low=9,high=24;
    if(slider("Name size",integer_type,&size,&low,&high,"%d",0))save(NULL,NULL);
    low=0;high=40;
    if(slider("Gap below feet",integer_type,&gap,&low,&high,"%d",0))save(NULL,NULL);
}
static const R5K_SettingsModule settings={sizeof(R5K_SettingsModule),"Selected Trooper Name",draw_settings};
static void*get_font(void){
    uintptr_t manager=pointer(image+(0x10f1e40));if(!manager)return NULL;
    int count=*(int*)(manager+0x10);uintptr_t fonts=pointer(manager+8);
    if(count<1||count>256||!fonts)return NULL;
    for(int j=0;j<count;j++){
        uintptr_t font=pointer(fonts+j*8);if(!font)continue;
        const char*name=(void*)pointer(font+0x10);
        if(name&&!strcmp(name,"paragraph_3"))return (void*)font;
    }
    return NULL;
}
// Native hover resolves a body, waypoint or path to its owning human.
static bool hover_target_matches(uintptr_t human){return hovered_human&&(uintptr_t)hovered_human()==human;}
static bool eligible_human(uintptr_t human,uintptr_t client){
    uint32_t player=*(uint32_t*)(client+client_player);
    return player<32&&*(uint32_t*)(human+0x32c)==(1u<<player)&&*(unsigned char*)(human+0x333)&&*(float*)(human+40)>0;
}
static bool wants_name(bool selected,bool hovered){return selected||always_names||(hover_names&&hovered);}
static bool project_trooper(uintptr_t client,const float point[3],float *x,float *y){
    {
        // The named 1.13 screen conversion returns GUI coordinates. Project
        // into the viewport at draw time using the client's world camera.
        const float *view=(const float*)(client+client_camera+camera_view);
        const float *projection=(const float*)(client+client_camera+camera_projection);
        float eye[4],clip[4];
        for(unsigned i=0;i<4;i++)
            eye[i]=view[i*4]*point[0]+view[i*4+1]*point[1]+view[i*4+2]*point[2]+view[i*4+3];
        for(unsigned i=0;i<4;i++)
            clip[i]=projection[i*4]*eye[0]+projection[i*4+1]*eye[1]+projection[i*4+2]*eye[2]+projection[i*4+3]*eye[3];
        if(!isfinite(clip[3])||clip[3]<=0)return false;
        *x=0.5f*(clip[0]/clip[3]+1.0f);
        *y=0.5f*(clip[1]/clip[3]+1.0f);
    }
    return isfinite(*x)&&isfinite(*y)&&*x>=0&&*x<=1&&*y>=0&&*y<=1;
}

static bool modal_captures_input(void){
    uintptr_t manager=pointer(gui_manager_slot);
    if(!manager)return false;
    int count=*(const int*)(manager+128);
    if(count<=0||count>=100)return false;
    uintptr_t stack=pointer(manager+120);
    uintptr_t top=stack?pointer(stack+(count-1)*sizeof(uintptr_t)):0;
    if(!top)return false;
    uintptr_t gui=pointer(game_gui_slot);
    uintptr_t waypoint_wheel=gui?pointer(gui+8):0;
    return top!=waypoint_wheel&&api->GuiIsShown((void*)top);
}

static void draw_name_overlay(const DK2ML_Event *event,void *user){
    (void)event;(void)user;
    unsigned count=enabled?capture_count:0;
    capture_count=0;
    if(!count)return;
    if(modal_captures_input())return;
    uintptr_t client=pointer(image+(0x10f1df0)),context=pointer(imgui_context_slot);
    if(!client||!context)return;
    uintptr_t font=pointer(context+15248),viewports=pointer(context+16432);
    uintptr_t viewport=viewports?pointer(viewports):0;
    if(!font||!viewport)return;
    const float *area=(const float*)(viewport+4);
    if(!isfinite(area[2])||!isfinite(area[3])||area[2]<=0||area[3]<=0)return;
    // Convert the saved native HUD-unit settings to overlay pixels.
    float scale=area[3]/(name_hud_height>0?name_hud_height:1440.0f);
    float font_size=size*scale,feet_gap=gap*area[3]/1440.0f;
    void *draw=viewport_draw_list((void*)viewport,1,"##Foreground");
    if(!draw)return;
    for(unsigned i=0;i<count;i++){
        const CapturedLabel *label=&captures[i];
        float x,y;
        if(!project_trooper(client,label->position.world,&x,&y)){
            continue;
        }
        for(unsigned corner=0;corner<4;corner++){
            const float point[]={corner&1?label->ground_max[0]:label->ground_min[0],
                label->ground_min[1],corner&2?label->ground_max[2]:label->ground_min[2]};
            float corner_x,corner_y;
            if(project_trooper(client,point,&corner_x,&corner_y))y=fminf(y,corner_y);
        }
        NameVec2 extent={0};
        measure_overlay_text((void*)font,&extent,font_size,INFINITY,0,label->name,NULL,NULL);
        NameVec2 pos={roundf(area[0]+x*area[2]-extent.x*.5f),roundf(area[1]+(1-y)*area[3]+feet_gap)};
        static const int offsets[][2]={{-1,0},{1,0},{0,-1},{0,1},{0,0}};
        wchar_t chars[52];
        int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,label->name,-1,chars,52);
        for(int j=0;j+1<length;j++){
            wchar_t ch=chars[j];
            if(ch>=0xd800&&ch<=0xdbff&&j+2<length){++j;ch=0xfffd;}
            for(unsigned pass=0;pass<5;pass++){
                NameVec2 at={pos.x+offsets[pass][0],pos.y+offsets[pass][1]};
                render_overlay_char((void*)font,draw,font_size,at,pass==4?0xffcce3f0:0xff080808,ch);
            }
            char utf8[5]={0};
            if(WideCharToMultiByte(CP_UTF8,0,&ch,1,utf8,4,NULL,NULL)){
                NameVec2 advance={0};
                measure_overlay_text((void*)font,&advance,font_size,INFINITY,0,utf8,NULL,NULL);
                pos.x+=advance.x;
            }
        }
    }
}
static int before_status(DK2ML_Regs*r,void*u){(void)u;r->scratch[0]=DK2ML_Arg(r,0);r->scratch[1]=DK2ML_Arg(r,5);return 0;}
static void after_status(DK2ML_Regs*r,void*u){
    (void)u;if(!enabled)return;
    uintptr_t human=r->scratch[0],input=pointer(image+(0x10c7880));
    LabelList*list=(void*)r->scratch[1];
    if(!input||!human||!list_valid(list))return;
    uintptr_t client=pointer(image+(0x10f1df0));if(!client||!eligible_human(human,client))return;
    bool selected=(uintptr_t)selected_human((void*)input)==human;
    if(!wants_name(selected,!selected&&!always_names&&hover_names&&hover_target_matches(human)))return;
    for(unsigned i=0;i<capture_count;++i)if(captures[i].human==human)return;
    if(capture_count>=64)return;
    // Human_Client::m_id is the same inline UTF-8 name used by UpdateHumanProfile.
    const char*name=(const char*)(human+0x220);int length=0;
    while(length<52&&name[length])length++;
    if(!length||length==52)return;
    if(name[0]=='@'&&lookup_localized_text){
        const char *localized=lookup_localized_text(name,false,NULL);
        if(localized){
            int localized_length=0;
            while(localized_length<52&&localized[localized_length])localized_length++;
            if(localized_length>0&&localized_length<52){
                name=localized;
                length=localized_length;
            }
        }
    }
    float point[3];memcpy(point,(void*)(human+0x6c),sizeof(point));
    for(int k=0;k<3;k++)if(!isfinite(point[k]))return;
    CapturedLabel*label=&captures[capture_count++];label->human=human;
    memcpy(label->name,name,(size_t)length);label->name[length]=0;
    {
        memcpy(label->position.world,point,sizeof point);
        memcpy(label->ground_min,(const void*)(human+208),sizeof point);
        memcpy(label->ground_max,(const void*)(human+220),sizeof point);
        for(unsigned i=0;i<3;i++){
            if(!isfinite(label->ground_min[i])||!isfinite(label->ground_max[i])||
               label->ground_min[i]>label->ground_max[i]){
                memcpy(label->ground_min,point,sizeof point);
                memcpy(label->ground_max,point,sizeof point);
                break;
            }
        }
    }
}
extern int qol_speed_hud_value(void);

static void draw_speed_indicator(uintptr_t renderer, void *font, int value){
    char label[8];
    int length=snprintf(label,sizeof(label),"%d%%",value<0?-value:value);
    if(length<=0||length>=(int)sizeof(label))return;
    FontVertex vertices[8*4];
    uint16_t indices[8*6];
    int count=build_letters(label,length,font,vertices,indices,0);
    if(count<=0||count>length)return;

    float right=vertices[0].p[0],bottom=vertices[0].p[1];
    for(int i=1;i<count*4;i++){
        right=fmaxf(right,vertices[i].p[0]);
        bottom=fminf(bottom,vertices[i].p[1]);
    }
    const float *bounds=(const float*)(renderer+renderer_camera+camera_left);
    float height=fabsf(bounds[3]-bounds[2]);
    float font_height=(float)*(int*)((uintptr_t)font+0x30);
    if(!isfinite(height)||height<=0||font_height<=0)return;

    // Align the bottom of the percentage digits with the timer digits.
    float scale=height*(16.0f/1440.0f)/font_height;
    float model[16]={0};
    model[0]=model[5]=scale;model[10]=model[15]=1;
    model[3]=(bounds[0]+bounds[1])*0.5f+height*(106.0f/1440.0f)-right*scale;
    model[7]=fminf(bounds[2],bounds[3])+height*(38.0f/1440.0f)-bottom*scale;
    print_text(model,(void*)(renderer+renderer_camera+camera_projection),(void*)(renderer+renderer_camera+camera_view),font,
        value<0?0xff8fdbff:0xffdbe5e7,label);
}

static void after_draw_labels(DK2ML_Regs *regs,void *user){
    (void)user;
    uintptr_t renderer=regs->scratch[0];
    int speed_indicator=qol_speed_hud_value();
    if(!speed_indicator||!renderer||!*(bool*)(renderer+0x13)||api->IsGameMenuOpen())return;
    void *font=get_font();
    if(font)draw_speed_indicator(renderer,font,speed_indicator);
}


static int draw_label(DK2ML_Regs *regs,void *user){
    (void)user;
    regs->scratch[0]=DK2ML_Arg(regs,0);
    if(regs->scratch[0]){
        const float *bounds=(const float*)(regs->scratch[0]+renderer_camera+camera_left);
        float height=fabsf(bounds[3]-bounds[2]);
        if(isfinite(height)&&height>0)name_hud_height=height;
    }
    return DK2ML_CALL_ORIGINAL;
}

static void finish_draw_labels(DK2ML_Regs *regs,void *user){
    after_draw_labels(regs,user);
}

static bool resolve(void**out,const char*name,unsigned rva){*out=api->ResolveSymbol(name);if((uintptr_t)*out!=image+rva){api->Log("Unsupported game symbol: %s",name);return false;}return true;}
DK2ML_EXPORT int DK2ML_PluginInit(const DK2ML_API*loader,const DK2ML_PluginInfo*info){
    (void)info;api=loader;
    lookup_localized_text=(const char*(*)(const char*,bool,const char*))
        api->ResolveSymbol("?GetTextForId@Loca@@YAPEBDPEBD_N1@Z");
    if(!lookup_localized_text)api->Log("Trooper name localization lookup unavailable.");
    if(!qol_select_115(loader,&image))return 1;
    {
        if((uintptr_t)api->ResolveSymbol("g_pGameClient")!=image+0x10f1df0||
           (uintptr_t)api->ResolveSymbol("g_pGameInput")!=image+0x10c7880||
           (uintptr_t)api->ResolveSymbol("g_pRenderer")!=image+0x10f1de0||
           (uintptr_t)api->ResolveSymbol("CFontManager::mInstance")!=image+0x10f1e40||
           api->GetFieldOffset("Human_Client","m_ownerMask")!=0x32c||
           api->GetFieldOffset("Human_Client","m_isControlable")!=0x333||
           api->GetFieldOffset("Entity_Common","m_health")!=40)return 1;
        if(image==(uintptr_t)GetModuleHandleW(NULL)){
            const IMAGE_DOS_HEADER *dos=(const void*)image;
            if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return 1;
            const IMAGE_NT_HEADERS64 *nt=(const void*)(image+dos->e_lfanew);
            if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.TimeDateStamp!=0x6b297a2e||
               nt->OptionalHeader.SizeOfImage!=0x1569000)return 1;
        }
    }
    renderer_camera=0x528;
    camera_view=48;camera_projection=180;camera_left=156;
    client_viewport=0x107584;
    client_camera=0x107294;
    client_player=0x10583c;
    if(api->GetFieldOffset("Human_Client","m_humanId")!=0x220||
        api->GetFieldOffset("GameRenderer","m_camera")!=(int)renderer_camera||
        api->GetFieldOffset("Camera","m_matView")!=(int)camera_view||
        api->GetFieldOffset("Camera","m_matProjection")!=(int)camera_projection||
        api->GetFieldOffset("Camera","m_left")!=(int)camera_left||
        api->GetFieldOffset("GameClient","m_viewport")!=(int)client_viewport||
        (api->GetFieldOffset("GameClient","m_camera")!=(int)client_camera))return 1;
    if(!resolve((void**)&hovered_human,"GameInput::GetHoveredHuman",0x1482e0)||
        !resolve((void**)&selected_human,"GameInput::GetSelectedHuman",0x148240)||
        !resolve((void**)&build_letters,"Render2D::BuildFontLetters",0x1c2ea0)||
        !resolve((void**)&print_text,"Render2D::PrintText_Immediate",0x1c4640))return 1;

    checkbox=(void*)api->ResolveSymbol("ImGui::Checkbox");slider=(void*)api->ResolveSymbol("ImGui::SliderScalar");text=(void*)api->ResolveSymbol("ImGui::Text");
    int64_t type;if(!checkbox||!slider||!text||api->GetEnumValue("ImGuiDataType_","ImGuiDataType_S32",&type)!=DK2ML_OK)return 1;integer_type=(int)type;
    const wchar_t*dir=api->GetConfigDir();if(!dir||wcslen(dir)+13>=MAX_PATH)return 1;swprintf(config,MAX_PATH,L"%lssettings.ini",dir);
    enabled=GetPrivateProfileIntW(L"Label",L"Enabled",1,config)!=0;
    hover_names=GetPrivateProfileIntW(L"Label",L"BodyHover",1,config)!=0;
    always_names=GetPrivateProfileIntW(L"Label",L"AlwaysShow",0,config)!=0;
    int s=GetPrivateProfileIntW(L"Label",L"FontSize",DEFAULT_NAME_SIZE,config),g=GetPrivateProfileIntW(L"Label",L"FeetGap",DEFAULT_FEET_GAP,config);
    if(s>=9&&s<=24)size=s;if(g>=0&&g<=40)gap=g;
    DK2ML_Option options[5]={0};
    const char*labels[]={"Enable trooper names","Name size","Gap below feet","Show names on trooper or path hover","Always show trooper names"};void*values[]={&enabled,&size,&gap,&hover_names,&always_names};
    for(int j=0;j<5;j++){options[j].structSize=sizeof(DK2ML_Option);options[j].type=(j==1||j==2)?DK2ML_OPTION_INT:DK2ML_OPTION_BOOL;options[j].label=labels[j];options[j].value=values[j];options[j].min=j==1?9:0;options[j].max=j==1?24:40;options[j].onChange=save;if(api->AddOption(options+j)!=DK2ML_OK)return 1;}
    if(api->PublishInterface("Rake5000.Settings.SelectedTrooperName",R5K_SETTINGS_API_VERSION,&settings)!=DK2ML_OK)return 1;
    void*target;if(!resolve(&target,"BatchLOSBlockerAndCoverAndROE",0x17e6a0))return 1;
    if(api->CreateSafeHook(target,before_status,after_status,NULL)!=DK2ML_OK||api->EnableHook(target)!=DK2ML_OK)return 1;
    void*gui;if(!resolve(&gui,"GameRenderer::RenderGUIItems",0x169ef0)||api->CreateSafeHook(gui,draw_label,finish_draw_labels,NULL)!=DK2ML_OK||api->EnableHook(gui)!=DK2ML_OK)return 1;
    {
        imgui_context_slot=(uintptr_t)api->ResolveSymbol("GImGui");
        gui_manager_slot=(uintptr_t)api->ResolveSymbol("g_pGUIManager");
        game_gui_slot=(uintptr_t)api->ResolveSymbol("g_pGameGUI");
        // The recovered renderer must use the exact foreground draw-list and
        // modal-stack contracts, never the older pre-GUI native text pass.
        if(imgui_context_slot!=image+0x10f3e18||
            gui_manager_slot!=image+0x10c5310||
            game_gui_slot!=image+0x10c5fb8||
            !lookup_localized_text||
            (uintptr_t)lookup_localized_text!=image+0x1a3ad0)return 1;
        if(!imgui_context_slot||!gui_manager_slot||!game_gui_slot||
            api->GetFieldOffset("GameGUI","m_pWaypointMenu")!=8||
            api->GetFieldOffset("Entity_Common","m_minWorld")!=208||
            api->GetFieldOffset("Entity_Common","m_maxWorld")!=220||
            api->GetFieldOffset("GUIManager","m_exclusiveInputStack")!=112||
            api->GetFieldOffset("List<GUI::Item *>","m_list")!=8||
            api->GetFieldOffset("List<GUI::Item *>","m_elements")!=16||
            api->GetFieldOffset("ImGuiContext","Font")!=15248||
            api->GetFieldOffset("ImGuiContext","Viewports")!=16424||
            ((api->GetFieldOffset("ImVector<ImGuiViewportP *>","Data")!=8||
             api->GetFieldOffset("ImVector<ImGuiViewportP *>","Size")!=0))||
            api->GetFieldOffset("ImGuiViewport","Pos")!=4||api->GetFieldOffset("ImGuiViewport","Size")!=12||
            !resolve((void**)&viewport_draw_list,"GetViewportDrawList",0x318b80)||
            !resolve((void**)&measure_overlay_text,"ImFont::CalcTextSizeA",0x33ccf0)||
            !resolve((void**)&render_overlay_char,"ImFont::RenderChar",0x33d0d0)||
            api->Subscribe(DK2ML_EVENT_FRAME,draw_name_overlay,NULL)!=DK2ML_OK)return 1;
    }
    return 0;
}


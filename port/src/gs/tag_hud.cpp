// Native multi-fighter HUD. Render-thread drawing consumes a game-thread copy.
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <mutex>
#include "imgui.h"
#include "imgui_internal.h"
#include "ui.h"
#include "../../../include/battle/tag_hud_data.h"
#include "../../../include/battle/tag_options.h"
#include "../../../include/battle/tag_controls.h"
#include "tag_hud_marker.h"
#include "tag_net.h"
#include "../../include/tag_text.h"

extern "C" void Port_SettingSave(const char *, int);
extern "C" void Port_SettingsWrite(void);
extern "C" int PortGame_IsBT4(void);
extern "C" int TagGuide_Text(int,int,char *,int);      // tag_guide_text.c
extern "C" const char *Port_TagGuideTitle(int);
const char *TagHud_Name(int);
static SDL_SpinLock lock;
static TagHudState latest;
static std::atomic<int> opts[TAG_OPT_COUNT];
static std::once_flag loaded;
static std::atomic<int> previewOption{-1};
static std::atomic<Uint64> previewTime{0};
extern "C" void Port_TagPreview(int option) {
    previewOption=option;previewTime=SDL_GetTicks();
}
static void preview(ImDrawList *,int,ImVec2,ImVec2);
static bool has_preview(int option);
struct OnlinePreview {float rect[4];int id,values[TAG_OPT_COUNT];};
static OnlinePreview onlinePreview;
static Uint64 onlinePreviewTime;
static thread_local const int *previewValues;
extern "C" int Port_TagOnlinePreview(unsigned address) {
    auto &p=*(const OnlinePreview *)(uintptr_t)address;
    if(!has_preview(p.id))return 0;
    SDL_LockSpinlock(&lock);onlinePreview=p;onlinePreviewTime=SDL_GetTicks();SDL_UnlockSpinlock(&lock);
    return 1;
}
static SDL_SpinLock artLock;
// Art 0..5 are the six colourings of the disc's meter sheet; art 6 is its shading alone, for a tint.
static unsigned char artPixels[7][256*64*4];
static bool artPending;
static SDL_GPUTexture *artTextures[7];
extern SDL_GPUTexture *Ui_Texture(uint8_t *,uint32_t,uint32_t);
extern void Ui_TextureFree(SDL_GPUTexture *);
/* Copy the player's resident HUD atlas once at battle load. No renderer ever
   dereferences a live game resource; texture creation stays on its own thread. */
extern "C" void Port_TagHudArt(unsigned address) {
    const auto *res=(const unsigned char *)(uintptr_t)address;
    auto word=[](const unsigned char *p){uint32_t v;memcpy(&v,p,4);return v;};
    if(word(res)<14)return;
    const auto *table=(const unsigned char *)(uintptr_t)word(res+16);
    const auto *e=table+8*64;
    uint64_t tex;memcpy(&tex,e+48,8);
    if(((tex>>20)&63)!=19 || ((tex>>26)&15)!=8 || ((tex>>30)&15)!=6 ||
        word(e+8)<256*64+96 || word(e+12)<1024+96)return;
    const auto *pixels=(const unsigned char *)(uintptr_t)word(e+56)+96;
    for(int k=0;k<6;k++) if(word(table+(8+k)*64+12)<1120)return;
    SDL_LockSpinlock(&artLock);
    for(int k=0;k<6;k++) {
        const auto *pal=(const unsigned char *)(uintptr_t)word(table+(8+k)*64+60)+96;
        for(int y=0;y<64;y++) for(int x=0;x<256;x++) {
            int block=(y&~15)*256+(x&~15)*2,swap=(((y+2)>>2)&1)*4;
            int line=(((y&~3)>>1)+(y&1))&7;
            int index=pixels[block+line*256*2+((x+swap)&7)*4+((y>>1)&1)+((x>>2)&2)];
            index=(index&~24)|((index&8)<<1)|((index&16)>>1);
            auto *out=artPixels[k]+4*(y*256+x);
            memcpy(out,pal+index*4,4);out[3]=std::min(255,int(out[3])*2);
        }
    }
    {   // The blue fill's light and shade as greys, its brightest point white: any team colour can tint it.
        int top=1;
        for(int y=0;y<12;y++) for(int x=66;x<156;x++) {
            const auto *p=artPixels[5]+4*(y*256+x);
            top=std::max(top,std::max(int(p[0]),std::max(int(p[1]),int(p[2]))));
        }
        for(int i=0;i<256*64;i++) {
            const auto *p=artPixels[5]+4*i;auto *out=artPixels[6]+4*i;
            int v=std::min(255,std::max(int(p[0]),std::max(int(p[1]),int(p[2])))*255/top);
            out[0]=out[1]=out[2]=(unsigned char)v;out[3]=p[3];
        }
    }
    artPending=true;SDL_UnlockSpinlock(&artLock);
}
static void load_art() {
    SDL_LockSpinlock(&artLock);
    if(artPending) {
        for(int k=0;k<7;k++) {
            auto *p=(uint8_t *)malloc(sizeof(artPixels[k]));
            if(!p)continue;
            memcpy(p,artPixels[k],sizeof(artPixels[k]));
            Ui_TextureFree(artTextures[k]);artTextures[k]=Ui_Texture(p,256,64);
        }
        artPending=false;
    }
    SDL_UnlockSpinlock(&artLock);
}
extern "C" int Port_TagOption(int i) {
    if(i<0 || i>=TAG_OPT_COUNT) return 0;
    if(previewValues)return previewValues[i];
    std::call_once(loaded,[] {
        for(int k=0;k<TAG_OPT_COUNT;k++) {
            const auto &o=tagOptionInfo[k];
            int initial=o.initial;
            // Preserve an older choice to hide both parts until the new text
            // setting has been saved separately.
            if(k==TAG_OPT_FUSION_TIME_TEXT)initial=Port_Setting("tag_fusion_meter",initial);
            if(k==TAG_OPT_SPECTATOR_NAME)initial=Port_Setting("tag_spectator_hints",initial);
            opts[k]=std::clamp(Port_Setting(o.key,initial),o.min,o.max);
        }
    });
    return TagNet_Option(i,opts[i].load());
}
extern "C" void Port_TagOptionSet(int i,int value) {
    if(i<0 || i>=TAG_OPT_COUNT) return;
    if(TagNet_Active() && !TagOption_IsPresentation(i)) return; // Agreed match rules stay fixed.
    Port_TagOption(i);
    const auto &o=tagOptionInfo[i];
    opts[i]=std::clamp(value,o.min,o.max);
    /* The settings store has its own mutex. Save here because the renderer
       need not draw an ImGui HUD while the native menu is open. */
    Port_SettingSave(o.key,opts[i].load());
    Port_SettingsWrite();
}
extern "C" void Port_TagHudSubmit(unsigned address) {
    SDL_LockSpinlock(&lock);
    latest=*(const TagHudState *)(uintptr_t)address;
    SDL_UnlockSpinlock(&lock);
}
extern "C" void Port_TagRevived(int actor,int rescuer,int hp) {
    fprintf(stderr,"tagteam: revived actor=%d helper=%d hp=%d\n",actor,rescuer,hp);
}
extern "C" void Port_TagHudClear() {
    SDL_LockSpinlock(&lock); latest.active=0; SDL_UnlockSpinlock(&lock);
}
bool TagHud_Visible() {
    SDL_LockSpinlock(&lock); bool active=latest.active!=0; SDL_UnlockSpinlock(&lock);
    int option=previewOption.load();
    return active || (option>=0 && has_preview(option) && SDL_GetTicks()-previewTime.load()<150);
}
static bool tag_combo(const char *label,int *value,const char *items) {
    const char *translated[16];int count=0;
    while(*items && count<16){translated[count++]=Port_TagText(items);items+=strlen(items)+1;}
    return ImGui::Combo(label,value,translated,count);
}
void TagHud_Settings() {
    if (!getenv("BT3_TAG_TEAM")) return;
    ImGui::SeparatorText(Port_TagText("Mod Settings"));
    for(int group=0;group<TAG_OPTION_GROUP_COUNT;group++) {
        if(!ImGui::TreeNode(Port_TagText(tagOptionGroups[group]))) continue;
        for(int k=0;k<TAG_OPT_COUNT;k++) {
            int i=TagOption_ListId(k);
            auto o=tagOptionInfo[i]; if(o.group!=group || !TagOption_Shown(i,PortGame_IsBT4())) continue;
            o.label=Port_TagText(o.label);o.help=Port_TagText(o.help);
            ImGui::BeginDisabled(TagNet_Active() && !TagOption_IsPresentation(i));
            int value=Port_TagOption(i); bool changed=false;
            if(i==TAG_OPT_THREE_WIDE) changed=tag_combo(o.label,&value,"Centered bottom view\0Full width bottom view\0");
            else if(i==TAG_OPT_CINEMATIC_PAUSE) changed=tag_combo(o.label,&value,"Keep moving\0Pause target\0Pause other fighters\0");
            else if(i==TAG_OPT_OUT_SCOPE) changed=tag_combo(o.label,&value,"Smaller team\0Smaller team or 2+ attackers\0");
            else if(i==TAG_OPT_OUT_PROTECTION) {
                float seconds=value/10.0f;
                changed=ImGui::SliderFloat(o.label,&seconds,0,3,Port_TagText("%.1f seconds"));
                value=(int)std::round(seconds*10);
            }
            else if(i==TAG_OPT_CPU_REVIVE) changed=tag_combo(o.label,&value,"Off\0Sometimes\0Often\0");
            else if(i==TAG_OPT_TARGET_BUTTON || i==TAG_OPT_LOCKOFF_BUTTON || i==TAG_OPT_REVIVE_ASK_BUTTON || i==TAG_OPT_REVIVE_SEND_BUTTON) changed=tag_combo(o.label,&value,"Select\0L3\0R3\0Start\0Up\0Right\0Down\0Left\0L2\0R2\0L1\0R1\0Triangle\0Circle\0Cross\0Square\0");
            else if(i==TAG_OPT_MENU_BUTTON) changed=tag_combo(o.label,&value,"Select\0L3\0R3\0Start\0L2\0R2\0L1\0R1\0Square\0");
            else if(i==TAG_OPT_TARGET_HOLD || i==TAG_OPT_LOCKOFF_HOLD) {
                float seconds=value/100.0f;
                changed=ImGui::SliderFloat(o.label,&seconds,0,10,Port_TagText("%.2f seconds"));
                value=(int)std::round(seconds*100);
            }
            else if(i==TAG_OPT_TARGET_ORDER) changed=tag_combo(o.label,&value,"Left to right\0Nearest first\0Selection order\0");
            else if(i==TAG_OPT_TAG_ATTACK_COST) changed=tag_combo(o.label,&value,"Meter only\0+ 1 blast stock each\0+ 2 blast stocks each\0+ 2 ki bars each\0");
            else if(i==TAG_OPT_TARGET_ATTACKER) changed=tag_combo(o.label,&value,"Never\0Press during warning\0When hit\0");
            else if(i==TAG_OPT_TARGET_AFTER_KO) changed=tag_combo(o.label,&value,"Nearest camera centre\0Game default\0");
            else if(i==TAG_OPT_TAG_DAMAGE_SCALING) changed=tag_combo(o.label,&value,"Same for everyone\0By enemy toughness\0");
            else if(i>=TAG_OPT_TAG_DAMAGE_DOUBLE_FINISH && i<=TAG_OPT_TAG_DAMAGE_BLUE_GALICK) {
                // An attack's own damage in the steps of its menu row; 0 is the general amount.
                changed=ImGui::SliderInt(o.label,&value,o.min,o.max,value>0?"%d":Port_TagText("General amount"));
                value=(value+o.step/2)/o.step*o.step;
            }
            else if(i==TAG_OPT_TAG_ATTACK_CPU) changed=tag_combo(o.label,&value,"On\0Answer players only\0Off\0");
            else if(i==TAG_OPT_TAG_CHASE_METER) changed=tag_combo(o.label,&value,"Each chase fills it (8 %)\0No change\0A chase costs 25 %\0");
            else if(o.max==1) { bool on=value!=0; changed=ImGui::Checkbox(o.label,&on); value=on; }
            else if(i==TAG_OPT_UNLOCKED_HUD) changed=tag_combo(o.label,&value,"Show\0Only with one enemy\0Hide\0");
            else if(i==TAG_OPT_TARGET_STYLE) changed=tag_combo(o.label,&value,"Arrow\0Ring\0Corner reticle\0Arrow and ring\0");
            else if(i==TAG_OPT_TARGET_STICK) changed=tag_combo(o.label,&value,"Off\0Hold target button and flick\0Flick alone\0");
            else if(i==TAG_OPT_OUTNUMBERED) changed=tag_combo(o.label,&value,"Off\0Balanced\0Strong\0Custom\0");
            else if(i==TAG_OPT_CPU_LEVEL_ALLIES || i==TAG_OPT_CPU_LEVEL_ENEMIES)
                changed=tag_combo(o.label,&value,PortGame_IsBT4()?"Game default\0Easy\0Normal\0Hard\0Very Hard\0Z Hard\0":
                                                                  "Game default\0Very Weak\0Weak\0Normal\0Strong\0Very Strong\0");
            else if(i==TAG_OPT_MESSAGE_POSITION) changed=tag_combo(o.label,&value,"Usual places\0Under your health bar\0");
            else if(i==TAG_OPT_TAUNT_BUTTON) changed=tag_combo(o.label,&value,"Off\0Select\0Select + Up\0Select + Down\0");
            else if(i==TAG_OPT_RUMBLE_ELIMINATION) changed=tag_combo(o.label,&value,"KO\0KO or ring-out\0Ring-outs only\0");
            else if(i>=TAG_OPT_HEALTH_P1 && i<=TAG_OPT_HEALTH_CPU_ENEMIES) {
                float factor=value/100.0f;
                changed=ImGui::SliderFloat(o.label,&factor,0.5f,3.0f,"x%.2f");
                value=(int)std::round(factor*4)*25;
            }
            else changed=ImGui::SliderInt(o.label,&value,o.min,o.max);
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",o.help);
            if(changed) Port_TagOptionSet(i,value);
            ImGui::EndDisabled();
            if(has_preview(i)) {
                float width=std::min(340.0f,ImGui::GetContentRegionAvail().x);
                ImVec2 p=ImGui::GetCursorScreenPos();
                ImGui::InvisibleButton(("preview##"+std::to_string(i)).c_str(),ImVec2(width,width*0.55f));
                preview(ImGui::GetWindowDrawList(),i,p,ImVec2(p.x+width,p.y+width*0.55f));
            }
        }
        ImGui::TreePop();
    }
    ImGui::TextWrapped("%s",Port_TagText("Choose targeting and menu buttons here. F1 > Controls binds those buttons to keys or gamepad inputs for each player. Controller Setup assigns devices to players. Target and lock-off buttons replace their normal battle actions."));
    // The player's guide (also Modded Modes > How to Play): first steps, and how to play online.
    for(int page=0;page<2;page++) {
        if(!ImGui::TreeNode(Port_TagGuideTitle(page))) continue;
        for(int line=0;line<9;line++) {
            char text[320];
            if(TagGuide_Text(page,line,text,sizeof(text))) ImGui::BulletText("%s",text);
        }
        ImGui::TreePop();
    }
}
extern "C" void Port_TagOptionFormat(int id,int v,unsigned output,int size) {
    if(id<0||id>=TAG_OPT_COUNT||size<1)return;
    char *p=(char *)(uintptr_t)output;
    const char *label=nullptr;
    if(id>=TAG_OPT_TAG_DAMAGE_DOUBLE_FINISH && id<=TAG_OPT_TAG_DAMAGE_BLUE_GALICK) {   // an attack's own damage
        if(v<=0)snprintf(p,size,"%s",Port_TagText("General amount"));
        else snprintf(p,size,Port_TagText("%d.%02d health bars"),v/10000,(v%10000)/100);
        return;
    }
    switch(id) {
    case TAG_OPT_TAG_DAMAGE_SCALING:label=v?"By enemy toughness":"Same for everyone";break;
    case TAG_OPT_TARGET_BUTTON:case TAG_OPT_LOCKOFF_BUTTON:
    case TAG_OPT_REVIVE_ASK_BUTTON:case TAG_OPT_REVIVE_SEND_BUTTON:label=TagControl_Name(v);break;
    case TAG_OPT_CPU_REVIVE:{static const char *s[]={"Off","Sometimes","Often"};label=s[std::clamp(v,0,2)];break;}
    case TAG_OPT_TAG_ATTACK_CPU:{static const char *s[]={"On","Answer players only","Off"};label=s[std::clamp(v,0,2)];break;}
    case TAG_OPT_TAG_CHASE_METER:{static const char *s[]={"Each chase fills it (8 %)","No change","A chase costs 25 %"};label=s[std::clamp(v,0,2)];break;}
    case TAG_OPT_TAG_CHASE_LINKS:snprintf(p,size,"%d",v);return;
    case TAG_OPT_MENU_BUTTON:label=TagControl_Name(TagControl_MenuButton(v));break;
    case TAG_OPT_TARGET_HOLD:case TAG_OPT_LOCKOFF_HOLD:snprintf(p,size,Port_TagText("%d.%02d seconds"),v/100,v%100);return;
    case TAG_OPT_TARGET_ORDER:{static const char *s[]={"Left to right","Nearest first","Selection order"};label=s[v];break;}
    case TAG_OPT_TAG_ATTACK_COST:{static const char *s[]={"Meter only","+ 1 blast stock each","+ 2 blast stocks each","+ 2 ki bars each"};label=s[v&3];break;}
    case TAG_OPT_TARGET_ATTACKER:{static const char *s[]={"Never","Press during warning","When hit"};label=s[v];break;}
    case TAG_OPT_TARGET_AFTER_KO:label=v?"Game default":"Nearest camera centre";break;
    case TAG_OPT_TARGET_STICK:{static const char *s[]={"Off","Hold target button and flick","Flick the right stick"};label=s[v];break;}
    case TAG_OPT_TARGET_STYLE:{static const char *s[]={"Arrow","Ring","Corner reticle","Arrow and ring"};label=s[v];break;}
    case TAG_OPT_OUTNUMBERED:{static const char *s[]={"Off","Balanced","Strong","Custom"};label=s[v];break;}
    case TAG_OPT_OUT_SCOPE:label=v?"Smaller team or 2+ attackers":"Smaller team";break;
    case TAG_OPT_OUT_PROTECTION:snprintf(p,size,Port_TagText("%d.%d seconds (Custom)"),v/10,v%10);return;
    case TAG_OPT_OUT_BREAKER:snprintf(p,size,Port_TagText(v?"%d hits (Custom)":"Off (Custom)"),v);return;
    case TAG_OPT_CINEMATIC_PAUSE:label=v==2?"Pause other fighters":v==1?"Pause only the target":"Keep other fighters moving";break;
    case TAG_OPT_THREE_WIDE:label=v?"Full width bottom view":"Centered bottom view";break;
    case TAG_OPT_UNLOCKED_HUD:label=v==0?"Always shown":v==1?"Only with one enemy":"Hidden";break;
    case TAG_OPT_REVIVE_SECONDS:case TAG_OPT_FUSION_SECONDS:case TAG_OPT_FUSION_SWAP_SECONDS:
        snprintf(p,size,Port_TagText("%d seconds"),v);return;
    case TAG_OPT_REVIVE_RADIUS:case TAG_OPT_BEAM_ASSIST_RANGE:case TAG_OPT_REVIVE_WAVE_HEIGHT:snprintf(p,size,Port_TagText("%d units"),v);return;
    case TAG_OPT_REVIVE_STOCKS:snprintf(p,size,Port_TagText("%d blast stocks"),v);return;
    case TAG_OPT_GIANT_ARMOR:snprintf(p,size,"%d",v);return;
    case TAG_OPT_CPU_LEVEL_ALLIES:case TAG_OPT_CPU_LEVEL_ENEMIES:{
        static const char *bt3[]={"Very Weak","Weak","Normal","Strong","Very Strong"},*bt4[]={"Easy","Normal","Hard","Very Hard","Z Hard"};
        label=v<=0?"Game default":(PortGame_IsBT4()?bt4:bt3)[std::min(v,5)-1];break;}
    case TAG_OPT_HEALTH_P1:case TAG_OPT_HEALTH_P2:case TAG_OPT_HEALTH_P3:case TAG_OPT_HEALTH_P4:
    case TAG_OPT_HEALTH_CPU_ALLIES:case TAG_OPT_HEALTH_CPU_ENEMIES:snprintf(p,size,"x%d.%02d",v/100,v%100);return;
    case TAG_OPT_MESSAGE_POSITION:label=v?"Under your health bar":"Usual places";break;
    case TAG_OPT_TAUNT_BUTTON:{static const char *s[]={"Off","Select","Select + Up","Select + Down"};label=s[std::clamp(v,0,3)];break;}
    case TAG_OPT_RUMBLE_ENTRY_SECONDS:snprintf(p,size,Port_TagText("%d seconds"),v);return;
    case TAG_OPT_RUMBLE_MIN_FIELD:snprintf(p,size,Port_TagText(v==1?"%d fighter":"%d fighters"),v);return;
    case TAG_OPT_RUMBLE_ELIMINATION:{static const char *s[]={"KO","KO or ring-out","Ring-outs only"};label=s[std::clamp(v,0,2)];break;}
    case TAG_OPT_TAG_ATTACK_SECONDS:snprintf(p,size,Port_TagText("%d seconds"),v);return;
    case TAG_OPT_TAG_ATTACK_DAMAGE:snprintf(p,size,Port_TagText("%d.%d health bars"),v/10000,(v%10000)/1000);return;
    default:
        if(tagOptionInfo[id].max>2){snprintf(p,size,Port_TagText("%d percent"),v);return;}
        if(tagOptionInfo[id].group==2 && id!=TAG_OPT_CINEMATIC_PAUSE && id!=TAG_OPT_LOCAL_CINEMATICS)label=v?"Shared camera":"Keep player views";
        else label=v?"On":"Off";
    }
    snprintf(p,size,"%s",Port_TagText(label));
}
extern "C" void Port_TagOptionValue(int id,unsigned output,int size) { Port_TagOptionFormat(id,Port_TagOption(id),output,size); }
// Two teams are blue and red. Three to five teams have a colour each: blue, red, green, gold, violet.
static int hudTeams=2;
static ImU32 team(int t) {
    static const ImU32 squad[5]={IM_COL32(75,195,255,255),IM_COL32(255,115,95,255),IM_COL32(88,224,120,255),
                                 IM_COL32(255,208,64,255),IM_COL32(192,128,255,255)};
    if(hudTeams>=3) return squad[t>=0&&t<5?t:0];
    return t?IM_COL32(255,115,95,255):IM_COL32(75,195,255,255);
}
// The fill of a team's health meter: with two teams the disc's own blue or red (chosen from the colour, as
// always); with three or more the tinted art, or green and violet would share the red team's fill.
static int team_art() { return hudTeams>=3?6:-1; }
static float clamp(float v){return std::clamp(v,0.0f,1.0f);}
static void text(ImDrawList *d,float x,float y,float size,ImU32 color,const char *s,float width=10000) {
    s=Port_TagText(s);
    ImFont *font=ImGui::GetFont();
    size*=2.0f;
    float w=font->CalcTextSizeA(size,10000,0,s).x;
    if(w>width) size*=width/w;
    d->AddText(font,size,ImVec2(x+1,y+1),IM_COL32(0,0,0,240),s);
    d->AddText(font,size,ImVec2(x,y),color,s);
}
static void bar(ImDrawList *d,float x,float y,float w,float h,float fill,ImU32 color,int palette=-1) {
    if(Port_TagOption(TAG_OPT_STYLED_HUD)) {
        h=std::max(h,w*0.055f);
        float shear=h*0.5f;
        if(artTextures[0]) {
            auto image=[&](int palette,float left,float top,float width,float height,float u0,float v0,float u1,float v1,ImU32 tint) {
                d->AddImageQuad(ImTextureRef((ImTextureID)(intptr_t)artTextures[palette]),
                    ImVec2(left+shear,top),ImVec2(left+width+shear,top),ImVec2(left+width,top+height),ImVec2(left,top+height),
                    ImVec2(u0/256,v0/64),ImVec2(u1/256,v0/64),ImVec2(u1/256,v1/64),ImVec2(u0/256,v1/64),tint);
            };
            image(0,x-1,y-1,w+2,h+2,64,48,160,60,IM_COL32(255,255,255,220));
            image(0,x,y,w,h,66,0,156,12,IM_COL32_WHITE);
            if(palette<0)palette=((color>>16)&255)>190&&(color&255)<128?5:
                (color&255)>190&&((color>>8)&255)>190?4:3;
            if(fill>0)image(palette,x,y,w*clamp(fill),h,66,0,66+90*clamp(fill),12,palette==6?color:IM_COL32_WHITE);
        } else {
            // Matching slanted silhouette before the first battle loads its art.
            d->AddQuadFilled(ImVec2(x+shear-2,y-2),ImVec2(x+w+shear+2,y-2),ImVec2(x+w+2,y+h+2),ImVec2(x-2,y+h+2),IM_COL32(5,8,12,240));
            d->AddQuadFilled(ImVec2(x+shear,y),ImVec2(x+w+shear,y),ImVec2(x+w,y+h),ImVec2(x,y+h),IM_COL32(40,50,60,255));
            if(fill>0)d->AddQuadFilled(ImVec2(x+shear,y),ImVec2(x+w*clamp(fill)+shear,y),ImVec2(x+w*clamp(fill),y+h),ImVec2(x,y+h),color);
            d->AddLine(ImVec2(x+shear,y),ImVec2(x+w*clamp(fill)+shear,y),IM_COL32(235,250,255,220),std::max(1.0f,h*0.18f));
        }
        return;
    }
    d->AddRectFilled(ImVec2(x-1,y-1),ImVec2(x+w+1,y+h+1),IM_COL32(4,10,18,235),2);
    d->AddRectFilled(ImVec2(x,y),ImVec2(x+w,y+h),IM_COL32(35,45,58,240),1);
    if(fill>0) d->AddRectFilled(ImVec2(x,y),ImVec2(x+w*clamp(fill),y+h),color,1);
}
// ---- The tag meter and the tag attack lines, as the PCSX2 version draws them (bt3 / bt4 tools: tag_rush_hud.py,
// tag_options.py). Lettering in the game's own style (fight_panels_ui.cpp game_text): the first of the game's fonts
// (fonts.tsv), a dark outline, a soft shadow down and right, the fill shaded from top to bottom; squeezed across as
// the game's HUD is in a wide picture (gs_draw.c), so it keeps its place and shape beside the gauges.
ImFont *Ui_FontBold(void);   // ui.cpp
extern "C" int Port_IsWide(void), Port_AspectMilli(void), Port_HudLayout(void), Port_HudSwap(void);
struct TagInk {ImU32 top,bottom;};
static const TagInk kTagGold={IM_COL32(0xFA,0xF2,0x9C,255),IM_COL32(0xE6,0x80,0x2C,255)};   // caption when full
static const TagInk kTagBlue={IM_COL32(0xD6,0xF2,0xFF,255),IM_COL32(0x46,0x9E,0xF2,255)};   // caption while it fills
static const TagInk kTagPale={IM_COL32(0xFF,0xF8,0xB8,255),IM_COL32(0xF0,0xA8,0x40,255)};   // calls, offers, hints
static const TagInk kTagWhite={IM_COL32(0xFF,0xFF,0xFF,255),IM_COL32(0xD8,0xD8,0xCC,255)};  // the attack's name
static const TagInk kTagRed={IM_COL32(0xFF,0xB4,0xA0,255),IM_COL32(0xE4,0x30,0x24,255)};    // a refused call
// One line, the top of its capitals at y, cap = capital height, squeeze = horizontal factor (px). Returns its width.
static float tag_line(ImDrawList *d,float x,float y,float cap,float squeeze,TagInk ink,const char *s,float room=1e9f) {
    ImFont *f=Ui_FontBold();
    if(f==NULL) f=ImGui::GetFont();
    if(!s[0] || cap<2.0f) return 0;
    ImFontBaked *bk=f->GetFontBaked(48.0f);
    ImFontGlyph *g=bk?bk->FindGlyph((ImWchar)'H'):NULL;
    float capAt48=g&&g->Y1>g->Y0?g->Y1-g->Y0:48*0.7f, topAt48=g?g->Y0:48*0.2f;
    float size=48.0f*cap/capAt48;
    float width=f->CalcTextSizeA(size,1e9f,0,s).x*squeeze;
    if(width>room && room>8) {size*=room/width; cap*=room/width; width=room;}
    float pen=y-topAt48*size/48.0f;
    float border=std::max(1.0f,cap/6.0f);
    int v0=d->VtxBuffer.Size;
    for(int k=0;k<12;k++) {   // the shadow: the outlined letters, down and to the right, soft
        float an=k*6.2831853f/12;
        d->AddText(f,size,ImVec2(x+cap*0.16f+cosf(an)*border*1.3f,pen+cap*0.14f+sinf(an)*border*1.3f),IM_COL32(0,0,0,60),s);
    }
    for(int k=0;k<12;k++) {   // the outline
        float an=k*6.2831853f/12;
        d->AddText(f,size,ImVec2(x+cosf(an)*border,pen+sinf(an)*border),IM_COL32(0x2C,0x15,0x1B,255),s);
    }
    int v1=d->VtxBuffer.Size;
    d->AddText(f,size,ImVec2(x,pen),IM_COL32_WHITE,s);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(d,v1,d->VtxBuffer.Size,ImVec2(x,y),ImVec2(x,y+cap),ink.top,ink.bottom);
    if(squeeze!=1.0f) for(int k=v0;k<d->VtxBuffer.Size;k++) d->VtxBuffer[k].pos.x=x+(d->VtxBuffer[k].pos.x-x)*squeeze;
    return width;
}
static void tag_upper(char *s) { for(;*s;s++) if(*s>='a'&&*s<='z') *s=(char)(*s-'a'+'A'); }
// The width tag_line gives the same line (for a centered one).
static float tag_line_width(float cap,float squeeze,const char *s) {
    ImFont *f=Ui_FontBold();
    if(f==NULL) f=ImGui::GetFont();
    if(!s[0] || cap<2.0f) return 0;
    ImFontBaked *bk=f->GetFontBaked(48.0f);
    ImFontGlyph *g=bk?bk->FindGlyph((ImWchar)'H'):NULL;
    float capAt48=g&&g->Y1>g->Y0?g->Y1-g->Y0:48*0.7f;
    return f->CalcTextSizeA(48.0f*cap/capAt48,1e9f,0,s).x*squeeze;
}
static void marker(ImDrawList *d,ImVec2 p,float sc,ImU32 color) {
    if(!Port_TagOption(TAG_OPT_STYLED_HUD)) {
        d->AddTriangleFilled(ImVec2(p.x-4*sc,p.y-3*sc),ImVec2(p.x+4*sc,p.y-3*sc),ImVec2(p.x,p.y+3*sc),color);return;
    }
    for(unsigned n=0;n<sizeof(markerVertices)/sizeof(*markerVertices);n+=3) {
        d->PrimReserve(3,3);unsigned start=d->_VtxCurrentIdx;
        for(unsigned k=0;k<3;k++) {
            auto &v=markerVertices[n+k];
            d->PrimWriteIdx(start+k);d->PrimWriteVtx(ImVec2(p.x+v.x*sc*0.75f,p.y+v.y*sc*0.75f),ImGui::GetFontTexUvWhitePixel(),v.color);
        }
    }
}
static void corners(ImDrawList *d,ImVec2 p,float sc,ImU32 color) {
    for(int dx:{-1,1}) for(int dy:{-1,1}) {
        ImVec2 c(p.x+dx*7*sc,p.y+dy*7*sc);
        for(float thickness:{4*sc,2*sc}) {
            ImU32 ink=thickness>3*sc?IM_COL32(0,0,0,230):color;
            d->AddLine(c,ImVec2(c.x-dx*4*sc,c.y),ink,thickness);
            d->AddLine(c,ImVec2(c.x,c.y-dy*4*sc),ink,thickness);
        }
    }
}
/* Same radii, colour, layered glow and three traveling crests as the PCSX2
 * revival ring. Tessellate at native output resolution, without a texture. */
template<class Project> static void revival_ring(ImDrawList *d,float phase,Project project) {
    if(!Port_TagOption(TAG_OPT_REVIVE_RING))return;
    const float bands[5][3]={{.93f,1.07f,6},{.965f,1.035f,3},{.988f,1.012f,1},{0,1,2},{.92f,1,1}};
    const float height=Port_TagOption(TAG_OPT_REVIVE_WAVE_HEIGHT);
    const int opacity=255*Port_TagOption(TAG_OPT_REVIVE_OPACITY)/100;
    const auto flags=d->Flags;
    // Shared edges must not produce dark antialiasing seams between quads.
    d->Flags&=~ImDrawListFlags_AntiAliasedFill;
    for(int layer=0;layer<(height>0?5:3);layer++) {
        int alpha=int(opacity/bands[layer][2]);if(!alpha)continue;
        ImVec2 previous[2];bool previousValid=false;
        for(int k=0;k<=64;k++) {
            float angle=(k%64)*(6.283185307f/64);
            float cs=cosf(angle),sn=sinf(angle);
            float wave=height*(.6f+.4f*sinf(angle*3+phase));
            ImVec2 now[2]{};bool valid=true;
            for(int edge=0;edge<2;edge++) {
                float radius=layer<3?bands[layer][edge]:1;
                float rise=layer<3?0:wave*bands[layer][edge];
                valid=project(cs*radius,sn*radius,rise,now[edge])&&valid;
            }
            if(k && valid && previousValid)
                d->AddQuadFilled(previous[0],previous[1],now[1],now[0],IM_COL32(112,255,160,alpha));
            previous[0]=now[0];previous[1]=now[1];previousValid=valid;
        }
    }
    d->Flags=flags;
}
static bool has_preview(int i) {
    return i==TAG_OPT_STYLED_HUD || i==TAG_OPT_TARGET_STYLE || i==TAG_OPT_TARGET_MARKER ||
        i==TAG_OPT_ENEMY_OVERHEAD || i==TAG_OPT_ALLY_OVERHEAD || i==TAG_OPT_ALLY_PANEL ||
        i==TAG_OPT_ATTACK_WARNING || i==TAG_OPT_FUSION_METER || i==TAG_OPT_FUSION_TIME_TEXT || i==TAG_OPT_FUSION_COUNTDOWN ||
        i==TAG_OPT_FUSION_OWNER || i==TAG_OPT_REVIVE_RING || i==TAG_OPT_REVIVE_OPACITY ||
        i==TAG_OPT_REVIVE_WAVE_HEIGHT || i==TAG_OPT_REVIVE_WAVE_SPEED ||
        i==TAG_OPT_REVIVE || i==TAG_OPT_REVIVE_SECONDS || i==TAG_OPT_REVIVE_STOCKS || i==TAG_OPT_THREE_WIDE;
}
static void preview(ImDrawList *d,int id,ImVec2 p,ImVec2 end) {
    float w=end.x-p.x,h=end.y-p.y,sc=w/190;
    d->PushClipRect(p,end,true);
    d->AddRectFilled(p,end,IM_COL32(18,27,36,245),6*sc);
    d->AddRect(p,end,IM_COL32(203,170,91,220),6*sc,0,sc);
    text(d,p.x+8*sc,p.y+6*sc,5*sc,IM_COL32(255,225,160,255),"EXAMPLE",w-16*sc);
    ImVec2 c(p.x+w/2,p.y+h*0.60f);
    if(id==TAG_OPT_THREE_WIDE) {
        float x=p.x+10*sc,y=p.y+25*sc,r=w-20*sc,b=h-35*sc;
        for(int k=0;k<3;k++) {
            float ww=(k==2&&Port_TagOption(id))?r:r/2-2*sc;
            float xx=k<2?x+k*(r/2+sc):x+(r-ww)/2;
            float yy=y+(k==2?b/2:0);
            d->AddRectFilled(ImVec2(xx,yy),ImVec2(xx+ww,yy+b/2-2*sc),team(k==1),3*sc);
        }
    } else if(id==TAG_OPT_REVIVE_RING || id==TAG_OPT_REVIVE_OPACITY ||
              id==TAG_OPT_REVIVE_WAVE_HEIGHT || id==TAG_OPT_REVIVE_WAVE_SPEED) {
        if(Port_TagOption(TAG_OPT_REVIVE_RING)) {
            float phase=float(SDL_GetTicks()%100000)*.000062831853f*Port_TagOption(TAG_OPT_REVIVE_WAVE_SPEED);
            revival_ring(d,phase,[&](float x,float z,float rise,ImVec2 &out) {
                out=ImVec2(c.x+x*58*sc,c.y+z*18*sc-rise*.6f*sc);return true;
            });
        } else text(d,c.x-20*sc,c.y,7*sc,IM_COL32_WHITE,"Hidden");
    } else if(id==TAG_OPT_REVIVE || id==TAG_OPT_REVIVE_SECONDS || id==TAG_OPT_REVIVE_STOCKS) {
        if(Port_TagOption(TAG_OPT_REVIVE)) {
            char label[64];
            snprintf(label,sizeof(label),Port_TagText("Reviving - %ds / %d stocks"),
                     Port_TagOption(TAG_OPT_REVIVE_SECONDS),Port_TagOption(TAG_OPT_REVIVE_STOCKS));
            text(d,p.x+10*sc,p.y+27*sc,6*sc,IM_COL32(110,255,210,255),label,w-20*sc);
            bar(d,p.x+15*sc,c.y,w-36*sc,7*sc,0.65f,IM_COL32(100,255,200,255),1);
        } else text(d,c.x-20*sc,c.y,7*sc,IM_COL32_WHITE,"Disabled");
    } else if(id==TAG_OPT_TARGET_STYLE || id==TAG_OPT_TARGET_MARKER) {
        if(Port_TagOption(TAG_OPT_TARGET_MARKER)) {
            int style=Port_TagOption(TAG_OPT_TARGET_STYLE);
            if(style==0||style==3)marker(d,ImVec2(c.x,c.y-10*sc),sc*1.4f,team(1));
            if(style==1||style==3){d->AddCircle(c,16*sc,IM_COL32(20,15,0,255),32,4*sc);d->AddCircle(c,16*sc,IM_COL32(255,221,45,255),32,2*sc);}
            if(style==2)corners(d,c,sc*2,team(1));
        } else text(d,c.x-20*sc,c.y,7*sc,IM_COL32_WHITE,"Hidden");
    } else if(id==TAG_OPT_ATTACK_WARNING) {
        if(Port_TagOption(id)) {
            ImVec2 a(c.x,c.y-21*sc),b(c.x-6*sc,c.y-9*sc),e(c.x+6*sc,c.y-9*sc);
            d->AddTriangle(a,b,e,IM_COL32(0,0,0,255),3*sc);
            d->AddTriangleFilled(a,b,e,IM_COL32(245,55,40,255));
            text(d,c.x-45*sc,c.y+8*sc,6*sc,IM_COL32(255,85,60,255),"ENEMY ATTACKING");
        }
        else text(d,c.x-20*sc,c.y,7*sc,IM_COL32_WHITE,"Hidden");
    } else {
        bool on=id==TAG_OPT_STYLED_HUD || Port_TagOption(id);
        bool fusion=id==TAG_OPT_FUSION_METER||id==TAG_OPT_FUSION_TIME_TEXT||id==TAG_OPT_FUSION_OWNER||id==TAG_OPT_FUSION_COUNTDOWN;
        if(id==TAG_OPT_FUSION_METER || id==TAG_OPT_FUSION_TIME_TEXT) {
            if(Port_TagOption(TAG_OPT_FUSION_TIME_TEXT))text(d,p.x+10*sc,p.y+27*sc,6*sc,
                IM_COL32(255,225,160,255),"Fusion - 42s remaining",w-20*sc);
            if(Port_TagOption(TAG_OPT_FUSION_METER))bar(d,p.x+15*sc,c.y,w-36*sc,7*sc,0.65f,IM_COL32(255,220,120,255));
            if(!Port_TagOption(TAG_OPT_FUSION_TIME_TEXT) && !Port_TagOption(TAG_OPT_FUSION_METER))
                text(d,c.x-20*sc,c.y,7*sc,IM_COL32_WHITE,"Hidden");
            d->PopClipRect();return;
        }
        if(on) {
            text(d,p.x+10*sc,p.y+27*sc,6*sc,IM_COL32(255,225,160,255),
                fusion?(id==TAG_OPT_FUSION_OWNER?"Fused - P1 has control":id==TAG_OPT_FUSION_COUNTDOWN?"P2 takes control in 5s":"Fusion - 42s remaining"):"Teammate health",w-20*sc);
            if(!fusion || id==TAG_OPT_FUSION_METER)bar(d,p.x+15*sc,c.y,w-36*sc,7*sc,0.65f,fusion?IM_COL32(255,220,120,255):team(0));
        } else text(d,c.x-20*sc,c.y,7*sc,IM_COL32_WHITE,"Hidden");
    }
    d->PopClipRect();
}
void TagHud_Draw() {
    load_art();
    OnlinePreview op;Uint64 at;
    SDL_LockSpinlock(&lock);op=onlinePreview;at=onlinePreviewTime;SDL_UnlockSpinlock(&lock);
    if(TagNet_NativeMenu() && at && SDL_GetTicks()-at<100 && !gPortOverlayOpen && gUiPresentW>0) {
        float sx=gUiPresentW/512.0f,sy=gUiPresentH/448.0f;
        previewValues=op.values;
        preview(ImGui::GetBackgroundDrawList(),op.id,
            ImVec2(gUiPresentX+op.rect[0]*sx,gUiPresentY+op.rect[1]*sy),
            ImVec2(gUiPresentX+op.rect[2]*sx,gUiPresentY+op.rect[3]*sy));
        previewValues=nullptr;
    }
    int opt=previewOption.load();
    if(opt>=0 && SDL_GetTicks()-previewTime.load()<150 && has_preview(opt) && gUiPresentW>0) {
        float sx=gUiPresentW/512.0f,sy=gUiPresentH/448.0f;
        preview(ImGui::GetBackgroundDrawList(),opt,
            ImVec2(gUiPresentX+304*sx,gUiPresentY+191*sy),ImVec2(gUiPresentX+494*sx,gUiPresentY+320*sy));
    }
    TagHudState s;
    SDL_LockSpinlock(&lock); s=latest; SDL_UnlockSpinlock(&lock);
    hudTeams=s.active?s.teamCount:2;
    if(!s.active||gUiPresentW<=0||gUiPresentH<=0) return;
    ImDrawList *d=ImGui::GetBackgroundDrawList();
    float sx=gUiPresentW/512.0f, sy=gUiPresentH/448.0f;
    auto point=[&](float x,float y){return ImVec2(std::round(gUiPresentX+x*sx),std::round(gUiPresentY+y*sy));};
    if(s.teamCount>=3 && s.winnerTeam>=0 && s.winnerTeam<5) {
        // The native result knows two sides. Name the winning team once, over the whole window, in its colour:
        // on a dark plate and outlined all round, because it stands on sky, clouds or grass.
        static const float around[8][2]={{-1,0},{1,0},{0,-1},{0,1},{-.7f,-.7f},{.7f,-.7f},{-.7f,.7f},{.7f,.7f}};
        char banner[64];
        snprintf(banner,sizeof(banner),Port_TagText("TEAM %d WINS"),s.winnerTeam+1);
        ImFont *font=ImGui::GetFont();
        ImU32 color=team(s.winnerTeam);
        float size=40*std::min(sx,sy),room=gUiPresentW*0.8f;
        float width=font->CalcTextSizeA(size,10000,0,banner).x;
        if(width>room){size*=room/width;width=room;}
        float x=std::round(gUiPresentX+(gUiPresentW-width)*0.5f),y=std::round(gUiPresentY+gUiPresentH*0.16f);
        float edge=std::max(2.0f,size*0.055f),side=size*0.55f;
        d->AddRectFilled(ImVec2(x-side,y-size*0.06f),ImVec2(x+width+side,y+size*1.2f),IM_COL32(6,10,20,170),size*0.22f);
        d->AddRectFilled(ImVec2(x-side*0.5f,y+size*1.08f),ImVec2(x+width+side*0.5f,y+size*1.13f),color,size*0.025f);
        for(int k=0;k<8;k++) d->AddText(font,size,ImVec2(x+around[k][0]*edge,y+around[k][1]*edge),IM_COL32(0,0,0,255),banner);
        d->AddText(font,size,ImVec2(x,y),color,banner);
        d->AddText(font,size,ImVec2(x+std::max(1.0f,size*0.025f),y),color,banner);
    }
    // Tag attack flashes belong to the scene, not to the indicators: drawn even when those are hidden.
    if(!s.paused) for(int v=0;v<(s.shared?1:s.views);v++) {
        const TagHudView &view=s.view[v];
        unsigned c=view.tagFlash;
        if(!view.visible || (c>>24)==0) continue;
        int x=s.shared?0:view.rect[0],y=s.shared?0:view.rect[1],w=s.shared?512:view.rect[2],h=s.shared?448:view.rect[3];
        d->AddRectFilled(point(x,y),point(x+w,y+h),IM_COL32(c&255,(c>>8)&255,(c>>16)&255,c>>24));
    }
    if(!s.shown || s.paused || Port_TagOption(TAG_OPT_HIDE_ALL_HUD)) return;
    const bool onlineObserver=TagNet_Active() && TagNet_Observer();
    int views=s.shared?1:s.views;
    for(int v=0;v<views;v++) {
        if(!s.view[v].visible) continue;
        TagHudView &view=s.view[v]; int actor=view.actor; auto &a=s.actors[actor];
        int x=s.shared?0:view.rect[0],y=s.shared?0:view.rect[1],w=s.shared?512:view.rect[2],h=s.shared?448:view.rect[3];
        ImVec2 begin=point(x,y),end=point(x+w,y+h);
        d->PushClipRect(begin,end,true);
        float sc=std::min(sx,sy)*(s.views>=3&&!s.shared?0.73f:s.views==2&&!s.shared?0.78f:1.0f);
        float margin=6*sc;
        char label[96]; int controller=a.fusionBody>=0?a.fusionController:a.player;
        if(view.spectating) snprintf(label,sizeof(label),Port_TagText("Watching %s"),TagHud_Name(a.chara));
        else snprintf(label,sizeof(label),controller>=0?"P%d":"CPU %d",controller>=0?controller+1:actor+1);
        // Native panels use half scale in every split rectangle and full
        // scale only in the merged/fullscreen view.
        // Names, event messages and combo counters occupy the area below
        // the native gauges. Keep our status block below their full extent,
        // even while they slide or grow on a hit.
        float row=begin.y+216*sy*(w==512&&h==448?1.0f:0.5f);
        bool allies=Port_TagOption(TAG_OPT_ALLY_PANEL)!=0;
        bool columns=allies&&(a.fusionBody>=0||a.assistAlly>=0||a.assistPower>100);
        float statusX=begin.x+margin;
        float statusWidth=end.x-begin.x-2*margin;
        if(columns) statusWidth=(statusWidth-margin)*0.5f;
        float allyRow=row+20*sc;
        if(!onlineObserver && (view.spectating ? Port_TagOption(TAG_OPT_SPECTATOR_NAME) : Port_TagOption(TAG_OPT_PLAYER_LABELS)))
            text(d,statusX,row,8*sc,team(a.team),label,statusWidth);
        for(int i=0;i<s.count;i++) if(allies&&i!=actor&&s.actors[i].team==a.team) {
            auto &ally=s.actors[i];
            if(ally.fusedInto>=0 || ally.absent) continue;
            snprintf(label,sizeof(label),"%s %s",Port_TagText(ally.eliminated?"OUT":ally.down?"DOWN":"ALLY"),TagHud_Name(ally.chara));
            if(Port_TagOption(TAG_OPT_ALLY_NAMES)) {
                text(d,statusX,allyRow,8*sc,team(a.team),label,statusWidth); allyRow+=18*sc;
            }
            bar(d,statusX,allyRow,std::min(80*sc,statusWidth-3*sc),3*sc,
                ally.hpMax>0?(float)ally.hp/ally.hpMax:0,team(a.team),team_art()); allyRow+=8*sc;
        }
        if(columns) statusX+=statusWidth+margin;
        else if(!allies) row+=20*sc;
        for(int i=0;i<s.count;i++) {
            auto &other=s.actors[i]; auto &head=view.heads[i];
            if(other.fusedInto>=0 || other.absent) continue;
            if(head.visible && other.practiceLabel[0] && Port_TagOption(TAG_OPT_PRACTICE_LABELS)) {
                ImVec2 p=point(head.x,head.y);
                float hs=sc*head.scale, fs=14*hs;
                float width=ImGui::GetFont()->CalcTextSizeA(fs,10000,0,other.practiceLabel).x;
                bool clear=true;
                for(int j=0;j<s.count;j++)if(j!=i && !s.actors[j].absent && s.actors[j].practiceLabel[0] && view.heads[j].visible) {
                    auto &q=view.heads[j];
                    if(i==a.target || (j!=a.target && (q.scale<head.scale || (q.scale==head.scale && j>i))))continue;
                    ImVec2 qp=point(q.x,q.y);
                    float qw=ImGui::GetFont()->CalcTextSizeA(14*sc*q.scale,10000,0,s.actors[j].practiceLabel).x;
                    if(fabsf(qp.x-p.x)<(width+qw)*.5f+3*sc && fabsf(qp.y-p.y)<18*sc){clear=false;break;}
                }
                if(clear)text(d,p.x-width*.5f,p.y-29*hs,fs*.5f,IM_COL32(255,240,170,255),other.practiceLabel);
            }
            if(i!=actor && head.visible && i==a.target && Port_TagOption(TAG_OPT_TARGET_MARKER)) {
                ImVec2 p=point(head.x,head.y); p.y-=(other.practiceLabel[0]&&Port_TagOption(TAG_OPT_PRACTICE_LABELS)?46:other.down?45:12)*sc;
                int style=Port_TagOption(TAG_OPT_TARGET_STYLE);
                auto color=team(other.team);
                if(style==0||style==3) marker(d,p,sc,color);
                if(style==1||style==3) {d->AddCircle(p,6*sc,IM_COL32(0,0,0,230),24,4*sc);d->AddCircle(p,6*sc,IM_COL32(255,221,45,255),24,2*sc);}
                if(style==2)corners(d,p,sc,color);
            }
            if(Port_TagOption(TAG_OPT_ATTACK_WARNING) && other.team!=a.team && other.target==actor && !other.down&&!other.eliminated) {
                auto &warning=view.warnings[i];ImVec2 p=point(warning.x,warning.y);
                // Keep the pointer beside the fighter's health and target
                // marker. Offscreen threats still use the viewport edge.
                if(warning.visible)p.x+=34*sc;
                float cx=(begin.x+end.x)*0.5f,cy=(begin.y+end.y)*0.5f;
                float dx=p.x-cx,dy=p.y-cy,rx=(end.x-begin.x)*0.5f-15*sc,ry=(end.y-begin.y)*0.5f-25*sc;
                if(!warning.visible || fabsf(dx)>rx || fabsf(dy)>ry) {
                    float ratio=std::max(fabsf(dx)/rx,fabsf(dy)/ry);
                    if(ratio>0.001f){p.x=cx+dx/ratio;p.y=cy+dy/ratio;}
                }
                float angle=atan2f(p.y-cy,p.x-cx),cs=cosf(angle),sn=sinf(angle),r=6*sc;
                ImU32 col=other.attacking&&s.frame%12<6?IM_COL32(255,220,155,255):IM_COL32(245,55,40,255);
                ImVec2 tip(p.x+cs*r,p.y+sn*r),a1(p.x-cs*r-sn*r*.65f,p.y-sn*r+cs*r*.65f),a2(p.x-cs*r+sn*r*.65f,p.y-sn*r-cs*r*.65f);
                d->AddTriangle(tip,a1,a2,IM_COL32(0,0,0,255),3*sc);d->AddTriangleFilled(tip,a1,a2,col);
            }
            if(s.reviveEnabled&&other.team==a.team&&other.down&&!other.eliminated) {
                const auto &r=view.rings[i];
                float phase=s.frame*(6.283185307f/3000)*Port_TagOption(TAG_OPT_REVIVE_WAVE_SPEED)+i*(17*6.283185307f/256);
                if(r.visible)revival_ring(d,phase,[&](float x,float z,float rise,ImVec2 &out) {
                    float clip[4];
                    for(int k=0;k<4;k++)clip[k]=r.centre[k]+x*r.x[k]+z*r.z[k]+rise*r.y[k];
                    if(!std::isfinite(clip[3])||clip[3]<=.3f)return false;
                    float px=clip[0]/clip[3]-1792,py=clip[1]/clip[3]-1824;
                    if(!std::isfinite(px)||!std::isfinite(py))return false;
                    out=point(px,py);
                    // Reject near-plane/boundary quads rather than allowing
                    // giant ribbons or spilling into another player's view.
                    return out.x>=begin.x&&out.x<=end.x&&out.y>=begin.y&&out.y<=end.y;
                });
            } else if(i!=actor&&head.visible&&!other.down&&!other.eliminated) {
                ImVec2 p=point(head.x,head.y);
                float hs=sc*head.scale;
                if(Port_TagOption(other.team==a.team?TAG_OPT_ALLY_OVERHEAD:TAG_OPT_ENEMY_OVERHEAD))
                    bar(d,p.x-20*hs,p.y,40*hs,3*hs,other.hpMax>0?(float)other.hp/other.hpMax:0,team(other.team),team_art());
            }
        }

        // "Mod Messages: under your health bar" puts the messages below in one column right of the native reserve
        // portraits, under the gauges (where the fusion lines already are), instead of their usual places.
        const bool under=Port_TagOption(TAG_OPT_MESSAGE_POSITION)!=0;
        const float columnScale=w==512&&h==448?1.0f:0.5f;
        const float columnX=begin.x+94*sx*columnScale;
        float columnY=begin.y+78*sy*columnScale;
        struct Message {char text[128];ImU32 color;float fill;};
        Message messages[6];int messageCount=0;
        auto message=[&](const char *t,ImU32 color,float fill=-1) {
            if(messageCount<6) {snprintf(messages[messageCount].text,sizeof(messages[0].text),"%s",t);
                messages[messageCount].color=color;messages[messageCount++].fill=fill;}
        };
        if(view.reviveBody>=0) {
            const auto &body=s.actors[view.reviveBody];
            int cost=s.reviveCost,have=a.stocks/100000,missing=std::max(0,cost-have);
            // The prompt says what a revival costs and, in red, when this fighter cannot pay it yet.
            if(missing) snprintf(label,sizeof(label),Port_TagText(cost==1?"Need 1 blast stock to revive - you have %d":
                "Need %d blast stocks to revive - you have %d"),cost==1?have:cost,have);
            else if(cost>0) snprintf(label,sizeof(label),Port_TagText(cost==1?"Reviving - %d%% (costs 1 blast stock)":
                "Reviving - %d%% (costs %d blast stocks)"),body.reviveTicks*100/std::max(1,s.reviveDuration),cost);
            else snprintf(label,sizeof(label),Port_TagText("Reviving - %d%%"),body.reviveTicks*100/std::max(1,s.reviveDuration));
            const ImU32 color=missing?IM_COL32(255,110,90,255):IM_COL32(110,255,210,255);
            const bool shown=Port_TagOption(missing?TAG_OPT_REVIVE_COST_TEXT:TAG_OPT_REVIVE_PROGRESS_TEXT)!=0;
            const float progress=(float)body.reviveTicks/std::max(1,s.reviveDuration);
            if(under) {
                if(shown) message(label,color,missing?-1:progress);
                else if(!missing) message("",color,progress);
            } else {
                float available=end.x-begin.x-2*margin;
                float width=std::min(available,ImGui::GetFont()->CalcTextSizeA(18*sc,10000,0,label).x);
                float x=(begin.x+end.x-width)*.5f,y=end.y-77*sc;
                if(shown) text(d,x,y,9*sc,color,label,available);
                if(!missing) bar(d,(begin.x+end.x)*.5f-42*sc,y+25*sc,84*sc,5*sc,progress,IM_COL32(100,255,200,255),1);
            }
        }
        // Observers have no control actor. Never index actors[-1] or offer
        // another participant's fusion/assist/takeover controls to a viewer.
        const bool controls=view.controlActor>=0 && view.controlActor<s.count && !onlineObserver;
        const int request=controls?s.actors[view.controlActor].fusionRequest:-1;
        const int tagOffer=controls?s.actors[view.controlActor].tagOffer:-1;
        // The tag meter and its lines as the PCSX2 version places them (tag_rush_hud.py, tag_options.py), in the
        // HUD's own pixels (512 x 448) of the subject's status panel, moved as gs_draw.c moves the game's HUD: narrowed
        // about its anchor in a wide picture, half size in a split view. One view: the caption at FULL_X, FULL_LABEL,
        // the bar 9 below it, 64 wide; the lines from FULL_X at MSG_ROW, 12 apart. Split views: caption and bar in
        // the panel's room right of the ki bars (SPLIT_X, SPLIT_Y, SPLIT_ROOM; a narrow room takes the smaller
        // caption, then "TAG"), the lines at 8, 70 of the view. tagTop is kept for the revive orders (0: no tag
        // line at the bottom any more), tagBottom is the lowest pixel of the meter and its lines.
        float tagTop=0,tagBottom=0;
        const bool tagBt4=PortGame_IsBT4()!=0;
        const bool fullView=w==512&&h==448;
        const float narrow=Port_IsWide()?1333.333f/(float)Port_AspectMilli():1.0f;
        const bool middleHud=Port_HudLayout()==2;
        const bool mirrored=fullView && (((a.team&1)!=0)!=(Port_HudSwap()!=0));   // the subject's panel on the right
        auto hudX=[&](float X,bool right)->float {
            float pivot=middleHud?256.0f:right?512.0f:0.0f, xn=pivot+(X-pivot)*narrow, inset=0;
            if(fullView) return x+xn;
            if(y==0&&w==256&&x==0&&right) inset=-12;
            if(y==0&&w==256&&x==256&&!right) inset=12;
            if(w==512&&h==224) inset=right?256.0f:0.0f;
            return x+inset+xn*0.5f;
        };
        auto hudY=[&](float Y)->float {return fullView?y+Y:y+Y*0.5f;};
        const float fullX=tagBt4?111:123, fullLabel=tagBt4?66:38, msgRow=tagBt4?84:56;
        const float splitX=tagBt4?140:122, splitY=tagBt4?40:30, splitRoom=tagBt4?100:122;
        const bool smallViews=!fullView && s.views>=3;
        if(s.tagAttacks && Port_TagOption(TAG_OPT_TAG_ATTACK_METER) && !view.spectating && !a.down) {
            float units=6, mw, lx, ly, barY;   // logical pixels of the window (512 x 448)
            bool compact=false;
            if(fullView) {
                mw=64*narrow; lx=mirrored?hudX(512-fullX-64,true):hudX(fullX,false); ly=hudY(fullLabel); barY=ly+9;
            } else {
                mw=std::min(64.0f,splitRoom*0.5f*narrow);
                units=mw>=54?6:5; compact=mw<45;
                lx=hudX(splitX,false); ly=hudY(splitY)+3; barY=ly+1.5f*units;
            }
            const bool ready=a.tagMeter>=1000;
            tag_line(d,begin.x+(lx-x)*sx,begin.y+(ly-y)*sy,6.25f*units/6*sy,narrow*sx/sy,ready?kTagGold:kTagBlue,
                Port_TagText(compact?"TAG":"TAG ATTACK"),(x+w-lx)*sx);
            const float bx=begin.x+(lx-x)*sx, by=begin.y+(barY-y)*sy, bw=mw*sx;
            bar(d,bx,by,bw,4*sy,a.tagMeter/1000.0f,ready?IM_COL32(255,216,80,255):IM_COL32(80,192,255,255));
            tagBottom=by+6*sy;
            if(a.tagCostKind>0) {
                // Cost pips right of the meter: blast-stock badges or ki bars, lit for what the fighter has.
                const float ps=sy*units/6;
                for(int k=0;k<a.tagCostNeed;k++) {
                    const bool lit=k<a.tagCostHave;
                    const float pw=(a.tagCostKind==2?9:7)*ps*narrow, ph=7*ps;
                    const float px=bx+bw+(4+k*(a.tagCostKind==2?11:9))*ps*narrow+bw*0.03f, py=by+2*sy-ph*0.5f;
                    const ImU32 c=a.tagCostKind==2?(lit?IM_COL32(120,255,120,255):IM_COL32(45,80,45,210))
                                                 :(lit?IM_COL32(255,200,60,255):IM_COL32(80,62,28,210));
                    if(a.tagCostKind==2) {
                        d->AddRectFilled(ImVec2(px-1,py+1),ImVec2(px+pw+1,py+ph-1),IM_COL32(20,20,20,220),2*ps);
                        d->AddRectFilled(ImVec2(px,py+2),ImVec2(px+pw,py+ph-2),c,2*ps);
                    } else {
                        d->AddCircleFilled(ImVec2(px+pw*0.5f,py+ph*0.5f),ph*0.5f+1,IM_COL32(20,20,20,220),16);
                        d->AddCircleFilled(ImVec2(px+pw*0.5f,py+ph*0.5f),ph*0.5f,c,16);
                    }
                }
            }
        }
        {
            // The lines, one group at a time as PCSX2 draws them: a refused call (red) > the subject's own call
            // ("CALLING <partner>:" and the attack) > a teammate's call ("<caller> CALLS:", the attack, how to join)
            // > the Left / Right hint while Charge Ki is held with a full meter.
            char lines[3][160]; TagInk inks[3]; int n=0;
            if(controls && !view.spectating && a.chasePrompt>0) {
                // The team chase's prompt (tag_chase.h; PCSX2: tag_chase.py DRAW) before every other line, alone: in a
                // player's own view, "CROSS: CHASE" or "TRIANGLE: TEAM FINISH" flashing white and gold, and under it
                // the window's draining bar (full while his teammate still chases). Team Chase: Larger Center Prompt:
                // the same, larger (10 units), in the middle of the view at 62/256 of its height.
                char line[96];
                snprintf(line,sizeof(line),"%s",Port_TagText(a.chasePrompt==1?"CROSS: CHASE":"TRIANGLE: TEAM FINISH"));
                tag_upper(line);
                const TagInk ink=a.chaseGold?kTagGold:kTagWhite;
                const float fill=a.chaseWindow>0?(float)a.chaseTicks/(float)a.chaseWindow:0.0f;
                const ImU32 gold=IM_COL32(255,216,80,255);
                if(Port_TagOption(TAG_OPT_TAG_CHASE_LARGE_HUD)) {
                    const float units=10, cx=x+w*0.5f, cy=y+h*62.0f/256.0f, cap=6.25f*units/6*sy, squeeze=narrow*sx/sy;
                    const float room=end.x-begin.x-2*margin, tw=std::min(tag_line_width(cap,squeeze,line),room);
                    tag_line(d,begin.x+(cx-x)*sx-tw*0.5f,begin.y+(cy-y)*sy,cap,squeeze,ink,line,room);
                    bar(d,begin.x+(cx-32*narrow-x)*sx,begin.y+(cy+12*units/6+1-y)*sy,64*narrow*sx,3*sy,fill,gold);
                } else {
                    const float units=smallViews?5:6;
                    const float lx=fullView?(mirrored?hudX(512-fullX-200,true):hudX(fullX,false)):x+8;
                    // Leave space for First Attack above the normal damage counter.
                    // Tighten the gap to the timer only in that split-screen layout.
                    const bool counters=!fullView && Port_TagOption(TAG_OPT_NATIVE_HUD) &&
                        (Port_TagOption(TAG_OPT_COMBO_METER) || Port_TagOption(TAG_OPT_DAMAGE_METER));
                    const float ly=y+(fullView?msgRow:(counters?38:70));
                    const float timerY=ly+(counters?10:13);
                    tag_line(d,begin.x+(lx-x)*sx,begin.y+(ly-y)*sy,6.25f*units/6*sy,narrow*sx/sy,ink,line,
                        end.x-(begin.x+(lx-x)*sx)-margin);
                    bar(d,begin.x+(lx-x)*sx,begin.y+(timerY-y)*sy,64*narrow*sx,3*sy,fill,gold);
                    tagBottom=std::max(tagBottom,begin.y+(timerY+4-y)*sy);
                }
            } else if(controls && a.tagRefuse>0) {
                const int need=a.tagCostNeed;
                if(a.tagRefuseWho<0) {
                    if(a.tagCostKind==2) snprintf(lines[n],160,Port_TagText("NEED %d KI BARS"),need);
                    else if(need==1) snprintf(lines[n],160,"%s",Port_TagText("NEED 1 BLAST STOCK"));
                    else snprintf(lines[n],160,Port_TagText("NEED %d BLAST STOCKS"),need);
                } else {
                    const char *name=TagHud_Name(a.tagRefuseWho);
                    if(a.tagCostKind==2) snprintf(lines[n],160,Port_TagText("%s NEEDS %d KI BARS"),name,need);
                    else if(need==1) snprintf(lines[n],160,Port_TagText("%s NEEDS 1 BLAST STOCK"),name);
                    else snprintf(lines[n],160,Port_TagText("%s NEEDS %d BLAST STOCKS"),name,need);
                }
                inks[n++]=kTagRed;
            } else if(controls && a.tagCallMate>=0 && a.tagCallName[0]) {
                snprintf(lines[n],160,Port_TagText("CALLING %s:"),TagHud_Name(a.tagCallMate)); inks[n++]=kTagPale;
                snprintf(lines[n],160,"%s",Port_TagText(a.tagCallName)); inks[n++]=kTagWhite;
            } else if(tagOffer>=0 && tagOffer<s.count && s.actors[view.controlActor].tagMeter>=1000) {
                const auto &me=s.actors[view.controlActor];
                const bool second=me.tagOfferPlan>=0 && Port_TagOption(TAG_OPT_TAG_ATTACK_SECOND);
                char who[48];
                if(s.actors[tagOffer].player>=0) snprintf(who,sizeof(who),"P%d",s.actors[tagOffer].player+1);
                else snprintf(who,sizeof(who),"%s",TagHud_Name(s.actors[tagOffer].chara));
                snprintf(lines[n],160,Port_TagText("%s CALLS:"),who); inks[n++]=kTagPale;
                snprintf(lines[n],160,"%s",Port_TagText(second?me.tagOfferName:"TAG ATTACK")); inks[n++]=kTagWhite;
                snprintf(lines[n],160,"%s",Port_TagText(second?"CHARGE KI + TRIANGLE + LEFT/RIGHT: JOIN":
                                                                "CHARGE KI + TRIANGLE + LEFT: JOIN")); inks[n++]=kTagPale;
            } else if(controls && a.tagHintLeft>=0 && a.tagHintRight>=0) {
                char t[64];
                snprintf(t,sizeof(t),"%s",Port_TagText(a.tagHintLeftName));
                snprintf(lines[n],160,Port_TagText("LEFT: %s"),t); inks[n++]=kTagPale;
                snprintf(t,sizeof(t),"%s",Port_TagText(a.tagHintRightName));
                snprintf(lines[n],160,Port_TagText("RIGHT: %s"),t); inks[n++]=kTagPale;
            }
            if(n) {
                const float units=smallViews?5:6;
                float lx=fullView?(mirrored?hudX(512-fullX-200,true):hudX(fullX,false)):x+8;
                float ly=fullView?y+msgRow:y+70;
                for(int k=0;k<n;k++) {
                    tag_upper(lines[k]);
                    tag_line(d,begin.x+(lx-x)*sx,begin.y+(ly+12*k-y)*sy,6.25f*units/6*sy,narrow*sx/sy,inks[k],lines[k],
                        end.x-(begin.x+(lx-x)*sx)-margin);
                }
                tagBottom=std::max(tagBottom,begin.y+(ly+12*(n-1)+8-y)*sy);
            }
        }
        if(request>=0 && request<s.count && Port_TagOption(TAG_OPT_FUSION_REQUEST_TEXT)) {
            snprintf(label,sizeof(label),Port_TagText("P%d requests fusion - press R3"),s.actors[request].player+1);
            if(under) message(label,IM_COL32(255,220,120,255));
            else text(d,begin.x+margin,end.y-38*sc,9*sc,IM_COL32(255,220,120,255),label,end.x-begin.x-2*margin);
        }
        if(a.fusionBody>=0) {
            // The left edge below the gauge belongs to the native reserve
            // portraits. Start to their right, immediately below HP/ki.
            const float nativeScale=w==512&&h==448?1.0f:0.5f;
            const float fusionX=begin.x+94*sx*nativeScale;
            float fusionY=begin.y+78*sy*nativeScale;
            if(tagBottom>0) fusionY=std::max(fusionY,tagBottom+3*sc);   // below the tag meter and its lines
            const float fusionWidth=end.x-fusionX-margin;
            const auto gold=IM_COL32(255,220,120,255);
            const float width=std::min(148*sc,fusionWidth-3*sc);
            const float textWidth=fusionWidth;
            if(Port_TagOption(TAG_OPT_FUSION_OWNER)) {
                if(a.fusionController>=0) snprintf(label,sizeof(label),Port_TagText("Fused - P%d has control"),a.fusionController+1);
                else snprintf(label,sizeof(label),"%s",Port_TagText("Fused - CPU has control"));
                text(d,fusionX,fusionY,8*sc,gold,label,textWidth); fusionY+=21*sc;
            }
            // Match the PCSX2 HUD: warn only as the control handoff approaches.
            if(a.fusionNext>=0 && a.fusionSwitchSeconds>0 && a.fusionSwitchSeconds<=5 &&
               Port_TagOption(TAG_OPT_FUSION_COUNTDOWN)) {
                snprintf(label,sizeof(label),Port_TagText("P%d takes control in %ds"),a.fusionNext+1,a.fusionSwitchSeconds);
                text(d,fusionX,fusionY,8*sc,gold,label,textWidth); fusionY+=21*sc;
            }
            if(a.fusionSeconds>=0) {
                if(Port_TagOption(TAG_OPT_FUSION_TIME_TEXT)) {
                    snprintf(label,sizeof(label),Port_TagText("Fusion - %ds remaining"),a.fusionSeconds);
                    text(d,fusionX,fusionY,8*sc,gold,label,textWidth); fusionY+=21*sc;
                }
                if(Port_TagOption(TAG_OPT_FUSION_METER)) {
                    bar(d,fusionX,fusionY,width,7*sc,a.fusionDuration>0?(float)a.fusionSeconds/a.fusionDuration:0,gold);
                    fusionY+=15*sc;
                }
            }
            row=std::max(row,fusionY+6*sc);
            columnY=std::max(columnY,fusionY);
        }
        if(a.assistAlly>=0 || a.assistPower>100) {
            snprintf(label,sizeof(label),Port_TagText("Beam assist - %d%% power"),a.assistPower);
            if(Port_TagOption(TAG_OPT_ASSIST_POWER_TEXT)) {
                if(under) message(label,IM_COL32(110,255,210,255));
                else text(d,statusX,row,9*sc,IM_COL32(110,255,210,255),label,statusWidth);
            }
        } else if(controls && !view.spectating && a.assistReady>=0 && request<0 && Port_TagOption(TAG_OPT_ASSIST_HINT_TEXT)) {
            if(under) message("R3 - beam assist (1 stock)",IM_COL32(110,255,210,255));
            else text(d,begin.x+margin,end.y-38*sc,9*sc,IM_COL32(110,255,210,255),
                "R3 - beam assist (1 stock)",end.x-begin.x-2*margin);
        }
        if(view.spectating && !onlineObserver && Port_TagOption(TAG_OPT_SPECTATOR_HINTS)) {
            char spectatorHint[160];
            snprintf(spectatorHint,sizeof(spectatorHint),Port_TagText(view.takeover>=0?"%s - change view   Square - take over teammate":"%s - change spectator view"),TagControl_Name(Port_TagOption(TAG_OPT_TARGET_BUTTON)));
            if(under) message(spectatorHint,IM_COL32(255,220,120,255));
            else text(d,begin.x+margin,end.y-24*sc,9*sc,IM_COL32(255,220,120,255),
                spectatorHint,end.x-begin.x-2*margin);
        }
        // CPU revive orders: "ask this CPU to revive me" while down and watching it (in the takeover prompt's place,
        // one row above it); "send a teammate" while targeting a fallen ally; then the answer for a moment.
        if(!onlineObserver) {
            char order[160];
            const ImU32 gold=IM_COL32(255,220,120,255);
            // With the revival prompt on screen (centred text at -77, its bar at -52) the send prompt and the answer
            // go above it: a narrow split-screen view put them across the prompt and its bar.
            float orderY=view.reviveBody>=0?end.y-98*sc:end.y-52*sc;
            if(tagTop && orderY>tagTop-16*sc) orderY=tagTop-16*sc;   // above the tag lines
            if(view.spectating && view.reviveAsk>=0 && view.reviveAsk<s.count && Port_TagOption(TAG_OPT_SPECTATOR_HINTS)) {
                snprintf(order,sizeof(order),Port_TagText("%s - ask %s to revive you"),
                    Port_TagText(TagControl_Name(Port_TagOption(TAG_OPT_REVIVE_ASK_BUTTON))),TagHud_Name(s.actors[view.reviveAsk].chara));
                if(under) message(order,gold);
                else text(d,begin.x+margin,end.y-38*sc,9*sc,gold,order,end.x-begin.x-2*margin);
            }
            if(!view.spectating && view.sendBody>=0 && view.sendHelper>=0 && view.sendHelper<s.count &&
               Port_TagOption(TAG_OPT_REVIVE_PROGRESS_TEXT)) {
                snprintf(order,sizeof(order),Port_TagText("%s - send %s to revive"),
                    Port_TagText(TagControl_Name(Port_TagOption(TAG_OPT_REVIVE_SEND_BUTTON))),TagHud_Name(s.actors[view.sendHelper].chara));
                if(under) message(order,IM_COL32(110,255,210,255));
                else text(d,begin.x+margin,orderY,9*sc,IM_COL32(110,255,210,255),order,end.x-begin.x-2*margin);
            }
            if(view.orderNote>0) {
                const char *who=view.orderActor>=0 && view.orderActor<s.count?TagHud_Name(s.actors[view.orderActor].chara):"";
                snprintf(order,sizeof(order),Port_TagText(view.orderNote==1?"%s is coming to revive":
                    view.orderNote==2?"%s cannot revive right now":"No teammate can revive right now"),who);
                ImU32 color=view.orderNote==1?IM_COL32(110,255,210,255):IM_COL32(255,110,90,255);
                if(under) message(order,color);
                else text(d,begin.x+margin,orderY-14*sc,9*sc,color,order,end.x-begin.x-2*margin);
            }
        }
        if(messageCount) columnY=std::max(columnY,tagBottom+2*sc);   // below the tag meter and its refusal line
        for(int k=0;k<messageCount;k++) {
            const float columnWidth=end.x-columnX-margin;
            if(messages[k].text[0]) {text(d,columnX,columnY,8*sc,messages[k].color,messages[k].text,columnWidth);columnY+=19*sc;}
            if(messages[k].fill>=0) {
                bar(d,columnX,columnY,std::min(110*sc,columnWidth-3*sc),5*sc,messages[k].fill,IM_COL32(100,255,200,255),1);
                columnY+=12*sc;
            }
        }
        d->PopClipRect();
    }
}

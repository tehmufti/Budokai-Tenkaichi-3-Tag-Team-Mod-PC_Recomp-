#ifdef PORT
#include "common.h"
#include "battle/tag_session.h"
#include "menu/port_screen.h"
#include "menu/tag_setup.h"
#include "menu/tag_controllers.h"
#include "battle/tag_options.h"
#include "sys/pad.h"
#include "menu/menu_e.h"
/* one entry of Sprite_DrawList's list (include/sys/loading.h: flags 1 draw, 2 end) */
typedef struct LoadSprite {s32 flags,x0,y0,x1,y1,u0,v0,u1,v1,tex,r,g,b,a;} LoadSprite;

/* This is a page of the original animated main menu. The roster is spatial:
   left and right are teams, each card is one fighter. No scrolling slot IDs. */
static s32 focus,checkedThisSetup,editing,editOriginal,editDelta;
static s32 partsOpen,partCursor,pickOpen,pickCursor,pickCostume,pickCount,costumeStep,partFrames;
static s16 pickIds[260];
extern s32 TagChallenge_PoolFighter(s32, s32 *, s32 *);
extern void TagNet_MenuName(s32, s32, u32, s32);
extern s32 ChrTbl_WrapCostume(s32 chara, s32 *costume);
extern void Sprite_DrawList(void *, s32, s32, LoadSprite *);
static s32 tournament(void) {return TagSession_DraftMode()==TAG_MODE_TOURNAMENT;}
static s32 ffa(void) { return TagSession_DraftMode()==TAG_MODE_FREE_FOR_ALL; }
static s32 gauntlet(void) {return TagSession_DraftMode()==TAG_MODE_GAUNTLET;}
/* The gauntlet and the Royal Rumble have a third rule card (music; entrants). */
static s32 rumble(void) {return TagSession_Rumble();}
static s32 third(void) {return gauntlet() || rumble();}
static s32 controls_card(void) {return TagSession_Players()+(third()?3:2);}
static f32 rules_y(void) {return third()?270:275;}
static f32 controls_y(void) {return third()?330:310;}
static f32 buttons_y(void) {return third()?360:342;}
/* Team Battle with three to five teams: one column per team across the same
   panel, a fighters card on top (the card ids after the two buttons) and the
   team's players under it. With two teams none of this runs. */
enum { NOTICE_NONE, NOTICE_TEN, NOTICE_FULL, NOTICE_SEATS };
static s32 notice,noticeTeam;
static s32 squads(void) {return TagSession_Teams()>=3;}
static s32 size_card(s32 team) {return controls_card()+3+team;}
static s32 size_team(s32 id) {return squads() && id>=size_card(0) && id<size_card(TagSession_Teams())?id-size_card(0):-1;}
static s32 card_count(void) {return controls_card()+3+(squads()?TagSession_Teams():rumble()?1:0);}
static f32 column_w(void) {static const f32 w[]={146,108,85};return w[TagSession_Teams()-3];}
static f32 column_x(s32 team) {return 30+team*(452-column_w())/(TagSession_Teams()-1);}
/* The team colours of the match (port/src/gs/tag_hud.cpp): blue, red, green,
   gold, violet. light 0 is the colour itself; towards 1 it goes white,
   towards -1 black. */
u32 TagSetup_TeamColor(s32 team,f32 light,s32 alpha) {
    static const u8 rgb[5][3]={{75,195,255},{255,115,95},{88,224,120},{255,208,64},{192,128,255}};
    const u8 *c=rgb[(u32)team<5?team:0];
    s32 k,v[3];
    for(k=0;k<3;k++) v[k]=(s32)(light<0?c[k]*(1+light):c[k]+(255-c[k])*light);
    return Ps_Rgba(v[0],v[1],v[2],alpha);
}
/* Menu tests: the draft the page opens with (teams, fighters per team, the players' teams, 1..5). */
static void setup_trace(void) {
    extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
    s32 t,p,sizes=0,seats=0;
    for(t=0;t<5;t++) sizes=sizes*10+(squads()?TagSession_TeamSize(t):0);
    for(p=0;p<4;p++) seats=seats*10+(p<TagSession_Players()?TagSession_PlayerTeam(p)+1:0);
    Port_TagMenuTrace(43,TagSession_Teams(),sizes,TagSession_Players(),seats,TagSession_DraftMode());
}
void TagSetup_Reset(void) { Port_TagControllersCancel(); focus=!TagSession_Players()&&tournament()?1:0; checkedThisSetup=0; editing=0; notice=0; partsOpen=0; pickOpen=0; costumeStep=0; TagSetup_Release(); setup_trace(); }
static s32 visible(s32 id) {
    s32 players=TagSession_Players();
    if(id==players)return !tournament();
    if(id==players+1)return tournament();
    return 1;
}
static void card_center(s32 id,f32 *x,f32 *y) {
    s32 p,n=0,players=TagSession_Players(),team;
    if(id<players) {
        if(tournament()) {*x=256;*y=157+31*id;return;}
        team=TagSession_PlayerTeam(id);
        for(p=0;p<id;p++) if(TagSession_PlayerTeam(p)==team) n++;
        if(squads()) {*x=column_x(team)+column_w()/2;*y=179+25*n;return;}
        *x=139+234*team; *y=157+31*n;
    } else if(size_team(id)>=0) {*x=column_x(size_team(id))+column_w()/2;*y=154;}
    else if(id<=players+1) {*x=256;*y=rules_y()+14;}
    else if(third() && id==players+2) {*x=rumble()?139:256;*y=313;}
    else if(rumble() && id==controls_card()+3) {*x=373;*y=313;}
    else if(id==controls_card()) {*x=256;*y=controls_y()+13;}
    else {*x=id==controls_card()+1?318:86;*y=buttons_y()+17;}
}
static void navigate(u32 nav) {
    s32 i,best=focus,players=TagSession_Players();
    f32 x,y,bestScore=100000;
    card_center(focus,&x,&y);
    for(i=0;i<card_count();i++) {
        f32 nx,ny,along,across,score;
        if(i==focus || !visible(i) || (!players&&i==controls_card())) continue;
        card_center(i,&nx,&ny);
        if(nav&(PADG_LEFT|PADG_RIGHT)) {
            along=(nx-x)*((nav&PADG_RIGHT)?1:-1); across=__builtin_fabsf(ny-y);
            if(across>20) continue;
        } else {along=(ny-y)*((nav&PADG_DOWN)?1:-1);across=__builtin_fabsf(nx-x);}
        if(along<1) continue;
        /* A full-width rule sits below both columns. Prefer the next row
           over jumping past it to a lower button whose centre is closer. */
        score=(nav&(PADG_LEFT|PADG_RIGHT))?along+across*2:along*4+across;
        if(score<bestScore) {best=i;bestScore=score;}
    }
    focus=best;
}
static s32 controllers_ready(void) {
    return Port_TagControllersReady(TagSession_Players()) &&
        (checkedThisSetup || Port_TagOption(TAG_OPT_KEEP_CHECKINS));
}
static void plate(f32 x,f32 y,f32 w,f32 h,s32 selected,s32 red) {
    u32 edge=Ps_Rgba(69,30,92,128);
    u32 top=Ps_Rgba(red?225:165,red?177:223,red?220:246,118);
    u32 bottom=Ps_Rgba(red?166:83,red?101:166,red?186:213,118);
    if(selected) {
        edge=Ps_Rgba(255,214,57,128);
        top=Ps_Rgba(255,246,176,128); bottom=Ps_Rgba(247,183,70,128);
    }
    Ps_Quad(x+7,y,x+w,y,x,y+h,x+w-7,y+h,edge,edge,edge,edge);
    Ps_Quad(x+8,y+2,x+w-3,y+2,x+3,y+h-2,x+w-8,y+h-2,top,top,bottom,bottom);
}
static void team_plate(f32 x,f32 y,f32 w,f32 h,s32 selected,s32 team) {
    u32 edge=Ps_Rgba(69,30,92,128);
    u32 top=TagSetup_TeamColor(team,0.55f,118),bottom=TagSetup_TeamColor(team,-0.15f,118);
    if(selected) {
        edge=Ps_Rgba(255,214,57,128);
        top=Ps_Rgba(255,246,176,128); bottom=Ps_Rgba(247,183,70,128);
    }
    Ps_Quad(x+7,y,x+w,y,x,y+h,x+w-7,y+h,edge,edge,edge,edge);
    Ps_Quad(x+8,y+2,x+w-3,y+2,x+3,y+h-2,x+w-8,y+h-2,top,top,bottom,bottom);
}
/* A player's health handicap (Mod Settings > Combat > Health: Player n; L1 / R1 on the card): "x1.50". */
static s32 health_option(s32 player) {static const s32 o[4]={TAG_OPT_HEALTH_P1,TAG_OPT_HEALTH_P2,TAG_OPT_HEALTH_P3,TAG_OPT_HEALTH_P4};return o[player&3];}
static void health_tag(f32 x,f32 y,s32 player) {
    char text[16];
    s32 v=Port_TagOption(health_option(player));
    sprintf(text,"x%d.%02d",v/100,v%100);
    Ps_Align(0);
    Ps_TextEx(x,y,text,0.65f,60,v==100?Ps_Rgba(220,230,240,128):v>100?Ps_Rgba(160,255,190,128):Ps_Rgba(255,170,150,128),
        v==100?Ps_Rgba(150,160,175,128):v>100?Ps_Rgba(60,190,110,128):Ps_Rgba(220,90,70,128),Ps_Rgba(20,10,30,128));
}
/* The columns: heading in the team's colour, the fighters card, the players
   who chose the team (25 units apart: four of them end above the rules). */
static void draw_squads(void) {
    s32 t,p,n,teams=TagSession_Teams(),players=TagSession_Players();
    f32 w=column_w(),scale=teams==3?0.85f:teams==4?0.8f:0.72f;
    char text[64];
    Ps_Align(1);
    for(t=0;t<teams;t++) {
        f32 x=column_x(t),cx=x+w/2;
        s32 card=size_card(t),size=TagSession_TeamSize(t);
        sprintf(text,Port_TagText("TEAM %d"),t+1);
        Ps_TextExOuter(cx,118,text,teams==3?1.05f:teams==4?0.95f:0.85f,w-6,TagSetup_TeamColor(t,0.6f,128),
            TagSetup_TeamColor(t,0,128),Ps_Rgba(24,12,44,128),Ps_Rgba(0,0,0,128),0.8f);
        team_plate(x,143,w,22,focus==card,t);
        if(editing && focus==card) sprintf(text,"%s%d%s",size>1?"< ":"",size,size<5?" >":"");
        else if(size==1) Ps_Copy(text,"1 FIGHTER",sizeof(text));
        else sprintf(text,Port_TagText("%d FIGHTERS"),size);
        Ps_Text(cx,144,text,scale,w-22,focus==card?1:2);
        for(p=n=0;p<players;p++) if(TagSession_PlayerTeam(p)==t) {
            f32 y=168+25*n++;
            team_plate(x,y,w,22,focus==p,t);
            sprintf(text,editing && focus==p?"< P%d >":"P%d",p+1);
            if(Port_TagOption(health_option(p))!=100)
                sprintf(text+strlen(text)," x%d.%02d",Port_TagOption(health_option(p))/100,Port_TagOption(health_option(p))%100);
            Ps_Text(cx,y+1,text,scale,w-22,focus==p?1:2);
        }
        if(!n) Ps_Text(cx,169,"CPU",scale,w-16,2);
    }
}
static void draw_notice(void) {
    char text[128];
    if(notice==NOTICE_TEN) Ps_Copy(text,"10 fighters at most: lower another team first.",sizeof(text));
    else sprintf(text,Port_TagText(notice==NOTICE_FULL?"Team %d has no fighter left for another player.":
        "Team %d needs a fighter for each of its players."),noticeTeam+1);
    Ps_TextEx(256,382,text,0.65f,455,Ps_Rgba(255,236,200,128),Ps_Rgba(255,150,110,128),Ps_Rgba(80,16,8,128));
}
/* ---- Royal Rumble participants: a board of the entrants and a grid of fighter portraits, drawn with the select
   screen's own pictures. Its picture pack (archive gProgress->baseFile, section 2) is loaded while the board is open:
   grid cells 42, portrait chips 45, name bars 11, "1P" / "2P" / "COM" 22, arrows 23, costume digits 29, blue / red
   panels 30 / 31. The large portraits are files TS_FACE_FILE + character. ---- */
#define PICK_COLS 7 /* the select screen's seven columns */
#define PICK_ROWS 6
#define PICK_PAGE (PICK_COLS*PICK_ROWS)
#define PICK_SELECT -1 /* entrant values below 0: picked in the select screen, random */
#define PICK_RANDOM -2
#define SQ(h) ((h)*0.857f) /* the width of a square h units high (the page's units are 7:6) */
static void *selArt,*faceData;
static u8 *chipPack;
static MTexRes *artBars,*artBadges,*artArrows,*artDigits,*artPanel[2],*facePic;
static u8 chipReady[256];
static s32 faceId=-1;
typedef struct PartGrid {s32 cols;f32 x0,y0,px,py,w,h,chipH;} PartGrid;

static MTexRes *art_section(s32 n) {MTexRes *r=(MTexRes *)MPACK_AT(selArt,n);Res_RelocateOffsets(&r,r,r);return r;}
static void art_load(void) {
    void *arc;
    s32 i,count;
    if(selArt) return;
    arc=File_LoadSync(gProgress->baseFile,NULL,0);
    if(!arc) return;
    selArt=Sprite_Unpack(MPACK_AT(arc,2),NULL,NULL);
    Heap_Free(arc);
    if(!selArt) return;
    artBars=art_section(11); artBadges=art_section(22); artArrows=art_section(23); artDigits=art_section(29);
    artPanel[0]=art_section(30); artPanel[1]=art_section(31);
    chipPack=MPACK_AT(selArt,45); count=*(s32 *)chipPack;
    for(i=0;i<256;i++) {
        chipReady[i]=0;
        if(i<count && (PortGame_IsCharacter(i) || (i>=TS_RANDOM && i<=TS_EMPTY))) {
            MTexRes *r=(MTexRes *)MPACK_AT(chipPack,i+1);
            Res_RelocateOffsets(&r,r,r); chipReady[i]=1;
        }
    }
}
static void face_load(s32 id) {
    void *file;
    if(id==faceId) return;
    sceGsSyncPath(0,0);
    if(faceData) Heap_Free(faceData);
    faceData=NULL; facePic=NULL; faceId=id;
    if(!PortGame_IsCharacter(id) || !(file=File_LoadSync(TS_FACE_FILE+id,NULL,0))) return;
    faceData=Sprite_Unpack(file,NULL,NULL);
    Heap_Free(file);
    if(faceData) {facePic=(MTexRes *)faceData; Res_RelocateOffsets(&facePic,facePic,facePic);}
}
void TagSetup_Release(void) {
    if(!selArt && !faceData) return;
    sceGsSyncPath(0,0);
    if(faceData) Heap_Free(faceData);
    if(selArt) Heap_Free(selArt);
    selArt=faceData=NULL; chipPack=NULL; facePic=NULL; faceId=-1;
    artBars=artBadges=artArrows=artDigits=artPanel[0]=artPanel[1]=NULL;
}
static s32 tex_size(MTexRes *r,s32 tex,s32 shift) {u64 t=*(u64 *)(r->tex+tex*0x40+0x30);return 1<<((t>>shift)&15);}
static s32 rx(f32 x) {return (s32)(Ps_X(x)+0.5f);}
static s32 ry(f32 y) {return (s32)(Ps_Y(y)+0.5f);}
/* One picture of a pack over a box of the page; shade 128 = as it is. Equal boxes get equal sizes on the screen. */
static void art(MTexRes *res,s32 tex,f32 x,f32 y,f32 w,f32 h,s32 u0,s32 v0,s32 u1,s32 v1,s32 shade,s32 alpha) {
    LoadSprite list[2]={{0}};
    if(!res || w<=0 || h<=0 || alpha<=0) return;
    list[0].flags=1; list[0].tex=tex;
    list[0].x0=rx(x); list[0].x1=list[0].x0+(s32)(Ps_X(x+w)-Ps_X(x)+0.5f);
    list[0].y0=ry(y); list[0].y1=list[0].y0+(s32)(Ps_Y(y+h)-Ps_Y(y)+0.5f);
    list[0].u0=u0; list[0].v0=v0; list[0].u1=u1; list[0].v1=v1;
    list[0].r=list[0].g=list[0].b=shade; list[0].a=alpha;
    list[1].flags=2;
    Sprite_DrawList(res,0,0,list);
}
/* A select screen name bar (blue, red, grey-blue) with both ends closed: the game's bars are open on one side
   (they come out of the screen edge), so the closed half is drawn twice, the second time mirrored. */
static void name_bar(s32 kind,f32 x,f32 y,f32 w,f32 h) {
    static const s32 cap[3]={250,6,243};
    LoadSprite list[3]={{0}};
    s32 c=cap[kind],m=kind==1?c+122:c-122,i;
    if(!artBars) return;
    for(i=0;i<2;i++) {
        list[i].flags=1; list[i].tex=kind; list[i].y0=ry(y); list[i].y1=list[i].y0+(s32)(Ps_Y(y+h)-Ps_Y(y)+0.5f);
        list[i].u0=i?m:c; list[i].u1=i?c:m; list[i].v1=32;
        list[i].r=list[i].g=list[i].b=128; list[i].a=128;
    }
    list[0].x0=rx(x); list[0].x1=list[1].x0=rx(x+w/2); list[1].x1=rx(x+w);
    list[2].flags=2;
    Sprite_DrawList(artBars,0,0,list);
}
/* The select screen's panel (225 x 175 texels of its second picture): corners kept, edges and middle stretched. */
static void art_panel(s32 red,f32 x,f32 y,f32 w,f32 h) {
    static const s32 tu[4]={0,30,195,225},tv[4]={0,30,145,175};
    f32 px[4],py[4];
    LoadSprite list[10]={{0}};
    s32 i,j,n=0;
    MTexRes *res=artPanel[red!=0];
    if(!res) return;
    px[0]=x; px[1]=x+SQ(16); px[2]=x+w-SQ(16); px[3]=x+w;
    py[0]=y; py[1]=y+16; py[2]=y+h-16; py[3]=y+h;
    for(j=0;j<3;j++) for(i=0;i<3;i++) {
        LoadSprite *s=&list[n++];
        s->flags=1; s->tex=1;
        s->x0=rx(px[i]); s->x1=rx(px[i+1]); s->y0=ry(py[j]); s->y1=ry(py[j+1]);
        s->u0=tu[i]; s->u1=tu[i+1]; s->v0=tv[j]; s->v1=tv[j+1];
        s->r=s->g=s->b=PortGame_IsBT4()?84:128; s->a=128; /* the other game's panel is pale: darkened for the letters */
    }
    list[n].flags=2;
    Sprite_DrawList(res,0,0,list);
}
static void chip(s32 id,f32 x,f32 y,f32 h,s32 shade) {
    if((u32)id>=256 || !chipReady[id]) return;
    art((MTexRes *)MPACK_AT(chipPack,id+1),0,x,y,SQ(h),h,0,0,64,64,shade,128);
}
/* "1P" / "2P" for players 0 / 1 and "COM" for -1 (the select screen's labels), centred on cx, cy. The other players,
   and the other game (whose pack has no labels), get the words in the menu font. */
static void badge(s32 player,f32 cx,f32 cy,f32 h) {
    char text[8];
    if(artBadges && !PortGame_IsBT4() && player<2) {
        s32 q=player<0?2:player;
        art(artBadges,0,cx-SQ(h),cy-h/2,SQ(h)*2,h,(q&1)*64,(q>>1)*32,(q&1)*64+64,(q>>1)*32+32,128,128);
        return;
    }
    if(player<0) Ps_Copy(text,"CPU",sizeof(text));
    else sprintf(text,"%dP",player+1);
    Ps_Align(1); Ps_Text(cx,Ps_TextTop(cy,h/24.0f),text,h/24.0f,SQ(h)*2,player<0?2:3);
}
/* Costume digit `costume` (0-based) of the select screen: lit (the chosen one) or not. */
static void costume_digit(s32 costume,s32 lit,f32 x,f32 y,f32 h) {
    s32 u0=(costume&1)*64+8,v0=(costume>>1)*32;
    f32 w=SQ(h)*1.5f;
    if(lit>1) { /* the chosen one of a row: a gold glow under it */
        Ps_Rect(x+w*0.12f,y+h*0.05f,x+w*0.88f,y+h*0.95f,Ps_Rgba(255,210,80,20),Ps_Rgba(255,150,40,64));
        Ps_Rect(x+w*0.12f,y+h*0.95f,x+w*0.88f,y+h*0.95f+2,Ps_Rgba(255,214,57,128),Ps_Rgba(255,214,57,128));
    }
    art(artDigits,lit?1:0,x,y,w,h,u0,v0,u0+48,v0+32,128,lit?128:80);
}
/* arrow: 0 left, 1 right, 2 up, 3 down */
static void arrow(s32 which,f32 x,f32 y,f32 h,s32 alpha) {
    art(artArrows,1,x,y,SQ(h),h,(which&1)*32,(which>>1)*32,(which&1)*32+32,(which>>1)*32+32,128,alpha);
}
static void frame(f32 x,f32 y,f32 w,f32 h,f32 b,u32 edge,u32 top,u32 bottom) {
    f32 bx=SQ(b);
    Ps_Rect(x,y,x+w,y+b,edge,edge); Ps_Rect(x,y+h-b,x+w,y+h,edge,edge);
    Ps_Rect(x,y+b,x+bx,y+h-b,edge,edge); Ps_Rect(x+w-bx,y+b,x+w,y+h-b,edge,edge);
    Ps_Rect(x+bx,y+b,x+w-bx,y+h-b,top,bottom);
}
/* the cursor's glow round a box, beating slowly */
static void glow(f32 x,f32 y,f32 w,f32 h) {
    s32 a=40+(s32)(28*__builtin_sinf(partFrames*0.12f));
    u32 c=Ps_Rgba(255,200,60,a),o=Ps_Rgba(255,200,60,0);
    Ps_Quad(x-SQ(5),y-5,x+w+SQ(5),y-5,x,y,x+w,y,o,o,c,c);
    Ps_Quad(x,y+h,x+w,y+h,x-SQ(5),y+h+5,x+w+SQ(5),y+h+5,c,c,o,o);
    Ps_Quad(x-SQ(5),y-5,x,y,x-SQ(5),y+h+5,x,y+h,o,c,o,c);
    Ps_Quad(x+w,y,x+w+SQ(5),y-5,x+w,y+h,x+w+SQ(5),y+h+5,c,o,c,o);
}
/* "Pick in Select": a dark tile with the player's label */
static void select_tile(s32 player,f32 x,f32 y,f32 w,f32 h) {
    f32 s=h<40?0.42f:0.55f;
    Ps_Rect(x,y,x+w,y+h,Ps_Rgba(30,40,92,128),Ps_Rgba(12,14,40,128));
    badge(player,x+w/2,y+h*0.36f,h*0.36f);
    Ps_Align(1); Ps_Text(x+w/2,Ps_TextTop(y+h*0.76f,s),"SELECT",s,w-2,1);
}
static s32 costume_count(s32 id) {
    s32 n=id>=0?ChrTbl_WrapCostume(id,NULL):1;
    return n<1?1:n>4?4:n; /* an entrant keeps costumes 0..3 */
}
static s32 fixed_used_elsewhere(s32 chara, s32 skipSlot) {
    s32 j, total = TagSession_RumbleEntrants();
    for(j=0;j<total;j++) if(j!=skipSlot && TagSession_RumbleChara(j)==chara) return j+1;
    return 0;
}
/* The picker's fighters in the select screen's grid order (each cell, then its forms), every one of the "Every
   Fighter" pool once; "Pick in Select" (players) and "Random" first. */
static void open_fighter_picker(void) {
    u8 pool[256],seen[256];
    s32 k=0,ch=0,co=0,cur=TagSession_RumbleChara(partCursor),i,f;
    for(i=0;i<256;i++) pool[i]=seen[i]=0;
    pickCount=0;
    if(partCursor<TagSession_Players()) pickIds[pickCount++]=PICK_SELECT;
    pickIds[pickCount++]=PICK_RANDOM;
    while(TagChallenge_PoolFighter(k++, &ch, &co)) if((u32)ch<256) pool[ch]=1;
    if(selArt) {
        u8 *sec=MPACK_AT(selArt,42);
        s32 count=*(s32 *)sec;
        TsCell *cells=(TsCell *)(sec+0x10);
        for(i=0;i<count;i++) for(f=-1;f<cells[i].formCount && f<7;f++) {
            s32 id=f<0?cells[i].id:cells[i].form[f];
            if((u32)id<256 && pool[id] && !seen[id] && pickCount<260) {seen[id]=1;pickIds[pickCount++]=(s16)id;}
        }
    }
    for(i=0;i<256 && pickCount<260;i++) if(pool[i] && !seen[i]) pickIds[pickCount++]=(s16)i;
    pickCostume=cur>=0?TagSession_RumbleCostume(partCursor):0;
    pickCursor=0;
    for(i=0;i<pickCount;i++) if(pickIds[i]==cur) { pickCursor=i; break; }
    costumeStep=0;
    pickOpen=1;
}
/* A cursor over `count` cells in rows of `cols`: Left / Right step through all of them, Up / Down keep the column. */
static s32 grid_move(s32 cur,s32 count,s32 cols,u32 nav) {
    s32 rows=(count+cols-1)/cols,col,row;
    if(count<=1) return 0;
    if(nav&PADG_LEFT) cur=(cur+count-1)%count;
    else if(nav&PADG_RIGHT) cur=(cur+1)%count;
    col=cur%cols; row=cur/cols;
    if(nav&PADG_UP) {
        row=row?row-1:rows-1;
        if(row*cols+col>=count) row--;
        cur=row*cols+col;
    } else if(nav&PADG_DOWN) {
        row++;
        if(row>=rows) cur=col;
        else cur=row*cols+col<count?row*cols+col:count-1;
    }
    return cur;
}
/* Board: up to 30 entrants on one screen, bigger portraits for fewer of them. */
static void board_grid(PartGrid *g) {
    s32 total=TagSession_RumbleEntrants(),rows;
    g->cols=total<=12?4:total<=20?5:6;
    rows=(total+g->cols-1)/g->cols;
    g->px=308.0f/g->cols; g->w=g->px-4;
    g->chipH=300.0f/rows-28;
    if(g->chipH>(g->w-8)/0.857f) g->chipH=(g->w-8)/0.857f;
    if(g->chipH>64) g->chipH=64;
    g->h=g->chipH+22; g->py=g->h+6;
    g->x0=184; g->y0=68+(300-rows*g->py)/2;
}
static s32 slot_team(s32 slot) {return slot<TagSession_Players() && !ffa()?TagSession_PlayerTeam(slot):-1;}
static void board_cell(PartGrid *g,s32 idx) {
    s32 players=TagSession_Players(),ch=TagSession_RumbleChara(idx),sel=idx==partCursor,human=idx<players;
    s32 team=slot_team(idx);
    f32 x=g->x0+(idx%g->cols)*g->px,y=g->y0+(idx/g->cols)*g->py,cw=SQ(g->chipH),cx=x+g->w/2;
    u32 top=Ps_Rgba(58,44,100,112),bottom=Ps_Rgba(26,18,52,112),edge=Ps_Rgba(104,84,156,128);
    char text[16];
    if(team>=0) {top=TagSetup_TeamColor(team,-0.35f,116); bottom=TagSetup_TeamColor(team,-0.78f,116); edge=TagSetup_TeamColor(team,0.2f,128);}
    else if(human) {top=Ps_Rgba(78,80,170,116); bottom=Ps_Rgba(30,28,82,116); edge=Ps_Rgba(150,170,255,128);}
    if(sel) {glow(x,y,g->w,g->h); edge=Ps_Rgba(255,214,57,128);}
    frame(x,y,g->w,g->h,sel?2.5f:1.2f,edge,top,bottom);
    if(team>=0) Ps_Rect(x+SQ(2.5f),y+g->h-17,x+g->w-SQ(2.5f),y+g->h-2.5f,TagSetup_TeamColor(team,0,120),TagSetup_TeamColor(team,-0.55f,120));
    if(ch>=0) chip(ch,cx-cw/2,y+4,g->chipH,128);
    else if(human && ch==PICK_SELECT) select_tile(idx,cx-cw/2,y+4,cw,g->chipH);
    else chip(TS_RANDOM,cx-cw/2,y+4,g->chipH,128);
    if(ch>=0 && costume_count(ch)>1) costume_digit(TagSession_RumbleCostume(idx),1,cx+cw/2-SQ(g->chipH*0.3f)*1.2f,y+4+g->chipH*0.72f,g->chipH*0.3f);
    sprintf(text,"%02d",idx+1);
    Ps_Align(0); Ps_Text(x+SQ(4),Ps_TextTop(y+g->h-9,0.55f),text,0.55f,g->w/2,sel?1:2);
    badge(human?idx:-1,x+g->w-SQ(4)-SQ(11),y+g->h-9,11);
}
/* The left panel: whose slot, the big portrait, the name, the costumes. id: a fighter, PICK_SELECT or PICK_RANDOM. */
static void detail(s32 slot,s32 id,s32 costume,s32 choosing,s32 usedBy) {
    s32 human=slot<TagSession_Players(),team=slot_team(slot),i,n;
    f32 x=22,w=154,cx=x+w/2,dw;
    char text[96];
    art_panel(team==1,x,66,w,314);
    sprintf(text,"#%02d",slot+1);
    Ps_Align(0); Ps_Text(x+SQ(12),Ps_TextTop(84,0.8f),text,0.8f,60,2);
    badge(human?slot:-1,x+w-SQ(12)-SQ(14),84,14);
    if(team>=0) {sprintf(text,Port_TagText("TEAM %d"),team+1); Ps_Align(1); Ps_Text(cx,Ps_TextTop(84,0.55f),text,0.55f,60,3);}
    if(id>=0) {
        face_load(id);
        if(facePic) {
            s32 tw=tex_size(facePic,0,26),th=tex_size(facePic,0,30),v1=(s32)(204.0f*tw/(138/0.857f));
            art(facePic,0,x+8,96,138,204,0,0,tw,v1<th?v1:th,usedBy?56:128,128);
        } else chip(id,cx-SQ(96)/2,150,96,128);
        TagNet_MenuName(0,id,(u32)text,sizeof(text));
    } else if(id==PICK_RANDOM) {
        chip(TS_RANDOM,cx-SQ(104)/2,140,104,128);
        Ps_Copy(text,Port_TagText("Random"),sizeof(text));
    } else {
        select_tile(slot,cx-SQ(110)/2,140,SQ(110),110);
        Ps_Copy(text,Port_TagText("Pick in Select"),sizeof(text));
    }
    name_bar(team==0?0:team==1?1:2,x+6,302,w-12,22);
    Ps_Align(1); Ps_Text(cx,Ps_TextTop(313,0.72f),text,0.72f,w-20,0);
    if(usedBy) {
        sprintf(text,Port_TagText("Already entrant #%02d"),usedBy);
        Ps_Text(cx,Ps_TextTop(344,0.6f),text,0.6f,w-12,4);
        return;
    }
    if(id<0) return;
    n=costume_count(id);
    Ps_Text(cx,Ps_TextTop(334,0.55f),"Costume",0.55f,w-12,choosing?1:2);
    dw=SQ(24)*1.5f;
    for(i=0;i<n;i++) costume_digit(i,i==costume?2:0,cx-dw*n/2+dw*i,344,24);
    if(choosing && n>1) {
        arrow(0,cx-dw*n/2-SQ(20)-2,346,20,128);
        arrow(1,cx+dw*n/2+2,346,20,128);
    }
}
static void draw_participants(void) {
    s32 total=TagSession_RumbleEntrants(), i;
    char text[64];
    partFrames++;
    Ps_Rect(16,58,496,404,Ps_Rgba(25,18,53,98),Ps_Rgba(32,17,55,112));
    if(pickOpen) {
        s32 page=pickCursor/PICK_PAGE,pages=(pickCount+PICK_PAGE-1)/PICK_PAGE,id=pickIds[pickCursor];
        s32 used=id>=0?fixed_used_elsewhere(id,partCursor):0;
        sprintf(text, Port_TagText("PARTICIPANT #%02d"), partCursor+1);
        Ps_Heading(256,8,text,1.6f,470,128);
        for(i=0;i<PICK_PAGE && page*PICK_PAGE+i<pickCount;i++) {
            s32 k=page*PICK_PAGE+i,cid=pickIds[k],sel=k==pickCursor,taken=cid>=0?fixed_used_elsewhere(cid,partCursor):0;
            f32 x=184+(i%PICK_COLS)*44,y=68+(i/PICK_COLS)*48;
            u32 edge=sel?Ps_Rgba(255,214,57,128):cid==TagSession_RumbleChara(partCursor)?Ps_Rgba(120,230,255,128):Ps_Rgba(96,76,148,128);
            if(sel && !costumeStep) glow(x,y,41,45);
            frame(x,y,41,45,sel?2.2f:1,edge,Ps_Rgba(52,40,96,112),Ps_Rgba(22,16,46,112));
            if(cid>=0) chip(cid,x+(41-SQ(41))/2,y+2,41,taken?44:128);
            else if(cid==PICK_RANDOM) chip(TS_RANDOM,x+(41-SQ(41))/2,y+2,41,128);
            else select_tile(partCursor,x+3,y+3,35,39);
            if(taken) {
                sprintf(text,"#%02d",taken);
                Ps_Align(1); Ps_Text(x+20.5f,Ps_TextTop(y+23,0.5f),text,0.5f,38,4);
            }
        }
        if(costumeStep) Ps_Rect(180,64,494,362,Ps_Rgba(8,6,20,70),Ps_Rgba(8,6,20,70));
        if(pages>1) { /* the page under the grid's middle, the arrows lit where there is one more */
            arrow(0,338-28-SQ(16),364,16,page?128:48);
            arrow(1,338+28,364,16,page<pages-1?128:48);
            sprintf(text,"%d / %d",page+1,pages);
            Ps_Align(1); Ps_Text(338,Ps_TextTop(372,0.6f),text,0.6f,50,2);
            Ps_Align(2); Ps_Text(338-31-SQ(16),Ps_TextTop(372,0.55f),"L1",0.55f,30,2);
            Ps_Align(0); Ps_Text(338+31+SQ(16),Ps_TextTop(372,0.55f),"R1",0.55f,30,2);
        }
        detail(partCursor,id,costumeStep||id==TagSession_RumbleChara(partCursor)?pickCostume:0,costumeStep,used);
        Ps_Align(1);
        Ps_Text(256,386,costumeStep?"Left / Right choose the costume. Cross sets the entrant.":
            "L1 / R1 change the page. Dimmed fighters are already entrants.",0.6f,465,2);
        Ps_PromptsClear();
        if(costumeStep) {Ps_Prompt(3,"Costume"); Ps_Prompt(0,"Confirm");}
        else Ps_Prompt(0,"Select");
        Ps_Prompt(2,"Back"); Ps_PromptsDraw();
        return;
    }
    {
        PartGrid g;
        s32 ch=TagSession_RumbleChara(partCursor);
        sprintf(text, Port_TagText("PARTICIPANTS (%d/%d)"), partCursor+1, total);
        Ps_Heading(256,8,text,1.6f,470,128);
        board_grid(&g);
        for(i=0;i<total;i++) board_cell(&g,i);
        detail(partCursor,ch>=0?ch:partCursor<TagSession_Players()?ch:PICK_RANDOM,TagSession_RumbleCostume(partCursor),0,0);
    }
    Ps_Align(1);
    if(partCursor<TagSession_Players() && TagSession_RumbleChara(partCursor)<0)
        Ps_Text(256,386,"Cross chooses the fighter. L1 / R1 switch Pick in Select / Random. Square resets all.",0.6f,465,2);
    else Ps_Text(256,386,"Cross chooses the fighter. L1 / R1 change the costume. Square resets all.",0.6f,465,2);
    Ps_PromptsClear(); Ps_Prompt(0,"Select"); Ps_Prompt(1,"Reset"); Ps_Prompt(2,"Back"); Ps_PromptsDraw();
}
void TagSetup_Draw(void) {
    s32 p,t,n[4]={0,0,0,0},players=TagSession_Players();
    f32 x,y;
    char text[96],heading[64];
    Ps_PageSet(); Ps_SetShift(0); Ps_Align(1);
    if(partsOpen) { draw_participants(); return; }
    if(Port_TagControllersActive()) {
        Ps_Heading(256,25,"CONTROLLER SETUP",1.55f,460,128);
        Ps_Text(256,80,"Press START in player order, using your own controller.",0.8f,470,2);
        Ps_Text(256,102,"SELECT leaves a seat. A controller can join only once.",0.7f,470,2);
        for(p=0;p<TagSession_Players();p++) {
            char device[72];
            Port_TagControllersName(p,(u32)device,sizeof(device));
            plate(30,139+p*42,452,37,0,p&1);
            sprintf(text,"P%d",p+1);
            Ps_Align(0); Ps_Text(44,143+p*42,text,1.0f,45,2);
            Ps_Text(101,148+p*42,device,0.75f,365,2);
        }
        Ps_Align(1);
        Ps_Text(256,333,Port_TagControllersReady(TagSession_Players())?
            "Everyone is ready. Player 1: press Cross to confirm.":
            "Waiting for each player to join...",0.8f,470,2);
        Ps_Text(256,362,"Keyboard players use their START binding. Edit bindings with F1.",0.65f,475,2);
        Ps_Text(256,388,"Triangle - cancel and keep the previous assignments",0.7f,470,2);
        Ps_PromptsClear(); return;
    }
    Ps_Heading(174,8,ffa()?"BATTLE LINEUP":"TEAM SETUP",2.1f,300,128);
    Ps_Copy(heading,"TEAM BATTLE",sizeof(heading));
    if(ffa()) Ps_Copy(heading,"FREE FOR ALL",sizeof(heading));
    else if(TagSession_DraftMode()==TAG_MODE_TRAINING) Ps_Copy(heading,"MODDED TRAINING",sizeof(heading));
    else if(TagSession_DraftMode()==TAG_MODE_GAUNTLET) Ps_Copy(heading,"FIGHTER GAUNTLET",sizeof(heading));
    else if(TagSession_DraftMode()==TAG_MODE_TOURNAMENT) Ps_Copy(heading,"TAG TEAM TOURNAMENT",sizeof(heading));
    if(rumble()) Ps_Copy(heading,"ROYAL RUMBLE",sizeof(heading));
    Ps_Heading(391,14,heading,0.8f,224,128);
    Ps_Rect(16,72,496,third()?414:401,Ps_Rgba(25,18,53,98),Ps_Rgba(32,17,55,112));
    Ps_Text(112,76,"PLAYERS",0.7f,100,2);
    Ps_Text(183,76,">",0.7f,18,2);
    Ps_Text(256,76,ffa()?"LINEUP":"TEAMS",0.7f,100,1);
    Ps_Text(329,76,">",0.7f,18,2);
    Ps_Text(400,76,"FIGHTERS",0.7f,100,2);
    Ps_Text(256,101,squads()?"Fighters per team: up to 10 in total. Players take the first fighters of their team.":
        rumble()?"Pick the starting fighters next; the other entrants arrive one after another during the fight.":
        "Choose your fighters on the next screen. End each team when ready.",0.65f,460,2);
    if(squads()) draw_squads();
    else if(tournament()) Ps_Text(256,119,"ENTER UP TO FOUR TEAMS - other entrants are CPU teams",0.75f,452,2);
    else if(TagSession_DraftMode()==TAG_MODE_GAUNTLET) Ps_Heading(139,119,"YOUR TEAM",1.05f,195,128);
    else if(!ffa()) {
        Ps_Heading(139,119,"TEAM 1",1.05f,195,128);
        Ps_Heading(373,119,"TEAM 2",1.05f,195,128);
    } else Ps_Text(256,119,"EVERY FIGHTER FOR THEMSELVES",0.85f,440,2);
    for(p=0;!squads() && p<TagSession_Players();p++) {
        t=TagSession_PlayerTeam(p); x=tournament()?96:30+t*234; y=143+(tournament()?p:n[t])*31;n[t]++;
        plate(x,y,tournament()?320:218,28,focus==p,t);
        if(tournament())sprintf(text,Port_TagText("Player %d  -  Team %d"),p+1,t+1);else sprintf(text,Port_TagText("Player %d"),p+1);
        Ps_Align(0); Ps_Text(x+14,y+2,text,0.9f,tournament()?230:132,focus==p?1:2);
        health_tag(x+(tournament()?250:150),y+4,p);
        if(focus==p && editing && !ffa()) Ps_Text(x+196,y+2,t?"<":">",0.9f,16,1);
    }
    Ps_Align(1);
    for(t=0;t<2;t++) if(n[t]==0 && !squads() && !ffa() && !tournament() && TagSession_DraftMode()!=TAG_MODE_GAUNTLET) Ps_Text(139+t*234,160,"CPU team",0.85f,205,2);
    if(!players) Ps_Text(256,211,"CPU ONLY - choose every fighter, then watch the battle.",0.8f,440,2);
    for(t=0;t<2;t++) {
        if(!visible(players+t))continue;
        x=30;
        plate(x,rules_y(),452,29,focus==players+t,0);
        sprintf(text,"%s%s: %s%s",editing&&focus==players+t?"< ":"",
            Port_TagText(t?"Opponent CPU difficulty":gauntlet()?"Heal per Wave":rumble()?"Rules":"Duel Time"),Port_TagText(TagSession_RuleLabel(t)),editing&&focus==players+t?" >":"");
        Ps_Text(256,rules_y()+3,text,0.8f,430,focus==players+t?1:2);
    }
    if(third()) {
        if(rumble()) {
            s32 fixed=0, total=TagSession_RumbleEntrants(), k;
            for(k=0;k<total;k++) if(TagSession_RumbleChara(k)!=-1) fixed++;
            plate(30,300,218,27,focus==players+2,0);
            sprintf(text,Port_TagText("%sEntrants: %s%s"),editing&&focus==players+2?"< ":"",
                TagSession_RuleLabel(2),editing&&focus==players+2?" >":"");
            Ps_Text(139,301,text,0.72f,204,focus==players+2?1:2);
            plate(264,300,218,27,focus==controls_card()+3,0);
            if(fixed) sprintf(text,Port_TagText("Participants: %d set"),fixed);
            else Ps_Copy(text,Port_TagText("Participants: Default"),sizeof(text));
            Ps_Text(373,301,text,0.72f,204,focus==controls_card()+3?1:2);
        } else {
            plate(30,300,452,27,focus==players+2,0);
            sprintf(text,"%sMusic: %s%s",editing&&focus==players+2?"< ":"",
                TagSession_RuleLabel(2),editing&&focus==players+2?" >":"");
            Ps_Text(256,301,text,0.75f,430,focus==players+2?1:2);
        }
    }
    if(players) {
        plate(30,controls_y(),452,27,focus==controls_card(),0);
        Ps_Text(256,controls_y()+1,controllers_ready()?"Controller Setup - assignments ready":"Controller Setup - assign players",0.8f,430,2);
    } else Ps_Text(256,controls_y()+2,"L3 changes who you follow. Start opens the pause menu.",0.7f,440,2);
    plate(30,buttons_y(),114,third()?31:35,focus==controls_card()+2,0);
    plate(154,buttons_y(),328,third()?31:35,focus==controls_card()+1,0);
    Ps_Text(86,buttons_y()+4,"Back",0.95f,100,2);
    Ps_Text(318,buttons_y()+4,"Choose Fighters",1.05f,290,focus==controls_card()+1?1:2);
    if(notice) draw_notice();
    else Ps_Text(256,third()?396:382,editing?"Left / Right changes the value. Cross saves. Triangle cancels.":
        focus<players?"L1 / R1 change this player's health. Cross selects. Start continues.":
        "Directions move between cards. Cross selects. Start continues.",0.65f,455,2);
    Ps_Align(0); Ps_PromptsClear();
    Ps_Prompt(0,editing?"Confirm":"Select"); Ps_Prompt(7,"Continue"); Ps_Prompt(2,editing?"Cancel":"Back"); Ps_PromptsDraw(); Ps_Align(1);
}
/* Left / Right on a card of the columns. A player goes to the next team that
   way which still has a fighter without a player; a fighters card changes its
   team's size. What cannot be done gets the reject sound and a line in the
   hint row. */
static void squad_change(s32 direction) {
    s32 teams=TagSession_Teams(),team=size_team(focus),k,p;
    notice=0;
    if(team>=0) {
        s32 size=TagSession_TeamSize(team)+direction;
        if(TagSession_ChangeTeamSize(team,direction)) {Snd_PlaySe(1,0);return;}
        /* inside one to five: ten in the match, or a player would lose the fighter */
        if(size>=1 && size<=5) {notice=direction>0?NOTICE_TEN:NOTICE_SEATS;noticeTeam=team;}
        Snd_PlaySe(1,7);return;
    }
    for(k=1;k<teams;k++) {
        s32 next=(TagSession_PlayerTeam(focus)+direction*k+teams*4)%teams,taken=0;
        for(p=0;p<TagSession_Players();p++) if(p!=focus && TagSession_PlayerTeam(p)==next) taken++;
        if(taken<TagSession_TeamSize(next)) {TagSession_SetPlayerTeam(focus,next);Snd_PlaySe(1,0);return;}
    }
    notice=NOTICE_FULL;noticeTeam=(TagSession_PlayerTeam(focus)+direction+teams)%teams;
    Snd_PlaySe(1,7);
}
s32 TagSetup_Input(void) {
    extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
    s32 old=focus,players=TagSession_Players();
    u32 pressed=gPad[0].gamePressed,nav=gPad[0].gameRepeat,raw=gPad[0].repeat;
    if(Port_TagControllersActive()) {
        Port_TagControllersPoll();
        if(pressed&PADG_TRIANGLE) {Port_TagControllersCancel(); Snd_PlaySe(1,2);}
        else if((pressed&PADG_CROSS) && Port_TagControllersCommit()) {
            checkedThisSetup=1; Snd_PlaySe(1,1); focus=controls_card()+1;
        }
        return 0;
    }
    if(raw&PAD_LSTICK_LEFT) nav|=PADG_LEFT;
    if(raw&PAD_LSTICK_RIGHT) nav|=PADG_RIGHT;
    if(raw&PAD_LSTICK_UP) nav|=PADG_UP;
    if(raw&PAD_LSTICK_DOWN) nav|=PADG_DOWN;
    if(partsOpen) {
        s32 total=TagSession_RumbleEntrants();
        if(partCursor>=total) partCursor=total-1;
        /* menu tests: 1 board / 2 fighters / 3 costume, the entrant, its fighter, costume, the picker's cell */
        Port_TagMenuTrace(75,pickOpen?(costumeStep?3:2):1,partCursor,pickOpen?pickIds[pickCursor]:TagSession_RumbleChara(partCursor),
            pickOpen?pickCostume:TagSession_RumbleCostume(partCursor),pickOpen?pickCursor:total);
        if(pickOpen && costumeStep) {
            s32 id=pickIds[pickCursor],n=costume_count(id);
            if(pressed&PADG_TRIANGLE) { costumeStep=0; Snd_PlaySe(1,2); return 0; }
            if((nav&(PADG_LEFT|PADG_RIGHT|PADG_UP|PADG_DOWN)) || (gPad[0].pressed&(PAD_L1|PAD_R1))) {
                s32 d=(nav&(PADG_RIGHT|PADG_DOWN)) || (gPad[0].pressed&PAD_R1)?1:-1;
                pickCostume=(pickCostume+d+n)%n; Snd_PlaySe(1,0);
            }
            if(pressed&PADG_CROSS) {
                TagSession_SetRumbleEntrant(partCursor,id,pickCostume);
                costumeStep=0; pickOpen=0; Snd_PlaySe(1,1);
            }
            return 0;
        }
        if(pickOpen) {
            s32 was=pickCursor,id;
            if(pressed&PADG_TRIANGLE) { pickOpen=0; Snd_PlaySe(1,2); return 0; }
            if(pickCount<=0) return 0;
            if(nav&(PADG_UP|PADG_DOWN|PADG_LEFT|PADG_RIGHT)) pickCursor=grid_move(pickCursor,pickCount,PICK_COLS,nav);
            if(gPad[0].pressed&(PAD_L1|PAD_R1)) {
                s32 pages=(pickCount+PICK_PAGE-1)/PICK_PAGE,page=pickCursor/PICK_PAGE;
                page=(page+((gPad[0].pressed&PAD_R1)?1:pages-1))%pages;
                pickCursor=page*PICK_PAGE+pickCursor%PICK_PAGE;
                if(pickCursor>=pickCount) pickCursor=pickCount-1;
            }
            if(pickCursor!=was) Snd_PlaySe(1,0);
            id=pickIds[pickCursor];
            if(pressed&PADG_CROSS) {
                if(id>=0 && fixed_used_elsewhere(id,partCursor)) Snd_PlaySe(1,7); /* one entrant each */
                else if(id>=0 && costume_count(id)>1) {
                    if(id!=TagSession_RumbleChara(partCursor) || pickCostume>=costume_count(id)) pickCostume=0;
                    costumeStep=1; Snd_PlaySe(1,1);
                } else {
                    TagSession_SetRumbleEntrant(partCursor,id,0);
                    pickOpen=0; Snd_PlaySe(1,1);
                }
            }
            return 0;
        }
        {
            s32 was=partCursor,cur=TagSession_RumbleChara(partCursor);
            PartGrid g;
            if(pressed&PADG_TRIANGLE) { partsOpen=0; TagSetup_Release(); Snd_PlaySe(1,2); return 0; }
            board_grid(&g);
            if(nav&(PADG_UP|PADG_DOWN|PADG_LEFT|PADG_RIGHT)) partCursor=grid_move(partCursor,total,g.cols,nav);
            if(partCursor!=was) Snd_PlaySe(1,0);
            if(gPad[0].pressed&(PAD_L1|PAD_R1)) {
                s32 d=(gPad[0].pressed&PAD_R1)?1:-1;
                if(cur>=0) {
                    s32 n=costume_count(cur);
                    TagSession_SetRumbleEntrant(partCursor,cur,(TagSession_RumbleCostume(partCursor)+d+n)%n);
                    Snd_PlaySe(1,n>1?0:7);
                } else if(partCursor<players) { TagSession_SetRumbleEntrant(partCursor,cur==PICK_SELECT?PICK_RANDOM:PICK_SELECT,0); Snd_PlaySe(1,0); }
            }
            if(gPad[0].pressed&PAD_SQUARE) { TagSession_ResetRumbleEntrants(); Snd_PlaySe(1,0); }
            if(pressed&PADG_CROSS) { open_fighter_picker(); Snd_PlaySe(1,1); }
        }
        return 0;
    }
    Port_TagMenuTrace(4,3,focus,editing,notice,notice?noticeTeam+1:0);
    if(editing) {
        if(pressed&PADG_TRIANGLE) {
            if(focus<players) TagSession_SetPlayerTeam(focus,editOriginal);
            else if(size_team(focus)>=0) TagSession_SetTeamSize(size_team(focus),editOriginal);
            else while(editDelta) {
                s32 undo=editDelta>0?-1:1;
                TagSession_ChangeRule(focus-players,undo);editDelta+=undo;
            }
            editing=0;notice=0;Snd_PlaySe(1,2);return 0;
        }
        if(nav&(PADG_LEFT|PADG_RIGHT)) {
            s32 direction=(nav&PADG_RIGHT)?1:-1;
            if(squads() && (focus<players || size_team(focus)>=0)) squad_change(direction);
            else {
                if(focus<players) TagSession_SetPlayerTeam(focus,tournament()?(TagSession_PlayerTeam(focus)+direction+4)%4:direction>0?1:0);
                else {TagSession_ChangeRule(focus-players,direction);editDelta+=direction;}
                Snd_PlaySe(1,0);
            }
        }
        if(pressed&(PADG_CROSS|PADG_START)) {editing=0;notice=0;Snd_PlaySe(1,1);}
        if(!(pressed&PADG_START)) return 0;
    }
    if(pressed&PADG_TRIANGLE) { Snd_PlaySe(1,2); return -1; }
    if(focus<players && (gPad[0].pressed&(PAD_L1|PAD_R1))) {
        /* the focused player's health handicap, kept in Mod Settings */
        s32 id=health_option(focus);
        Port_TagOptionSet(id,Ps_Wrap(Port_TagOption(id)+((gPad[0].pressed&PAD_R1)?25:-25),50,300));
        Port_TagMenuTrace(57,focus,Port_TagOption(id),0,0,0);
        Snd_PlaySe(1,0); return 0;
    }
    if(nav&(PADG_UP|PADG_DOWN|PADG_LEFT|PADG_RIGHT)) navigate(nav);
    if(old!=focus) Snd_PlaySe(1,0);
    if(pressed&(PADG_CROSS|PADG_START)) {
        if(focus==controls_card()+2 && !(pressed&PADG_START)) { Snd_PlaySe(1,2); return -1; }
        if(rumble() && focus==controls_card()+3 && !(pressed&PADG_START)) {
            partsOpen=1; pickOpen=0; costumeStep=0; art_load(); if(partCursor>=TagSession_RumbleEntrants()) partCursor=0;
            Snd_PlaySe(1,1); return 0;
        }
        if((focus<controls_card() || size_team(focus)>=0) && !(pressed&PADG_START)) {
            if(focus<players && ffa()) return 0;
            editing=1;editDelta=0;
            editOriginal=focus<players?TagSession_PlayerTeam(focus):size_team(focus)>=0?TagSession_TeamSize(size_team(focus)):0;
            Snd_PlaySe(1,1); return 0;
        }
        if((focus==controls_card() && players) || (players>1 && Port_TagOption(TAG_OPT_CONTROLLER_CHECK) && !controllers_ready())) {
            Port_TagControllersBegin(players); Snd_PlaySe(1,1); return 0;
        }
        Snd_PlaySe(1,1); return TagSession_Commit()?1:0;
    }
    return 0;
}
#endif

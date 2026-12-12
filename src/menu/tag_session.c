#ifdef PORT
#include "common.h"
#include "battle/tag_team.h"
#include "battle/tag_session.h"
#include "battle/tag_challenge.h"
#include "battle/tag_squad.h"
#include "battle/tag_rules.h"
#include "menu/tag_tournament.h"
#include "menu/menu_e.h"
#include "menu/menu_f.h"
#include "menu/port_screen.h"
#include "sys/save.h"
#include "plat_songs.h"

static s32 selected, mode, humans=1;
static s32 duelTime=3,comLevel=2;
static s32 musicIds[1+256+PORT_SONG_MAX],musicCount,musicChoice;
static void music_reset(void) {
    s32 i;
    musicCount=1;musicChoice=0;musicIds[0]=TS_BGM_RANDOM;
    PortSongs_Refresh();
    for(i=0;i<(PortGame_IsBT4()?PortGame_MusicCount():20);i++)
        if(PortGame_IsBT4() || (gSaveData->bgmBits&(1u<<i)))musicIds[musicCount++]=PortGame_MusicAt(i);
    if(!PortGame_IsBT4())for(i=0;i<gPortSongCount && i<PORT_SONG_MAX;i++)
        musicIds[musicCount++]=gPortSongOffsets[i];
}
s32 TagSession_Music(void) {return musicCount?musicIds[musicChoice]:TS_BGM_RANDOM;}
s32 TagSession_BattleMusic(void) {
    s32 id=TagSession_Music();
    /* Resolve Random from the same playable choices shown in setup, rather
       than the stage screen's raw disc list (which may include placeholders). */
    return id!=TS_BGM_RANDOM?id:musicCount>1?musicIds[1+Rand_Range(musicCount-1)]:8;
}
static s32 cpuSetting[4][5];
static s32 selection_side(s32 side) {return selected && mode==TAG_MODE_TOURNAMENT && !TagTournament_Active() && side==0?TagTournament_DraftTeam():side;}
static s32 playerTeam[4];
static s32 teamCount=2;
static s8 slotTeam[2][TAG_SQUAD_ROW];
/* Is roster slot (row, member) on a team with a player? CPU only: Team 1 is "your team". Free For All has none. */
static s32 slot_ally(s32 side,s32 member) {
    s32 p,team=teamCount>=3 && (u32)side<2 && (u32)member<TAG_SQUAD_ROW?slotTeam[side][member]:side;
    if(mode==TAG_MODE_FREE_FOR_ALL) return 0;
    if(!humans) return team==0;
    for(p=0;p<humans;p++) if(playerTeam[p]==team) return 1;
    return 0;
}
s32 TagSession_CpuSetting(s32 side,s32 member) {
    s32 own;
    side=selection_side(side);own=cpuSetting[side][member];
    if(own>=0) return own;
    if(mode==TAG_MODE_TOURNAMENT) return gSaveData->rule[1];
    /* Mod Settings > Combat: a default per side, else the setup page's COM Level */
    own=TagRules_SideLevel(side<2?slot_ally(side,member):0,mode);
    return own>=0?own:comLevel;
}
void TagSession_SetCpuSetting(s32 side,s32 member,s32 level) {side=selection_side(side);if((u32)side<4 && (u32)member<5 && (u32)level<5)cpuSetting[side][member]=level;}
s32 TagSession_CpuLevel(s32 side,s32 member) {extern s32 CpuLevel_FromSetting(u32);return CpuLevel_FromSetting(TagSession_CpuSetting(side,member));}
/* This page assigns people to teams only (playerTeam, above). The native roster's End button
 * determines the actual sizes later, including unequal teams. */
/* Team Battle with three to five teams. teamCount is 2 after every
 * TagSession_Leave and then nothing below is read: the two native rows are
 * the teams and End decides their sizes. With three or more the sizes are
 * chosen first and TagSquad_Layout says which roster slot belongs to which
 * team; the native rows are only where the fighters are stored. */
static s32 teamSize[TAG_SQUAD_TEAMS],rowCount[2];
static s8 slotOwner[2][TAG_SQUAD_ROW];
static void squad_build(void) {
    extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
    if(teamCount<3) return;
    TagSquad_Layout(teamCount,teamSize,rowCount,slotTeam);
    TagSquad_Seat(slotTeam,humans,playerTeam,slotOwner);
    Port_TagMenuTrace(44,teamCount,teamSize[0]*10000+teamSize[1]*1000+teamSize[2]*100+teamSize[3]*10+teamSize[4],
        rowCount[0],rowCount[1],humans);
}
s32 TagSession_Teams(void) { return teamCount; }
/* Called after TagSession_Setup(TAG_MODE_TEAM,players): two fighters per
   team, player p on team p mod n. Any other mode stays at two teams. */
void TagSession_SetTeams(s32 n) {
    s32 p,t;
    if(mode!=TAG_MODE_TEAM || n<2 || n>TAG_SQUAD_TEAMS) n=2;
    teamCount=n;
    for(t=0;t<TAG_SQUAD_TEAMS;t++) teamSize[t]=t<n?2:0;
    for(p=0;p<4;p++) playerTeam[p]=p%n;
    squad_build();
}
s32 TagSession_TeamSize(s32 team) { return (u32)team<(u32)teamCount?teamSize[team]:0; }
/* 0 when refused: one to five fighters, ten in the match, and never fewer
   than the players who chose this team. */
s32 TagSession_SetTeamSize(s32 team,s32 size) {
    s32 t,p,total=0,seats=0;
    if(teamCount<3 || (u32)team>=(u32)teamCount || size<1 || size>TAG_SQUAD_ROW) return 0;
    for(t=0;t<teamCount;t++) total+=t==team?size:teamSize[t];
    for(p=0;p<humans;p++) if(playerTeam[p]==team) seats++;
    if(total>TAG_SQUAD_FIGHTERS || size<seats) return 0;
    teamSize[team]=size;
    squad_build();
    return 1;
}
s32 TagSession_ChangeTeamSize(s32 team,s32 direction) {
    return TagSession_SetTeamSize(team,TagSession_TeamSize(team)+(direction<0?-1:1));
}
/* The team of a roster slot; with two teams that is its row. */
s32 TagSession_SlotTeam(s32 row,s32 member) {
    return teamCount>=3 && (u32)row<2 && (u32)member<TAG_SQUAD_ROW?slotTeam[row][member]:row;
}
/* Online: the room names the team of each of the ten roster slots (row 0
   first, -1 unused) and gives the owners itself (TagTeam_SetAssignment).
   Returns 0 and stays at two teams when the table is not usable. */
s32 TagSession_SetRoomTeams(s32 teams,const s8 *table) {
    s32 r,m,t,size[TAG_SQUAD_TEAMS]={0},rows[2]={0,0};
    teamCount=2;
    if(TagSession_Mode()!=TAG_MODE_TEAM || teams<3 || teams>TAG_SQUAD_TEAMS || !table) return 0;
    for(r=0;r<2;r++) for(m=0;m<TAG_SQUAD_ROW;m++) {
        t=table[r*TAG_SQUAD_ROW+m];
        if(t<0) continue;
        /* a row is filled from its first slot, without holes */
        if(t>=teams || rows[r]!=m) return 0;
        rows[r]++;size[t]++;
    }
    for(t=0;t<teams;t++) if(size[t]<1) return 0;
    if(rows[0]<1 || rows[1]<1 || table[0]==table[TAG_SQUAD_ROW]) return 0;
    for(r=0;r<2;r++) for(m=0;m<TAG_SQUAD_ROW;m++) {
        slotTeam[r][m]=table[r*TAG_SQUAD_ROW+m];slotOwner[r][m]=-1;
    }
    for(t=0;t<TAG_SQUAD_TEAMS;t++) teamSize[t]=size[t];
    rowCount[0]=rows[0];rowCount[1]=rows[1];
    teamCount=teams;
    return 1;
}
static s32 owner_at(s32 side,s32 member) {
    s32 p,n=0;
    for(p=0;p<humans;p++) if(playerTeam[p]==side) {
        if(n++==member) return p;
    }
    return -1;
}
/* Royal Rumble: the session runs as a Free For All (or, with the Rules card, a two-team battle); this flag and
   the number of entrants are what makes it a rumble (src/battle/tag_rumble.c). */
static s32 rumble,rumbleEntrants=12;
static s16 rumbleChara[30];
static s8 rumbleCostume[30];
static s32 rumblePartsInit;
s32 TagSession_Rumble(void) {return rumble;}
s32 TagSession_RumbleEntrants(void) {return rumbleEntrants;}
void TagSession_ResetRumbleEntrants(void) {
    s32 i;
    rumblePartsInit=1;
    for(i=0;i<30;i++) { rumbleChara[i]=-1; rumbleCostume[i]=0; }
}
s32 TagSession_RumbleChara(s32 index) {
    if(!rumblePartsInit) TagSession_ResetRumbleEntrants();
    return (u32)index<30?rumbleChara[index]:-1;
}
s32 TagSession_RumbleCostume(s32 index) {
    if(!rumblePartsInit) TagSession_ResetRumbleEntrants();
    return (u32)index<30?rumbleCostume[index]:0;
}
void TagSession_SetRumbleEntrant(s32 index, s32 chara, s32 costume) {
    if(!rumblePartsInit) TagSession_ResetRumbleEntrants();
    if((u32)index>=30) return;
    rumbleChara[index]=(s16)chara;
    rumbleCostume[index]=(s8)(costume<0?0:costume>3?3:costume);
}
static s32 rumble_unpicked_count(s32 side) {
    s32 p,n=0;
    for(p=0;p<humans;p++) if(playerTeam[p]==side && TagSession_RumbleChara(p)==-1) n++;
    return n;
}
static s32 rumble_unpicked_owner(s32 side,s32 member) {
    s32 p,n=0;
    for(p=0;p<humans;p++) if(playerTeam[p]==side && TagSession_RumbleChara(p)==-1) {
        if(n++==member) return p;
    }
    return -1;
}
/* The CPU level setting (0..4) of a CPU entrant with no level of its own: opposing CPUs' default, else COM Level. */
s32 TagSession_DefaultCpuSetting(void) {
    s32 v=TagRules_SideLevel(0,mode);
    return v>=0?v:comLevel;
}
void TagSession_Setup(s32 nextMode,s32 players) {
    s32 p;
    TagSession_Leave();
    rumble=nextMode==TAG_MODE_RUMBLE;
    if(rumble) nextMode=TAG_MODE_FREE_FOR_ALL;
    mode=nextMode; humans=players<0?0:players>4?4:players;
    duelTime=mode==TAG_MODE_TRAINING?4:gSaveData->rule[0];
    comLevel=gSaveData->rule[1];
    if(duelTime<0 || duelTime>4) duelTime=3;
    if(comLevel<0 || comLevel>4) comLevel=2;
    if(mode==TAG_MODE_GAUNTLET)music_reset();
    for(p=0;p<humans;p++) playerTeam[p]=mode==TAG_MODE_GAUNTLET || mode==TAG_MODE_TOURNAMENT?0:p%2;
}
s32 TagSession_Time(void) { static const s32 times[]={1,2,3,4,0};return rumble || mode==TAG_MODE_GAUNTLET || mode==TAG_MODE_TOURNAMENT?0:times[duelTime]; }
s32 TagSession_Level(void) { extern s32 CpuLevel_FromSetting(u32);return CpuLevel_FromSetting(comLevel); }
void TagSession_ChangeRule(s32 rule,s32 direction) {
    extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
    s32 *value=rule?&comLevel:&duelTime;
    if(rumble && rule==0) { /* Rules: every fighter for themselves, or two teams */
        s32 p;
        mode=mode==TAG_MODE_FREE_FOR_ALL?TAG_MODE_TEAM:TAG_MODE_FREE_FOR_ALL;
        for(p=0;p<humans;p++) playerTeam[p]=p%2;
        Port_TagMenuTrace(74,mode,rumbleEntrants,humans,0,0);return;
    }
    if(rumble && rule==2) { rumbleEntrants=Ps_Wrap(rumbleEntrants+direction,8,30);Port_TagMenuTrace(74,mode,rumbleEntrants,humans,0,0);return; }
    if(rule==2 && mode==TAG_MODE_GAUNTLET) {
        musicChoice=Ps_Wrap(musicChoice+direction,0,musicCount-1);
        Port_TagMenuTrace(94,musicChoice,TagSession_Music(),musicCount,0,0);return;
    }
    if(rule>1 || (rule==1 && mode!=TAG_MODE_TOURNAMENT))return;
    if(mode==TAG_MODE_TOURNAMENT && !rule)return;
    if(mode==TAG_MODE_GAUNTLET && !rule) {TagChallenge_Refill(direction);return;}
    *value=Ps_Wrap(*value+direction,0,4);
    Port_TagMenuTrace(47,rule,direction,duelTime,comLevel,humans);
}
const char *TagSession_RuleLabel(s32 rule) {
    static const char *times[]={"60 seconds","90 seconds","180 seconds","240 seconds","No limit"};
    extern const char *CpuLevel_SettingName(s32);
    if(rumble && rule==0) return mode==TAG_MODE_FREE_FOR_ALL?"Free for all":"Two teams";
    if(rumble && rule==2) {static char n[16];sprintf(n,"%d",rumbleEntrants);return n;}
    if(rule==2 && mode==TAG_MODE_GAUNTLET) {
        static char name[80];
        s32 id=TagSession_Music();
        extern void TagNet_MenuName(s32,s32,u32,s32);
        if(id>=PORT_SONG_FIRST_OFFSET && !PortGame_IsBT4())
            Ps_Copy(name,gPortSongNames[id-PORT_SONG_FIRST_OFFSET],sizeof(name));
        else TagNet_MenuName(2,id,(u32)name,sizeof(name));
        return name;
    }
    if(mode==TAG_MODE_GAUNTLET && !rule)return TagChallenge_RefillLabel();
    if(rule)return CpuLevel_SettingName(comLevel);
    return times[duelTime];
}
s32 TagSession_Selected(void) { return selected; }
s32 TagSession_Mode(void) { return selected ? mode : TAG_MODE_TEAM; }
s32 TagSession_Players(void) { return humans; }
/* Three or more teams: both rows hold exactly what the layout gave them. */
s32 TagSession_Size(s32 side) {
    if(rumble) return rumble_unpicked_count(selection_side(side));
    return teamCount>=3?rowCount[side&1]:5;
}
s32 TagSession_MinSize(s32 side) {
    s32 n;
    if(rumble) return rumble_unpicked_count(selection_side(side));
    if(teamCount>=3) return rowCount[side&1];
    n=TagSession_DraftSize(selection_side(side));
    return n>0?n:1;
}
s32 TagSession_Owner(s32 side,s32 member) {
    if(rumble) return selected && (u32)side<2 && (u32)member<5 ? rumble_unpicked_owner(selection_side(side),member) : -1;
    if(teamCount>=3) return selected && (u32)side<2 && (u32)member<TAG_SQUAD_ROW ? slotOwner[side][member] : -1;
    return selected && side>=0 && side<2 && member>=0 && member<5 ? owner_at(selection_side(side),member) : -1;
}
void TagSession_Leave(void) {
    extern void TeamSel_ResetTagRoster(void);
    memset(cpuSetting,0xFF,sizeof(cpuSetting));
    TagRules_ClearHealth();
    rumble=0;
    TagSession_ResetRumbleEntrants();
    { extern void TagRumble_End(void); TagRumble_End(); }
    selected=0; TagTeam_Enable(0);
    teamCount=2;
    TagTournament_End();
    /* Keep selections only while returning inside this battle session. A new
       mode or a visit back to the main/setup menu starts a fresh roster. */
    TeamSel_ResetTagRoster();
}
/* Back from the character select (or a bracket): the setup page of the same
   draft. TagSession_Leave touches neither the team sizes nor the players'
   teams, only the count, so that is all there is to keep. Three or more
   teams exist in Team Battle alone; every way from the setup page into
   another mode passes TagSession_Setup, which is two teams again. */
void TagSession_Open(void) {
    s32 teams=teamCount,wasRumble=rumble,savedEntrants=rumbleEntrants,i;
    s16 savedChara[30]; s8 savedCostume[30];
    for(i=0;i<30;i++){savedChara[i]=(s16)TagSession_RumbleChara(i);savedCostume[i]=(s8)TagSession_RumbleCostume(i);}
    TagSession_Leave();
    teamCount=teams; rumble=wasRumble; rumbleEntrants=savedEntrants;
    for(i=0;i<30;i++) TagSession_SetRumbleEntrant(i,savedChara[i],savedCostume[i]);
    TagMenu_Request(3); gProgress->mode=4;
}
void TagSession_Return(s32 flags,s32 reason) {
    if(!selected) return;
    if((flags&8) && (reason&(8|0x80))) { TagSession_Leave(); TagMenu_Request(1); gProgress->mode=4; }
    else if(mode==TAG_MODE_TOURNAMENT) gProgress->mode=35;
    else gProgress->mode=40;
}
s32 TagSession_DraftMode(void) { return mode; }
s32 TagSession_DraftSize(s32 side) {
    s32 p,n=0;
    for(p=0;p<humans;p++) if(playerTeam[p]==side) n++;
    return n;
}
s32 TagSession_DraftOwner(s32 side,s32 member) { return owner_at(side,member); }
s32 TagSession_PlayerTeam(s32 player) { return playerTeam[player]; }
void TagSession_SetPlayerTeam(s32 player,s32 team) {
    extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
    if((u32)player>=(u32)humans || (u32)team>(mode==TAG_MODE_TOURNAMENT?3:teamCount>=3?teamCount-1:1) || mode==TAG_MODE_GAUNTLET) return;
    if(teamCount>=3) {
        /* A team whose fighters are all taken by players is full. */
        s32 p,taken=0;
        for(p=0;p<humans;p++) if(p!=player && playerTeam[p]==team) taken++;
        if(taken>=teamSize[team]) return;
    }
    playerTeam[player]=team;
    squad_build();
    Port_TagMenuTrace(45,playerTeam[0],playerTeam[1],playerTeam[2],playerTeam[3],humans);
}
s32 TagSession_Commit(void) {
    selected=1; TagTeam_Enable(1);
    gTsProgress->players=humans?TEAMSEL_PLAYERS_VS_CPU:TEAMSEL_PLAYERS_CPU_CPU;
    gTsProgress->battleType=1;
    if(mode==TAG_MODE_GAUNTLET)gTsProgress->bgm=TagSession_Music();
    if(mode==TAG_MODE_TOURNAMENT)TagTournament_BeginDraft();
    return 1;
}
s32 TagSession_Run(void) { TagSession_Open(); return 0; }
void TagSession_Apply(void) {
    extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
    s32 t,m,actor=0;
    if(!selected) return;
    TagTeam_Configure(humans,humans,0);
    TagRules_ClearHealth();
    for(m=0;m<5;m++) for(t=0;t<2;t++) if(m<Battle_GetSetup()->sides[t].memberCount) {
        s32 owner=teamCount>=3?slotOwner[t][m]:owner_at(t,m);
        /* (menu tests: fighter, owner, team and slot of a match of three to five teams) */
        if(teamCount>=3) Port_TagMenuTrace(42,actor,slotOwner[t][m],slotTeam[t][m],t,m);
        /* Mod Settings > Combat health: a player's own factor, else the CPU factor of its side */
        { extern s32 TagNet_Active(void);
          if(!TagNet_Active()) TagRules_SetHealth(actor,TagRules_PlannedHealth(owner,slot_ally(t,m),mode)); }
        TagTeam_SetAssignment(actor++,owner);
    }
    {
        BattleSetup *b=Battle_GetSetup();
        Port_TagMenuTrace(46,b->rule.timeLimit,b->sides[0].members[0].cpuLevel,
            humans,mode,b->sides[1].members[b->sides[1].memberCount-1].cpuLevel);
    }
}
#endif

/* Real move startup, visibility and pause checks. Opt-in cinema fixtures. */
#include "common.h"
#include "battle/tag_team.h"
#include "battle/btl_ai_seq_a.h"
#include "battle/tag_options.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/btl_act_j.h"
#include "battle/stg_a.h"
#include "battle/btl_cam.h"
#include "battle/btl_act_g.h"
extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern BtlMgrObj *BtlChar_GetObj(BtlMgrChr *);
extern void BtlAct_ClearQueue(BtlMgrChr *),BtlAct_Request(BtlMgrChr *,s32);
extern void BtlChar_Place(BtlMgrChr *,Vec4 *,Vec4 *,s32);
extern s32 BtlStage_FindZoneNear(s32,Vec4 *),BtlChar_TestFlag(BtlMgrChr *,s32);
extern s32 BtlChar_IsFrozen(BtlMgrChr *),BtlCharApi_HasCamPriority(s32);
extern s32 Port_TagCinemaTest(void);
extern void Port_TagTestCheck(s32,s32),Port_TagSpecialTrace(s32,s32,s32,s32,s32);
static void melee_contact_test(s32 tick,s32 kind) {
    extern s32 BtlAtk_GetId(BtlMgrChr *);
    extern void TagContact_Clear(s32),TagContact_Record(s32,s32),BtlColl_Update(void);
    BtlMgrChr *a=BtlChar_Get(0);s32 i;
    if(tick==30) {
        Port_TagOptionSet(TAG_OPT_MELEE_CONTACT,kind!=17);
        Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE,kind==32);
        for(i=0;i<4;i++) {
            BtlMgrChr *c=BtlChar_Get(i);StgGroundHit floor;
            Vec4 p={0,0,i==0?0:i==2?(kind==32?12:-10):i==1&&kind!=18?250:kind==32?-250:12,1},r={0,i?3.14159265f:0,0,0};
            p.y=BtlStage_GetTop()+1;BtlStage_ProbeGround(-1,&p,&floor);p.y=floor.y;
            BtlAct_ClearQueue(c);BtlAct_Request(c,0xB);
            BtlChar_Place(c,&p,&r,BtlStage_FindZoneNear(-1,&p));
            BtlMember_GetActiveGauge(c)->health=100000;
            c->freeze=c->freezeNext=c->freezeDelay=0;
        }
        for(i=0;i<4 && TagTeam_Target(0)!=1;i++)TagTeam_CycleTarget(0);
        Port_TagTestCheck(TagTeam_Target(0)==1,695);
    }
    if(tick==35)BtlAct_Request(a,0x70);
    if(tick==37) {
        Port_TagTestCheck(BtlAtk_GetId(a)>=0,690);
        for(i=0;i<4;i++)TagContact_Clear(i);
        TagContact_Record(0,2);if(kind!=32)TagContact_Record(0,3);
        if(kind==18)TagContact_Record(0,1);
        Port_TagSpecialTrace(tick,BtlAtk_GetId(a),BtlChar_TestFlag(a,0x60),TagTeam_CanContact(0,3),Port_TagOption(TAG_OPT_MELEE_CONTACT));
        BtlColl_Update();
        Port_TagSpecialTrace(tick,BtlChar_Get(3)->action,BtlChar_TestFlag(BtlChar_Get(3),0x42),BtlMember_GetActiveGauge(BtlChar_Get(3))->health,*(s32 *)((u8 *)a+0xF40));
        Port_TagTestCheck((BtlMember_GetActiveGauge(BtlChar_Get(3))->health<100000)==(kind!=17 && kind!=32),691);
        Port_TagTestCheck((BtlMember_GetActiveGauge(BtlChar_Get(1))->health<100000)==(kind==18),692);
        if (kind==32) Port_TagSpecialTrace(tick,Port_TagOption(TAG_OPT_FRIENDLY_FIRE),TagTeam_CanContact(0,2),BtlMember_GetActiveGauge(BtlChar_Get(2))->health,TagTeam_Target(0));
        Port_TagTestCheck((BtlMember_GetActiveGauge(BtlChar_Get(2))->health<100000)==(kind==32),693);
        if (kind==32) {
            /* Off-target damage must not leak to the camera or queued follow-up. */
            Port_TagTestCheck(*(s32 *)((u8 *)a+0xF40)==-1,696);
            Port_TagTestCheck(TagTeam_CameraActor(0)==0 && TagTeam_HudTarget(0)==1,697);
            TagTeam_GrabContact(0,2);
            Port_TagTestCheck(TagTeam_Target(0)==1 && TagTeam_IsEnemy(2,TagTeam_Target(2)),698);
        }
        Port_TagTestCheck(TagTeam_Target(0)==1,694);
        Port_TagTestCheck(1,99);
    }
}
/* Real Solar Flare and transformations under every pause/camera combination. */
static void pause_regression(s32 tick,s32 kind) {
    extern s32 BtlSkill_GetId(BtlActJChr *,s32);
    extern BtlMgrMember *BtlMember_GetActive(BtlMgrChr *);
    extern f32 BtlCharApi_GetBlindRatio(s32);
    static s32 original,seen[4],completed,settled,sharedFrames;
    s32 i,solar=kind<=21,mode=solar?kind-19:(kind-22)%3,shared=kind>=25;
    BtlMgrChr *a=BtlChar_Get(0);
    if(tick==30) {
        original=BtlMember_GetActive(a)->chara;
        Port_TagOptionSet(TAG_OPT_CINEMATIC_PAUSE,mode);
        Port_TagOptionSet(TAG_OPT_SHARED_TRANSFORM,shared);
        Port_TagOptionSet(TAG_OPT_SHARED_SPECIAL,0);
        for(i=0;i<4;i++) {
            BtlMgrChr *c=BtlChar_Get(i);StgGroundHit floor;
            Vec4 p={i==2?300.0f:0,0,i==1?40.0f:i==3?60.0f:0,1};
            Vec4 r={0,i==1||i==3?3.14159265f:0,0,0};
            p.y=BtlStage_GetTop()+1;BtlStage_ProbeGround(-1,&p,&floor);p.y=floor.y;
            BtlAct_ClearQueue(c);BtlAct_Request(c,0xB);
            BtlChar_Place(c,&p,&r,BtlStage_FindZoneNear(-1,&p));
            c->freeze=c->freezeNext=c->freezeDelay=0;
            BtlMember_GetActiveGauge(c)->blast=BtlMember_GetActiveGauge(c)->blastMax;
            BtlMember_GetActiveGauge(c)->health=100000;
        }
        while(TagTeam_Target(0)!=3)TagTeam_CycleTarget(0);
    }
    if(tick==40) {
        if(solar) {
            s32 slot=BtlSkill_GetId((BtlActJChr *)a,0)==1?0:1;
            Port_TagTestCheck(BtlSkill_GetId((BtlActJChr *)a,slot)==1,2400);
            BtlAct_Request(a,BtlAct_GetSkillAction((BtlActJChr *)a,slot));
        } else {
            Port_TagTestCheck(BtlAct_CanTransform((BtlActJChr *)a,0,1,1),2410);
            Port_TagTestCheck(BtlAct_QueueTransform((BtlActJChr *)a,0),2411);
            BtlAct_Request(a,BtlAct_GetQueued(a));
        }
    }
    if(tick>40) {
        for(i=0;i<4;i++)if(BtlCharApi_GetBlindRatio(BtlChar_Get(i)->objId)>0)seen[i]++;
        if(!solar) {
            extern s32 BtlCharApi_IsChanging(s32);
            if(BtlCharApi_IsChanging(a->objId)) {
                Port_TagTestCheck(!TagTeam_CinematicPaused(0),2412);
                if(shared && BtlCam_GetPriorityView()==0) {
                    if(++sharedFrames>2)for(i=1;i<4;i++)Port_TagTestCheck(TagTeam_CinematicPaused(i),2413);
                }
            }
            if(BtlMember_GetActive(a)->chara!=original && !BtlCharApi_IsChanging(a->objId))completed=1;
        } else if(tick>100 && a->action<0xFD)completed=1;
        if(completed && !BtlChar_IsFrozen(a))settled++;else settled=0;
        if(tick%30==0)Port_TagSpecialTrace(tick,mode,TagTeam_CinematicPaused(0),BtlMember_GetActive(a)->chara,a->action);
        if(settled==45) {
            if(solar) {Port_TagSpecialTrace(tick,seen[0],seen[1],seen[2],seen[3]);Port_TagTestCheck(seen[1]>0&&seen[3]>0,2401);Port_TagTestCheck(!seen[0]&&!seen[2],2402);}
            for(i=0;i<4;i++)Port_TagTestCheck(!TagTeam_CinematicPaused(i),2414);
            Port_TagTestCheck(1,99);
        }
    }
    if(tick==1500)Port_TagTestCheck(0,2419);
}
/* BT4 Hit: both Blast 1 skills have to follow the current lock across the
 * two teams, including when Hit is a non-leader. Keep the other two actors
 * clear of the strike. Measure the actual stun, teleport and release. */
static void hit_skill_test(s32 tick, s32 kind) {
    extern s32 BtlSkill_GetFrames(BtlActJChr *, s32);
    extern BtlMgrMember *BtlMember_GetActive(BtlMgrChr *);
    static s32 stunTicks, warped, cost, duration, otherChanged;
    s32 actor = kind >= 30 ? 2 : 0;
    s32 opponent = 3;
    s32 slot = (kind - 28) % 2;
    BtlMgrChr *hit = BtlChar_Get(actor);
    BtlMgrChr *target = BtlChar_Get(opponent);
    BtlMgrGauge *gauge = BtlMember_GetActiveGauge(hit);
    s32 i;
    if (tick == 30) {
        Port_TagTestCheck(PortGame_IsBT4() && BtlMember_GetActive(hit)->chara == 78, 2430);
        stunTicks = warped = cost = otherChanged = 0;
        Port_TagOptionSet(TAG_OPT_CINEMATIC_PAUSE, 0);
        Port_TagOptionSet(TAG_OPT_SHARED_SPECIAL, 0);
        for (i = 0; i < 4; ++i) {
            BtlMgrChr *c = BtlChar_Get(i);
            StgGroundHit floor;
            Vec4 p = {i == actor || i == opponent ? 0 : i == 1 ? 300.0f : -300.0f,
                      0, i == opponent ? 21.0f : 0, 1};
            Vec4 r = {0, (i & 1) ? 3.14159265f : 0, 0, 0};
            p.y = BtlStage_GetTop() + 1;
            BtlStage_ProbeGround(-1, &p, &floor);
            p.y = floor.y;
            BtlAct_ClearQueue(c);
            BtlAct_Request(c, 0xB);
            BtlChar_Place(c, &p, &r, BtlStage_FindZoneNear(-1, &p));
            BtlMember_GetActiveGauge(c)->health = 100000;
            c->freeze = c->freezeNext = c->freezeDelay = 0;
        }
        gauge->blast = gauge->blastMax;
        for (i = 0; i < 4 && TagTeam_Target(actor) != opponent; ++i) TagTeam_CycleTarget(actor);
    }
    if (tick == 35) {
        BtlActJChr *a = (BtlActJChr *)hit;
        Port_TagTestCheck(TagTeam_Target(actor) == opponent && BtlAct_CanUseSkill(a, slot), 2431);
        duration = BtlSkill_GetFrames(a, slot);
        BtlAct_Request(hit, BtlAct_GetSkillAction(a, slot));
    }
    if (tick > 35) {
        if (gauge->blast < gauge->blastMax) cost = 1;
        if (target->action == 0xD3) ++stunTicks;
        if (((BtlMovePose *)&hit->pose)->pos.z > ((BtlMovePose *)&target->pose)->pos.z + 2.0f)
            warped = 1;
        for (i = 0; i < 4; ++i) {
            if (i == actor || i == opponent) continue;
            if (BtlChar_Get(i)->action == 0xD3 || TagTeam_CinematicPaused(i) ||
                BtlMember_GetActiveGauge(BtlChar_Get(i))->health != 100000) otherChanged = 1;
        }
        if (tick == 150) {
            Port_TagSpecialTrace(tick, slot, warped, stunTicks, duration);
            Port_TagTestCheck(!otherChanged, 2432);
            Port_TagTestCheck(cost && !BtlChar_IsFrozen(hit) && !BtlChar_IsFrozen(target), 2433);
            Port_TagTestCheck(slot ? stunTicks >= duration && target->action != 0xD3 :
                              warped && !stunTicks, 2434);
            Port_TagTestCheck((BtlMember_GetActiveGauge(target)->health < 100000) == slot, 2435);
            Port_TagTestCheck(hit->action != 0xFF && hit->action != 0xFE, 2436);
            Port_TagTestCheck(1, 99);
        }
    }
}

void TagSpecial_TestTick(s32 tick) {
    static s32 startup,paused,damage,settled,targetPaused,checkedTimers,bindFrames;
    s32 i,kind=Port_TagCinemaTest(),shared=kind==6||kind==7;
    BtlMgrChr *a=BtlChar_Get(0);
    if (kind >= 28 && kind <= 31) { hit_skill_test(tick, kind); return; }
    if(kind>=19 && kind<=27){pause_regression(tick,kind);return;}
    if((kind>=16 && kind<=18) || kind==32){melee_contact_test(tick,kind);return;}
    if(tick==30) {
        Port_TagOptionSet(TAG_OPT_LOCAL_CINEMATICS,1);
        Port_TagOptionSet(TAG_OPT_SHARED_SPECIAL,kind==6);
        Port_TagOptionSet(TAG_OPT_SHARED_RUSH,0);
        Port_TagOptionSet(TAG_OPT_SHARED_ULTIMATE,kind!=33);
        Port_TagOptionSet(TAG_OPT_CINEMATIC_PAUSE,kind==14 || kind==33?1:kind==15||shared?2:0);
        for(i=0;i<4;i++) {
            BtlMgrChr *c=BtlChar_Get(i);
            Vec4 p={i==1?300.0f:i==2?-300.0f:0,-100,i==3?75.0f:0,1};
            Vec4 r={0,i==3?3.14159265f:0,0,0};
            StgGroundHit floor;
            p.y=BtlStage_GetTop()+1;
            BtlStage_ProbeGround(-1,&p,&floor);p.y=floor.y;
            BtlAct_ClearQueue(c);BtlAct_Request(c,0xB);
            BtlChar_Place(c,&p,&r,BtlStage_FindZoneNear(-1,&p));
            BtlMember_GetActiveGauge(c)->health=100000;
            BtlMember_GetActiveGauge(c)->ki=BtlMember_GetActiveGauge(c)->kiMax;
            BtlMember_GetActiveGauge(c)->blast=BtlMember_GetActiveGauge(c)->blastMax;
            c->freeze=c->freezeNext=c->freezeDelay=0;
        }
        while(TagTeam_Target(0)!=3) TagTeam_CycleTarget(0);
        while(TagTeam_Target(2)!=1) TagTeam_CycleTarget(2);
    }
    if(tick==35) {
        extern s32 Port_TagSpecialSlot(void);
        s32 slot=Port_TagSpecialSlot();
        s32 action=BtlAct_GetTechniqueAction((BtlActJChr *)a,slot>=0?slot:kind==5?3:kind==7?4:2);
        Port_TagSpecialTrace(tick,action,0,1,a->action);
        BtlAct_Request(a,action);
    }
    if(kind==9 && tick==40) {
        BtlMgrChr *c=BtlChar_Get(2);
        BtlAct_Request(c,BtlAct_GetTechniqueAction((BtlActJChr *)c,2));
    }
    if(tick>35) {
        extern s32 DemoCam_IsActive(void);
        if(!shared) {Port_TagTestCheck(BtlCam_GetPriorityView()<0,682);Port_TagTestCheck(!DemoCam_IsActive(),683);}
        s32 flags=BtlChar_TestFlag(a,0x125)|BtlChar_TestFlag(a,0x126)*2|BtlChar_TestFlag(a,0x12A)*4;
        if(tick%15==0) Port_TagSpecialTrace(tick,flags,BtlChar_IsFrozen(a),1,a->action);
        if(tick%60==0) for(i=0;i<4;i+=3) {
            extern s32 BtlAnim_GetId(BtlMgrChr *);
            extern f32 BtlAnim_GetFrame(BtlMgrChr *);
            extern void Port_TagMotionTrace(s32,s32,u32);
            BtlMgrChr *c=BtlChar_Get(i);ActGChr *g=(ActGChr *)c;
            s32 v[18]={BtlAnim_GetId(c),0,c->action,BtlChar_IsFrozen(c),BtlChar_TestFlag(c,0x31),
                g->work[0],g->work[1],g->work[2],g->work[3],g->thr.tech,g->thr.unk10,
                g->thr.unk18,g->thr.unk20,g->thr.unk1C,g->thr.unk48,g->thr.unk4C,g->thr.atkSide,g->thr.defSide};
            *(f32 *)&v[1]=BtlAnim_GetFrame(c);Port_TagMotionTrace(tick,i,(u32)v);
        }
        if (kind==33 && (u32)(BtlChar_Get(3)->action-0x133)<3) {
            ++bindFrames;
            Port_TagTestCheck(TagTeam_Paired(3) && TagTeam_Paired(0),699);
            Port_TagTestCheck(TagTeam_Target(0)==3 && TagTeam_Target(3)==0,700);
            Port_TagTestCheck(!TagTeam_CanContact(2,3) && !TagTeam_CanContact(1,0),701);
            Port_TagTestCheck(TagTeam_CanContact(0,3) && TagTeam_CanContact(2,1),702);
        }
        if(flags) startup++;
        /* Actor 2 is neither the attacker nor its victim. Native per-hit
           reactions on the actual target must remain intact. */
        /* Exercise the actual AI step, without touching the players' AI
         * state. A moving bystander used to stall even when not frozen. */
        if (kind == 4 && BtlChar_TestFlag(a, 0x128) && !BtlChar_IsFrozen(BtlChar_Get(2)) &&
            TagTeam_Target(2) == 1 && !BtlChar_TestFlag(BtlChar_Get(1), 0x128) &&
            !BtlChar_TestFlag(BtlChar_Get(2), 0x128)) {
            BtlAiWork probe = {0};
            probe.objId = 2;
            probe.seq.timer = 1;
            Port_TagTestCheck(BtlAiStep_Countdown(&probe) && probe.seq.timer == 0, 688);
            probe.objId = 0;
            probe.seq.timer = 1;
            Port_TagTestCheck(!BtlAiStep_Countdown(&probe) && probe.seq.timer == 1, 689);
            checkedTimers = 1;
        }
        if(kind!=9 && tick<150) {
            BtlMgrChr *other=BtlChar_Get(2);
            s32 frozen=BtlChar_IsFrozen(other);
            s32 visible=(BtlChar_GetObj(other)->flags&2)!=0;
            if(flags||frozen||!visible) Port_TagSpecialTrace(tick,flags,frozen,visible,other->action);
            Port_TagTestCheck(visible,670);
            if(!shared && kind!=15) Port_TagTestCheck(!frozen,671);
            if(frozen) paused++;
            if(kind==14 || kind==15) {
                if(TagTeam_CinematicPaused(3))targetPaused++;
                Port_TagTestCheck(!TagTeam_CinematicPaused(0),685);
            }
        }
        if(kind==9 && tick<100) {
            /* A second special must not be held behind the first one's
               level-2 global freeze request. */
            Port_TagTestCheck(!BtlChar_IsFrozen(BtlChar_Get(2)),672);
            Port_TagTestCheck((BtlChar_GetObj(BtlChar_Get(1))->flags&2)!=0,673);
        }
        if(BtlMember_GetActiveGauge(BtlChar_Get(3))->health<100000) damage=1;
        if(tick>150 && a->action<0x100 && !BtlCharApi_HasCamPriority(a->objId)) settled++;
        else settled=0;
        if(settled==40) {
            if (kind == 4) Port_TagTestCheck(checkedTimers, 690);
            if (kind == 33) {
                Port_TagTestCheck(bindFrames>=4,703);
                Port_TagTestCheck(!TagTeam_Paired(0) && !TagTeam_Paired(3),704);
                Port_TagTestCheck(TagTeam_CanContact(2,3) && TagTeam_CanContact(1,0),705);
            }
            Port_TagTestCheck(startup>0,674);
            Port_TagTestCheck(damage,675);
            if(shared) Port_TagTestCheck(paused>0,676);
            if(kind==14 || kind==15)Port_TagTestCheck(targetPaused>0,686);
            if(kind==15)Port_TagTestCheck(paused>0,687);
            for(i=0;i<4;i++) Port_TagTestCheck(!TagTeam_CinematicPaused(i),677+i);
            Port_TagTestCheck(1,99);
        }
    }
    if(tick==1200) Port_TagTestCheck(0,681);
}


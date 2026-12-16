/* Opt-in tag attack fixture (BT3_TAG_TEST_TAG_ATTACK). Real fighters, real
 * loader, real damage and KO paths: the fixture only stages the fighters,
 * fills their meters and (cases 1, 2, 3, 6, 7, 8) makes the offer; the dash,
 * the plan, the cues, the damage and the hand-back are the game's own.
 *   BT3_TAG_TEST_TAG_ATTACK_ARGS=initiator,partner,victim,plan,shared,keepHealth,spiritBomb,force,shotEvery
 *   (plan -1: any; shared 1: shared camera; keepHealth 1: the victim survives; spiritBomb: the switch;
 *   force 1: the plan is played whatever the cast (plans not offered to players); shotEvery: a picture every
 *   n-th update while the scene plays, default 3)
 *   case 1: one attack (with split views: participants' views show the scene, the others do not).
 *   case 2: the partner never answers (human partner that does not press): the offer times out.
 *   case 3: the starter is hit during the dash: miss, meter refunded with Keep Meter on a Miss.
 *   case 4: humans: the starter's pad holds Charge Ki + Triangle + Left, then the partner's pad does.
 *   case 5: CPU fighters with full meters start and accept an attack by themselves.
 *   case 6: the victim is knocked out mid-plan: the scene ends, everybody is handed back.
 *   case 7: a second team's offer while a scene plays is refused; it plays after the first one.
 *   case 8: the battle is paused mid-plan for two seconds: the plan holds, then plays to its end.
 *   Arguments 10-14: burst probe, tag_attack_cost, tag_attack_second_input, the chord's direction (1 Left, 2 Right),
 *   the starter's blast stocks at the start (-1: as the battle gives them). Case 4 with a cost: a first chord with
 *   too few stocks is refused (3093), the stocks come back, the second chord plays, both fighters paid (3094); with
 *   the second input it holds Charge Ki alone first (the hint, pictures 9050+) and checks the plan of the chosen
 *   direction (3092).
 *   Arguments 15, 16 (the damage settings; the amounts come from the settings file): 15 the health the victim must
 *   lose in the scene (0: not checked), 16: 0 exactly that much (3140), 1 less than that (3141: a tough enemy with
 *   Damage on Tough and Weak Enemies set to By enemy toughness).
 *   Argument 17 (1): a third teammate is down, Revive by CPU Teammates is on; the offer waits until the CPU partner
 *   is on its way to revive it (3120); the scene takes the partner and the revival lets go of it (3121); the ally is
 *   not revived while the scene plays (3122). Argument 17 = 2: the teammate lies beside the starter instead (its
 *   revival prompt on the starter's view, for HUD pictures); nothing waits for or checks the revival. */
#include "common.h"
#include "battle/tag_team.h"
#include "battle/tag_attack.h"
#include "battle/tag_plan.h"
#include "battle/tag_options.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/btl_seq.h"
#include "sys/pad.h"
extern BtlMgrChr *BtlChar_Get(s32);
extern s32 BtlChar_TestFlag(BtlMgrChr *, s32);
extern s32 BtlChar_IsFree(BtlMgrChr *);
static s32 recoveryHolder = -1, recoveryExpected, recoverySeen;
static s32 missedImpactPrompt;
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern void BtlAct_Request(BtlMgrChr *, s32), BtlAct_ClearQueue(BtlMgrChr *);
extern void BtlChar_Place(BtlMgrChr *, Vec4 *, Vec4 *, s32);
extern s32 BtlStage_FindZoneNear(s32, Vec4 *), BtlAnim_GetId(BtlMgrChr *);
extern u32 BtlInput_GetKeyMask(BtlMgrChr *, s32);
extern s32 TagBalance_Damage(void *, s32, s32, s32);
extern s32 Port_TagAttackTest(void), Port_TagAttackTestValue(s32);
extern void Port_TagTestCheck(s32, s32), Port_TagAttackTrace(s32, s32, s32, s32, s32), Port_TagAttackShot(s32);
extern void TagAttack_TestFill(s32), TagAttack_TestForcePlan(s32);
extern s32 TagAttack_TestOffer(s32), TagAttack_TestPhase(void), TagAttack_TestPlan(void), TagAttack_TestTick_(void);
extern s32 TagAttack_TestPaid(void), TagAttack_TestSacPaid(void), TagAttack_TestBudget(void), TagAttack_TestRole(s32), TagAttack_TestBeam(s32);
extern s32 TagAttack_TestHidden(s32), TagAttack_TestChoose(s32, s32), TagAttack_TestCanStart(s32);
extern s32 TagAttack_TestCameras(void), TagAttack_TestClips(s32), TagAttack_TestLooks(void);
extern s32 TagAttack_TestViewFrames(s32), TagAttack_TestAcceptor(void), TagAttack_TestInitiator(void);
extern s32 TagAttack_TestRefused(s32), TagAttack_TestSecond(void);
extern void TagAttack_TestDrain(s32);
extern s32 TagAttack_TestMissReason(void);
extern s32 TagCpuRevive_Holding(s32);
static s32 downAlly = -1, reviveSeen, revivedInScene, holdAtStart = -1, mateHp[2];
/* The enemy in an action the game's own rush can catch (not a hit reaction: a rush on an enemy being knocked back
   misses, as in a normal match: a missed tag attack, dash_whiff). The plan cases call from such a moment. */
static s32 catchable(s32 actor) { s32 a = BtlChar_Get(actor)->action; return a >= 11 && a <= 179; }
static s32 sacActor = -1, sacOther = -1, sacHpBefore, sacOtherHpBefore, sacPunishZeroOk = 1, sacPaidInScene;

static s32 arg(s32 i, s32 fallback);
static s32 arg(s32 i, s32 fallback) { s32 v = Port_TagAttackTestValue(i); return v < 0 ? fallback : v; }
static s32 pausedFrames, pauseTickAt, pauseTickAfter = -1;

/* The pause case resumes the battle after two seconds; the plan's clock must not move meanwhile. */
void TagAttack_TestPaused(void) {
    if (Port_TagAttackTest() != 8) return;
    pausedFrames++;
    if (pausedFrames == 1) pauseTickAt = TagAttack_TestTick_();
    if (pausedFrames == 60) {
        pauseTickAfter = TagAttack_TestTick_();
        Battle_GetWork()->flags &= ~(u64)BATTLE_FLAG_PAUSE;
    }
}
/* A human's pad holds the tag chord this update (after the game read the pads, before the chord is read). */
static s32 arg(s32 i, s32 fallback);
static void press_chord(s32 actor) {
    s32 p = TagTeam_InputPlayer(actor);
    BtlMgrChr *c = BtlChar_Get(actor);
    if (p < 0 || p >= PAD_COUNT) return;
    gPad[p].held |= BtlInput_GetKeyMask(c, 5) | BtlInput_GetKeyMask(c, 3) | (arg(13, 1) == 2 ? PAD_RIGHT : PAD_LEFT);
}

void TagAttack_TestTick(s32 frame) {
    static s32 tick, initiator, partner, victim, started, startTick, doneTick, hpBefore, beams, hidden, plan, offered;
    static s32 maxTick, cameras, offerTick, looks, pressAt, acceptAt, koAt, second, secondStart, secondDone;
    static s32 secondRefused = -1, stocksBefore[2], refusedAt, hinted, whiffAt, missAt, retries, wasDash;
    s32 phase, i, test = Port_TagAttackTest();
    if (!TagTeam_Active() || !BtlSeq_IsFighting()) return;
    if (test >= 20 && test < 30) return;   /* the team chase's cases (src/battle/tag_chase_test.c) */
    (void)frame;
    tick++;
    if (tick == 1) {
        initiator = arg(0, 0); partner = arg(1, 2); victim = arg(2, 1);
        Port_TagOptionSet(TAG_OPT_TAG_ATTACKS, 1);
        Port_TagOptionSet(TAG_OPT_SHARED_TAG_ATTACK, arg(4, 0));
        Port_TagOptionSet(TAG_OPT_TAG_ATTACK_KEEP, test == 3 || test == 13);
        Port_TagOptionSet(TAG_OPT_CINEMATIC_PAUSE, 0);
        Port_TagOptionSet(TAG_OPT_TAG_CHASE, 0);   /* a CPU chase between the staging and the call would move the
                                                       fighters apart (the chase's cases: tag_chase_test.c) */
        Port_TagOptionSet(TAG_OPT_TAG_ATTACK_SPIRIT_BOMB, arg(6, 0));
        Port_TagOptionSet(TAG_OPT_TAG_ATTACK_COST, arg(11, 0));
        Port_TagOptionSet(TAG_OPT_TAG_ATTACK_SECOND, arg(12, 0));
        /* CPU Tag Attacks not On: the 3-minute no-call check needs a battle without the demo's time limit */
        if (test == 5 && !TagOption_CpuCalls(Port_TagOption(TAG_OPT_TAG_ATTACK_CPU))) Battle_GetSetup()->rule.timeLimit = 0;
        TagAttack_TestForcePlan(arg(7, 0) == 1 ? arg(3, -1) : -1);
        Port_TagAttackTrace(90, -1, TagTeam_Team(initiator), TagTeam_Team(partner), TagTeam_Team(victim));
        Port_TagTestCheck(TagTeam_Team(initiator) == TagTeam_Team(partner) && TagTeam_IsEnemy(initiator, victim), 3000);
        if (test == 4)
            Port_TagTestCheck(TagTeam_InputPlayer(initiator) >= 0 && TagTeam_InputPlayer(partner) >= 0, 3029);
    }
    if (tick == 20) for (i = 0; i < TagTeam_Count(); i++) {
        BtlMgrChr *c = BtlChar_Get(i);
        Vec4 p = {0, -100, 0, 1}, r = {0, 0, 0, 0};
        if (i == initiator) { p.z = 110; r.y = 3.14159265f; }
        else if (i == partner) { p.x = 70; p.z = 150; r.y = 3.14159265f; }
        else if (i != victim) { p.x = -300 - 60 * i; p.z = -300; }
        BtlAct_ClearQueue(c); BtlAct_Request(c, 0xB);
        /* (CPU Tag Attacks not On: every fighter is kept up, so the 3 minutes play out without a knockout) */
        if ((i == victim || (test == 7 && i == initiator) || (test == 5 && !TagOption_CpuCalls(Port_TagOption(TAG_OPT_TAG_ATTACK_CPU)))) && arg(5, 1)) {
            BtlMember_GetActiveGauge(c)->healthMax = 400000;
            BtlMember_GetActiveGauge(c)->health = 400000;
        }
        BtlChar_Place(c, &p, &r, BtlStage_FindZoneNear(-1, &p));
    }
    if (tick == 21 && arg(17, -1) > 0) {   /* the fallen teammate, behind the partner, away from the enemy */
        for (i = 0; i < TagTeam_Count(); i++)
            if (i != initiator && i != partner && TagTeam_Team(i) == TagTeam_Team(initiator)) { downAlly = i; break; }
        Port_TagTestCheck(downAlly >= 0, 3123);
        if (downAlly >= 0) {
            BtlMgrChr *c = BtlChar_Get(downAlly);
            Vec4 p = {70, -100, 260, 1}, r = {0, 0, 0, 0};
            if (arg(17, -1) == 2) { p.x = 25; p.z = 125; }
            BtlChar_Place(c, &p, &r, BtlStage_FindZoneNear(-1, &p));
            BtlMember_GetActiveGauge(c)->health = 0;
            /* the partner can pay a revival (Revival Cost, 2 stocks by default) */
            BtlMember_GetActiveGauge(BtlChar_Get(partner))->blast = BtlMember_GetActiveGauge(BtlChar_Get(partner))->blastMax;
        }
    }
    if (downAlly >= 0 && arg(17, -1) == 1 && !reviveSeen && TagCpuRevive_Holding(partner)) {
        reviveSeen = tick;
        Port_TagAttackTrace(88, partner, downAlly, tick, 0);
    }
    if (downAlly >= 0 && arg(17, -1) == 1 && !reviveSeen && tick == 900) { Port_TagTestCheck(0, 3120); Port_TagTestCheck(1, 99); }
    if (tick > 20 && tick < 400 && !offered) {
        for (i = 0; i < TagTeam_Count() && TagTeam_Target(initiator) != victim; i++) TagTeam_CycleTarget(initiator);
        for (i = 0; i < TagTeam_Count() && TagTeam_Target(partner) != victim; i++) TagTeam_CycleTarget(partner);
    }
    if (tick == 45) {
        TagAttack_TestFill(initiator);
        if (test != 2) TagAttack_TestFill(partner);
        if (test == 5) for (i = 0; i < TagTeam_Count(); i++) TagAttack_TestFill(i);
        hpBefore = BtlMember_GetActiveGauge(BtlChar_Get(victim))->health;
        plan = TagAttack_TestChoose(initiator, partner);
        Port_TagAttackTrace(91, plan, initiator, partner, victim);
        if (arg(3, -1) >= 0 && test != 5 && test != 11 && arg(13, 1) != 2) Port_TagTestCheck(plan == arg(3, -1), 3001);
        if (arg(11, 0)) BtlMember_GetActiveGauge(BtlChar_Get(partner))->blast = BtlMember_GetActiveGauge(BtlChar_Get(partner))->blastMax;
        if (arg(14, -1) >= 0) BtlMember_GetActiveGauge(BtlChar_Get(initiator))->blast = arg(14, 0) * 100000;
        stocksBefore[0] = BtlMember_GetActiveGauge(BtlChar_Get(initiator))->blast;
        stocksBefore[1] = BtlMember_GetActiveGauge(BtlChar_Get(partner))->blast;
    }
    if (test == 11) {   /* reference: a normal Blast 2 of the starter (tick 50) and of the partner (tick 170) */
        extern s32 BtlAct_GetTechniqueAction(BtlMgrChr *, s32);
        extern char *getenv(const char *);
        /* BT3_TAG_REF_SOLO: the starter's technique alone, pictured for 20 s (long ultimates: the Spirit Bomb) */
        s32 solo = getenv("BT3_TAG_REF_SOLO") != 0, last = solo ? 650 : 300;
        s32 who = tick == 50 ? initiator : tick == 170 && !solo ? partner : -1;
        if (who >= 0) {
            BtlMgrChr *c = BtlChar_Get(who);
            BtlMgrGauge *g = BtlMember_GetActiveGauge(c);
            for (i = 0; i < TagTeam_Count() && TagTeam_Target(who) != victim; i++) TagTeam_CycleTarget(who);
            g->ki = g->kiMax; g->blast = g->blastMax;
            BtlAct_ClearQueue(c);
            BtlAct_Request(c, BtlAct_GetTechniqueAction(c, arg(3, 2) >= 2 ? arg(3, 2) : 2));
            Port_TagAttackTrace(83, who, BtlAct_GetTechniqueAction(c, 2), tick, 0);
        }
        if (tick >= 50 && tick < last) Port_TagAttackShot(tick - 50);
        if (tick == last) Port_TagTestCheck(1, 99);
        return;
    }
    phase = TagAttack_TestPhase();
    /* pictures of the meters and of the offer text (gpu runs) */
    if ((test == 4 || test == 1) && tick >= 40 && tick < 46) Port_TagAttackShot(9000 + tick);
    if (test == 4 && phase == 1 && (tick - offerTick) % 4 == 0 && tick - offerTick < 24) Port_TagAttackShot(9100 + tick - offerTick);
    if (test == 4) {
        /* the starter's chord from a moment it can dash from, the partner's ten updates after the offer */
        /* the hint: Charge Ki alone for a moment first (second input on) */
        if (arg(12, 0) && !hinted && tick >= 46 && tick < 62) {
            s32 pp = TagTeam_InputPlayer(initiator);
            if (pp >= 0 && pp < PAD_COUNT) gPad[pp].held |= BtlInput_GetKeyMask(BtlChar_Get(initiator), 5);
            if (tick == 54) Port_TagAttackShot(9054);
            if (tick == 61) hinted = 1;
        } else
        /* a refused call (too few stocks): the line shows, then the stocks come back */
        if (arg(14, -1) >= 0 && !refusedAt && tick >= 46 && !offered) {
            if (tick < 49) press_chord(initiator);
            else if (TagAttack_TestRefused(initiator) > 0) {
                refusedAt = tick;
                Port_TagTestCheck(TagAttack_TestPhase() == 0, 3093);
                Port_TagAttackShot(9150);
                BtlMember_GetActiveGauge(BtlChar_Get(initiator))->blast = BtlMember_GetActiveGauge(BtlChar_Get(initiator))->blastMax;
                stocksBefore[0] = BtlMember_GetActiveGauge(BtlChar_Get(initiator))->blast;
            } else if (tick > 60) { Port_TagTestCheck(0, 3093); refusedAt = tick; }
        } else
        if (!offered && tick >= 46 && TagAttack_TestCanStart(initiator) && (!arg(12, 0) || hinted) &&
            (arg(14, -1) < 0 || (refusedAt && tick > refusedAt + 4))) {
            if (!pressAt) pressAt = tick;
            if (tick - pressAt < 3) press_chord(initiator);
            else if (tick - pressAt > 12) pressAt = 0;   /* not taken (busy): press again */
            if (phase == 1) { offered = 1; offerTick = tick; Port_TagTestCheck(TagAttack_TestInitiator() == initiator, 3030); }
        }
        if (offered && phase == 1 && tick - offerTick >= 10 && tick - offerTick < 13) { press_chord(partner); acceptAt = tick; }
        if (offered && !started && phase == 2 && acceptAt) {
            Port_TagTestCheck(TagAttack_TestAcceptor() == partner && tick - acceptAt <= 8, 3031);
            acceptAt = 0;
        }
    } else if (test == 5) {
        if (!offered && phase == 1) { offered = 1; offerTick = tick; Port_TagAttackTrace(96, TagAttack_TestInitiator(), tick, 0, 0); }
    } else if (tick >= 45 && !started && phase == 0 && (!offered || test == 1 || (test >= 6 && test != 12 && test != 13)) &&
               (downAlly < 0 || arg(17, -1) != 1 || reviveSeen) &&
               catchable(victim) && TagAttack_TestCanStart(initiator) && TagAttack_TestOffer(initiator)) {
        offered = 1; offerTick = tick;
    }
    phase = TagAttack_TestPhase();
    /* a human partner (split-screen cases) answers by its pad */
    if (test == 1 && offered && phase == 1 && TagTeam_InputPlayer(partner) >= 0 && tick - offerTick >= 10 &&
        tick - offerTick < 13) press_chord(partner);
    if (test == 3 && phase == 2 && tick > 46) {
        /* hit the starter during its dash */
        TagBalance_Damage(BtlChar_Get(initiator), 500, 0x40, victim);
    }
    if (test == 1 && offered && !started) {
        if (phase == 2) wasDash = 1;
        else if (wasDash && phase == 0) {
            wasDash = 0;
            Port_TagAttackTrace(98, TagAttack_TestMissReason(), retries, tick, BtlChar_Get(victim)->action);
            if (retries < 3) { retries++; TagAttack_TestFill(initiator); }
        }
    }
    if ((test == 12 || test == 13) && offered && !started) {
        /* a rush that misses: the enemy is put far behind itself as the dash begins, so the starter's own rush runs
           out without it (12; 13 with Keep Meter on a Miss) */
        if (phase == 2 && !whiffAt) {
            BtlMgrChr *c = BtlChar_Get(victim);
            Vec4 p = {0, -100, -2500, 1}, r = {0, 0, 0, 0};
            whiffAt = tick;
            BtlChar_Place(c, &p, &r, BtlStage_FindZoneNear(-1, &p));
        }
        if (whiffAt && phase == 0 && !missAt) {
            missAt = tick;
            Port_TagAttackTrace(86, TagAttack_TestMissReason(), TagAttack_Meter(initiator), TagAttack_Meter(partner), tick - whiffAt);
            /* a missed tag attack, as PCSX2 counts it: the game's own rush ran out (3160); the starter's meter is spent,
               or kept with Keep Meter on a Miss (3161); the partner pays only on contact (3162); no refusal line
               (PCSX2 shows none for a miss, 3163); nobody is held by a scene (3164) */
            Port_TagTestCheck(TagAttack_TestMissReason() == 4, 3160);
            Port_TagTestCheck(test == 13 ? TagAttack_Meter(initiator) == 1000 : TagAttack_Meter(initiator) < 100, 3161);
            Port_TagTestCheck(TagAttack_Meter(partner) >= 990, 3162);
            Port_TagTestCheck(TagAttack_TestRefused(initiator) == 0 && TagAttack_TestRefused(partner) == 0, 3163);
            Port_TagTestCheck(!TagAttack_Participant(initiator) && !TagAttack_Participant(partner) &&
                              !TagAttack_Participant(victim) && TagAttack_TestRole(0) < 0, 3164);
        }
        if (missAt && tick == missAt + 30) {
            /* still no scene and no line a second later; the meters as they were (charging again without Keep) */
            Port_TagTestCheck(TagAttack_TestPhase() == 0 && TagAttack_TestRefused(initiator) == 0, 3165);
            Port_TagTestCheck(test == 13 ? TagAttack_Meter(initiator) == 1000 : TagAttack_Meter(initiator) < 150, 3166);
            Port_TagTestCheck(1, 99);
        }
    }
    if (phase == 3 && !second) {
        if (!started) {
            started = 1; startTick = tick; plan = TagAttack_TestPlan();
            if (downAlly >= 0) holdAtStart = TagCpuRevive_Holding(partner);
            mateHp[0] = BtlMember_GetActiveGauge(BtlChar_Get(initiator))->health;
            mateHp[1] = BtlMember_GetActiveGauge(BtlChar_Get(partner))->health;
            if (tagPlans[plan].sacrifice) {
                s32 holdRole = TAG_ROLE_LEAD, ci;
                for (ci = 0; ci < tagPlans[plan].cues; ci++)
                    if (tagPlans[plan].cue[ci].type == TAG_CUE_NELSON && tagPlans[plan].cue[ci].role >= 0) {
                        holdRole = tagPlans[plan].cue[ci].role; break;
                    }
                recoveryHolder = TagAttack_TestRole(holdRole);
            }
            if (recoveryHolder >= 0 && Port_TagOption(TAG_OPT_TAG_ATTACK_SACRIFICE)) {
                sacActor = recoveryHolder;
                sacOther = sacActor == initiator ? partner : initiator;
                sacHpBefore = BtlMember_GetActiveGauge(BtlChar_Get(sacActor))->health;
                sacOtherHpBefore = BtlMember_GetActiveGauge(BtlChar_Get(sacOther))->health;
                sacPunishZeroOk = 1;
                sacPaidInScene = 0;
            }
            if (arg(13, 1) == 2 && arg(3, -1) >= 0) Port_TagTestCheck(plan == arg(3, -1) && TagAttack_TestSecond(), 3092);
            if (arg(11, 0) == 1 || arg(11, 0) == 2) {   /* stocks paid at contact by both */
                s32 a = BtlMember_GetActiveGauge(BtlChar_Get(initiator))->blast, b = BtlMember_GetActiveGauge(BtlChar_Get(partner))->blast;
                Port_TagAttackTrace(89, stocksBefore[0], a, stocksBefore[1], b);
                Port_TagTestCheck(stocksBefore[0] - a == arg(11, 0) * 100000 && stocksBefore[1] - b == arg(11, 0) * 100000, 3094);
            }
            if (test == 5) {
                initiator = TagAttack_TestInitiator(); partner = TagAttack_TestAcceptor();
                victim = TagAttack_TestRole(TAG_ROLE_VICTIM);
                hpBefore = BtlMember_GetActiveGauge(BtlChar_Get(victim))->health;
                Port_TagTestCheck(offered && initiator >= 0 && partner >= 0, 3040);
                /* The hand-back checks 3004-3006 (1.5 s after this scene) are about this scene: every role cleared,
                   nobody held, both attackers' meters spent. With four CPUs the other pair's meters, full since
                   update 45, let it call its own attack in those 1.5 s (a new scene, legitimately: no rule broken),
                   so the fixture empties them now; the game's rules are untouched. */
                for (i = 0; i < TagTeam_Count(); i++) if (i != initiator && i != partner) TagAttack_TestDrain(i);
            }
        }
        if (TagAttack_TestTick_() > maxTick) maxTick = TagAttack_TestTick_();
        if (sacActor >= 0) {
            if (TagAttack_TestSacPaid() == 0 && BtlMember_GetActiveGauge(BtlChar_Get(sacActor))->health < sacHpBefore)
                sacPunishZeroOk = 0;
            if (TagAttack_TestSacPaid() > 0) sacPaidInScene = 1;
        }
        if (downAlly >= 0 && arg(17, -1) == 1) {
            if (BtlMember_GetActiveGauge(BtlChar_Get(downAlly))->health > 0) revivedInScene = 1;
            if (tick == startTick + 5) {
                Port_TagAttackTrace(88, partner, holdAtStart, TagCpuRevive_Holding(partner), 1);
                Port_TagTestCheck(!TagCpuRevive_Holding(partner), 3121);
            }
        }
        looks += TagAttack_TestLooks();
        for (i = 0; i < TAG_ROLES; i++) {
            if (TagAttack_TestBeam(i) > 0) beams |= 1 << i;
            if (TagAttack_TestHidden(i)) hidden |= 1 << i;
        }
        if ((tick - startTick) % (arg(8, 3) > 0 ? arg(8, 3) : 3) == 0) Port_TagAttackShot(tick - startTick);
        if (test == 6 && !koAt && TagAttack_TestTick_() >= 120) {
            koAt = tick;
            TagBalance_Damage(BtlChar_Get(victim), 2000000, 0x40, partner);
        }
        if (test == 8 && !pausedFrames && TagAttack_TestTick_() >= 100) Battle_GetWork()->flags |= BATTLE_FLAG_PAUSE;
        if (test == 7 && secondRefused < 0 && TagAttack_TestTick_() >= 40) {
            /* the other team (3 + 4) wants to attack fighter 0 while this scene plays */
            TagAttack_TestFill(3); TagAttack_TestFill(4);
            for (i = 0; i < TagTeam_Count() && TagTeam_Target(3) != initiator; i++) TagTeam_CycleTarget(3);
            secondRefused = !TagAttack_TestOffer(3) && TagAttack_TestPhase() == 3 && TagAttack_Offer(4) < 0;
            Port_TagTestCheck(secondRefused, 3060);
        }
    }
    if (test == 6 && koAt && !doneTick && phase == 0) {
        doneTick = tick;
        Port_TagAttackTrace(97, tick - koAt, TagTeam_IsAlive(victim), 0, 0);
        Port_TagTestCheck(tick - koAt <= 10 && !TagTeam_IsAlive(victim), 3050);
    }
    if (started && !doneTick && phase == 0 && test != 6) {
        s32 hp = BtlMember_GetActiveGauge(BtlChar_Get(victim))->health, lost = hpBefore - hp;
        const TagPlan *p = &tagPlans[plan];
        doneTick = tick;
        recoveryExpected = hp > 0 ? 1 : 0;
        if (recoveryHolder >= 0 && BtlMember_GetActiveGauge(BtlChar_Get(recoveryHolder))->health > 0)
            recoveryExpected |= 2;
        cameras = TagAttack_TestCameras();
        Port_TagAttackTrace(92, plan, lost, TagAttack_TestBudget(), tick - startTick);
        Port_TagAttackTrace(93, plan, maxTick, beams, hidden);
        /* played to its end: every plan frame and every inserted hitstop frame (and the pause) */
        Port_TagTestCheck(maxTick >= p->frames && tick - startTick >= p->frames + p->stops - 2, 3002);
        /* the configured damage, through the native damage path (defense and abilities may scale it) */
        Port_TagTestCheck(lost > 0 && lost >= TagAttack_TestBudget() / 3 && TagAttack_TestPaid() == TagAttack_TestBudget(), 3003);
        /* the damage settings: the victim lost exactly the asked amount (3140), or less than it (3141) */
        if (arg(15, 0) > 0 && arg(16, 0) == 0) Port_TagTestCheck(lost == arg(15, 0), 3140);
        if (arg(15, 0) > 0 && arg(16, 0) == 1) Port_TagTestCheck(lost < arg(15, 0), 3141);
        Port_TagTestCheck(cameras > 0, 3007);
        /* every clip from another bank, model or hold provider was found on this disc */
        Port_TagAttackTrace(95, plan, TagAttack_TestClips(0), TagAttack_TestClips(1), looks);
        Port_TagTestCheck(TagAttack_TestClips(1) == 0, 3008);
        {   /* the attackers' own health over the scene: with Friendly Fire on, their own blows and beams must not
               hurt each other (3130) */
            s32 a = BtlMember_GetActiveGauge(BtlChar_Get(initiator))->health, b = BtlMember_GetActiveGauge(BtlChar_Get(partner))->health;
            Port_TagAttackTrace(84, mateHp[0], a, mateHp[1], b);
            if (Port_TagOption(TAG_OPT_FRIENDLY_FIRE)) Port_TagTestCheck(a >= mateHp[0] && b >= mateHp[1], 3130);
            if (recoveryHolder >= 0 && sacActor < 0)
                Port_TagTestCheck(TagAttack_TestSacPaid() == 0 &&
                                  (recoveryHolder == initiator ? a == mateHp[0] : b == mateHp[1]), 3199);
            if (sacActor >= 0) {
                s32 sh = BtlMember_GetActiveGauge(BtlChar_Get(sacActor))->health;
                s32 oh = BtlMember_GetActiveGauge(BtlChar_Get(sacOther))->health;
                Port_TagAttackTrace(85, sacHpBefore, sh, TagAttack_TestSacPaid(), TagAttack_TestBudget());
                Port_TagTestCheck(sacPunishZeroOk, 3150);
                Port_TagTestCheck(sacPaidInScene && sacHpBefore - sh > 0 && TagAttack_TestSacPaid() == TagAttack_TestBudget() && oh >= sacOtherHpBefore, 3151);
            }
        }
        if (downAlly >= 0 && arg(17, -1) == 1) {
            Port_TagTestCheck(reviveSeen > 0, 3120);
            Port_TagTestCheck(!revivedInScene, 3122);
        }
        if (test == 8) {
            Port_TagAttackTrace(98, pausedFrames, pauseTickAt, pauseTickAfter, 0);
            Port_TagTestCheck(pausedFrames >= 60 && pauseTickAt == pauseTickAfter, 3070);
        }
        /* views: with split screen and the participants' camera, exactly the participants' views show the scene */
        if (TagTeam_VisibleViews() > 1 || arg(4, 0)) {
            s32 good = 1;
            for (i = 0; i < TagTeam_VisibleViews(); i++) {
                s32 a = TagTeam_ViewActor(i), on = TagAttack_TestViewFrames(a) > 0;
                s32 part = a == initiator || a == partner || a == victim;
                Port_TagAttackTrace(99, i, a, TagAttack_TestViewFrames(a), part);
                if (!arg(4, 0) && on != part) good = 0;
            }
            if (arg(4, 0)) good = TagAttack_TestViewFrames(-1) > 0;
            Port_TagTestCheck(good, 3080);
        }
    }
    /* the 1.5 s after the hand-back, a picture every update (8000 + update) */
    if (doneTick && !second && tick >= doneTick && tick < doneTick + 45) {
        if (tick > doneTick) for (i = 0; i < 2; i++) if (recoveryExpected & (1 << i)) {
            BtlMgrChr *body = BtlChar_Get(i ? recoveryHolder : victim);
            /* A single prompted frame before hitting the floor is insufficient.
               Keep checking until the actor pays off the mash or leaves recovery. */
            if (body->action >= 0xDA && body->action <= 0xDE &&
                TagAttack_Down(i ? recoveryHolder : victim) && BtlChar_IsFree(body) &&
                !BtlChar_TestFlag(body, 0xE7)) missedImpactPrompt |= 1 << i;
            if ((body->action == 0xD8 || body->action == 0xD9) && BtlChar_TestFlag(body, 0xE7))
                recoverySeen |= 1 << i;
        }
        Port_TagAttackShot(8000 + tick - doneTick);
    }
    if (doneTick && tick == doneTick + 45 && !second) {
        extern s32 TagAttack_TestHandback(s32);
        Port_TagAttackTrace(6979, plan, recoveryExpected, recoverySeen, recoveryHolder);
        Port_TagTestCheck(recoverySeen == recoveryExpected, 3198);
        Port_TagTestCheck(missedImpactPrompt == 0, 3197);
        /* the battle camera after the hand-back (tag_attack.c handback_probe): its eye's smallest gap to a body in
           front of it, the sight line's smallest gap to another body, views measured */
        Port_TagAttackTrace(6995, plan, TagAttack_TestHandback(0), TagAttack_TestHandback(1), TagAttack_TestHandback(2));
        /* handed back: the native actions run again, nobody is hidden, meters were spent */
        for (i = 0; i < TAG_ROLES; i++) Port_TagTestCheck(TagAttack_TestRole(i) < 0, 3004);
        Port_TagTestCheck(!TagAttack_Participant(initiator) && !TagAttack_Participant(partner) &&
                          !TagAttack_Participant(victim), 3005);
        if (test != 6) Port_TagTestCheck(TagAttack_Meter(initiator) < 100 && TagAttack_Meter(partner) < 100, 3006);
        for (i = 0; i < TagTeam_Count(); i++) {
            BtlMgrChr *c = BtlChar_Get(i);
            Port_TagAttackTrace(94, i, c->action, BtlAnim_GetId(c), BtlMember_GetActiveGauge(c)->health);
        }
        if (test == 7) {
            /* The CPUs have fought freely since the first offer. Stage the
               reverse rush at the same range as the first one. Otherwise it
               can miss from across the stage before testing the hand-off.
               Leave the first victim's recovery and all meters untouched. */
            for (i = 0; i < TagTeam_Count(); ++i) {
                BtlMgrChr *c = BtlChar_Get(i);
                Vec4 p = {0, -100, 0, 1}, r = {0, 0, 0, 0};
                if (i == 3) { p.z = 110; r.y = 3.14159265f; }
                else if (i == 4) { p.x = 70; p.z = 150; r.y = 3.14159265f; }
                else if (i != initiator) continue;
                BtlAct_ClearQueue(c);
                BtlAct_Request(c, 0xB);
                BtlChar_Place(c, &p, &r, BtlStage_FindZoneNear(-1, &p));
            }
            second = 1;
        } else Port_TagTestCheck(1, 99);
    }
    if (second == 1 && tick > doneTick + 45 && TagAttack_TestPhase() == 0 && catchable(initiator)) {
        for (i = 0; i < TagTeam_Count() && TagTeam_Target(3) != initiator; i++) TagTeam_CycleTarget(3);
        if (TagTeam_Target(3) == initiator && TagAttack_TestCanStart(3) && TagAttack_TestOffer(3)) second = 2;
    }
    if (second == 2 && TagAttack_TestPhase() == 3 && !secondStart) secondStart = tick;
    if (second == 2 && secondStart && !secondDone && TagAttack_TestPhase() == 0) {
        secondDone = tick;
        Port_TagAttackTrace(92, TagAttack_TestPlan(), TagAttack_TestPaid(), TagAttack_TestBudget(), tick - secondStart);
        Port_TagTestCheck(TagAttack_TestPaid() == TagAttack_TestBudget() && tick - secondStart > 200, 3061);
        Port_TagTestCheck(1, 99);
    }
    if (test == 2 && offered && tick == offerTick + 5 * 30 + 20) {
        Port_TagTestCheck(TagAttack_TestPhase() == 0 && !started, 3010);
        Port_TagTestCheck(TagAttack_Meter(initiator) == 1000, 3011);
        Port_TagTestCheck(1, 99);
    }
    if (test == 3 && offered && !started && phase == 0 && tick > 50) {
        Port_TagTestCheck(TagAttack_Meter(initiator) == 1000 && TagAttack_Meter(partner) >= 990, 3020);
        Port_TagTestCheck(1, 99);
    }
    if (test == 5 && !TagOption_CpuCalls(Port_TagOption(TAG_OPT_TAG_ATTACK_CPU))) {
        if (offered) Port_TagTestCheck(0, 3041);
        if (tick % 900 == 0) Port_TagAttackTrace(97, Port_TagOption(TAG_OPT_TAG_ATTACK_CPU), tick, TagAttack_TestPhase(), 0);
        if (tick == 180 * 30) Port_TagTestCheck(1, 99);
        return;
    }
    if (tick == (test == 7 ? 5000 : 3000)) Port_TagTestCheck(0, 3099);
}

#ifdef PORT
/* Fixture of the Mod Settings battle rules (BT3_TAG_TEST_RULES, port/tests/tag_rules_runtime.py), on the
 * CPU demo roster 2,2 with one player: actor 0 = P1 and actor 2 its CPU teammate, actors 1 and 3 enemies.
 *   1  friendly fire (rule and a real melee hit), keep target, taunt button, darkening, health handicap through
 *      the real parameter loader, CPU revive (a CPU teammate dashes to the fallen player and revives it).
 *   2  pictures: P1 beside a fallen CPU teammate without blast stocks (revival prompt), messages as configured.
 *   3  pictures: the same with enough stocks (progress and cost).
 *   4/5 Royal Rumble; 6/7 friendly fire on/off (real hits); 8/9/16/17 CPU revival clips (level, from above, rock in
 *   between, body on high ground); 10/11 initiative tallies; 12 ask to be revived; 13 send a teammate (roster 4,4);
 *   14 split screen ask/send (two local players, co-op); 15 three to five teams; 20 = 14 with P1 sending;
 *   21 CPU levels per side read live; 22-25 initiative tallies (Sometimes/Often x level 0/top); 26 a player's melee
 *   on a teammate.
 * Players' buttons are pressed through the controller itself (TagRules_TestPad, read by Pad_Update), fighters are
 * moved with the game's own placement (BtlChar_Place). */
#include "common.h"
#include "battle/tag_team.h"
#include "battle/tag_session.h"
#include "battle/tag_options.h"
#include "battle/tag_rules.h"
#include "battle/tag_challenge.h"
#include "battle/tag_controls.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/btl_input.h"
#include "battle/btl_seq.h"
#include "battle/stg_c.h"
#include "sys/pad.h"

extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern void BtlAct_ClearQueue(BtlMgrChr *), BtlAct_Request(BtlMgrChr *, s32);
extern void BtlChar_PoseToObj(BtlMgrChr *, s32);
extern void BtlMember_LoadParams(BtlMgrChr *, s32, s32, f32, s32);
extern s32 BtlMember_GetActiveIndex(BtlMgrChr *);
extern void Port_TagTestCheck(s32, s32);
extern s32 Port_TagRulesTest(void);
extern void Port_TagRulesTrace(s32, s32, s32, s32);
extern s32 TagCpuRevive_Helper(s32), TagCpuRevive_Holding(s32), TagCpuRevive_AskCandidate(s32, s32 *);
extern s32 TagCpuRevive_SendCandidate(s32, s32 *), TagCpuRevive_Note(s32, s32 *), TagRevive_Nearby(s32);
extern f32 BtlCharApi_GetHeight(s32), sqrtf(f32), sinf(f32), cosf(f32);
extern s32 StgCol_TraceSegment(void *), StgCol_GetHitPos(Vec4 *);

static s32 tick, phase, phaseTick, hpBefore, inject;
/* Moves a fighter the way the game's own placements do (BtlChar_Place: pose, object and its output position
   together). Writing only the pose (as this fixture once did) is undone by the next step of any fighter that is
   not frozen: the object's position wins. y < -1e8: keep the current height. */
extern void BtlChar_Place(BtlMgrChr *, Vec4 *, Vec4 *, s32);
extern s32 BtlStage_FindZoneNear(s32, Vec4 *);
static void put(s32 actor, f32 x, f32 y, f32 z, s32 freeze) {
    BtlMgrChr *c = BtlChar_Get(actor);
    BtlMovePose *p = (BtlMovePose *)&c->pose;
    Vec4 pos = p->pos, rot = p->rot;
    pos.x = x;
    pos.z = z;
    if (y > -1.0e8f) pos.y = y;
    pos.w = 1;
    BtlChar_Place(c, &pos, &rot, BtlStage_FindZoneNear(-1, &pos));
    p->speed = p->fallSpeed = 0;
    c->freeze = freeze;
    c->freezeNext = 0;
}
static void place(s32 actor, f32 x, f32 z, s32 freeze) { put(actor, x, -2.0e8f, z, freeze); }
/* the same, turned to face +z (yaw 0) or -z (yaw pi): an attack only connects in front of its fighter */
static void place_facing(s32 actor, f32 x, f32 z, f32 yaw) {
    BtlMovePose *p = (BtlMovePose *)&BtlChar_Get(actor)->pose;
    p->rot.y = yaw;
    put(actor, x, -2.0e8f, z, 0);
}
static s32 allyFree;
static s32 climb; /* mode 9: the CPU teammate flies up with its own ascend button (R1) */
/* btl_ai_mgr.c, after a held CPU's neutral input: the fixture's own presses for that CPU. */
void TagRules_TestInject(s32 actor) {
    BtlInputChr *c = (BtlInputChr *)BtlChar_Get(actor);
    if (inject && actor == 2) c->injectButtons = (phaseTick & 7) < 3 ? BTLB_RUSH : 0;
    if (climb && actor == 2) c->injectButtons |= BTLB_ASCEND;
}
s32 TagRules_TestDriving(s32 actor) {
    s32 m = Port_TagRulesTest();
    /* (tallies: team 0's CPUs keep a neutral input, standing where the fixture puts them, until one decides to go;
       the scenes 8, 9 and 13-17 hold P1's CPU teammates the same way: a helper still moves by its own input) */
    if ((m == 10 || m == 11 || m == 15 || (m >= 22 && m <= 25)) && TagTeam_Team(actor) == 0) return 1;
    if (m == 26 && (actor == 1 || actor == 2)) return 1;
    if ((m == 8 || m == 9 || (m >= 13 && m <= 17) || m == 20) && TagTeam_Team(actor) == TagTeam_Team(0)) return 1;
    if ((m == 6 || m == 7) && (actor == 2 || (actor == 1 && !allyFree) || (actor == 3 && allyFree))) return 1;
    return inject && actor == 2;
}
static void next(void) { phase++; phaseTick = 0; }

/* Scripted controller presses: Pad_Update (src/sys/pad.c) ORs these into the controller's own reading before it
   derives held / pressed / the game buttons, so the game sees exactly what a player pressing them gives. */
static u32 padBits[4], padTap[4];
static s32 padLeft[4];
u32 TagRules_TestPad(s32 pad) { return (u32)pad < 4 && Port_TagRulesTest() ? padBits[pad] : 0; }
static void tap(s32 pad, u32 bits, s32 frames) { padTap[pad] = bits; padLeft[pad] = frames; }
static void pad_tick(void) {
    s32 k;
    for (k = 0; k < 4; k++) {
        padBits[k] = padLeft[k] > 0 ? padTap[k] : 0;
        if (padLeft[k] > 0) padLeft[k]--;
    }
}
extern unsigned gGsFrame;
/* tagrules kind=30: a scene the pictures should show starts (what, the window's frame, a value) */
static void mark(s32 what, s32 a) { Port_TagRulesTrace(30, what, (s32)gGsFrame, a); }
static u32 button(s32 option) { return TagControl_Button(Port_TagOption(option)); }
static BtlMgrGauge *gauge(s32 actor) { return BtlMember_GetActiveGauge(BtlChar_Get(actor)); }
static void fall(s32 actor) {
    gauge(actor)->health = 0;
    BtlAct_ClearQueue(BtlChar_Get(actor));
    BtlAct_Request(BtlChar_Get(actor), 0xD8);
}
/* every fighter not on `actor`'s team: frozen far away, on a ring */
static void park_enemies(s32 actor) {
    s32 k, j = 0;
    for (k = 0; k < TagTeam_Count(); k++) {
        if (!TagTeam_IsEnemy(actor, k)) continue;
        place(k, 2600.0f + 120.0f * j, 2600.0f - 120.0f * j, 100000);
        j++;
    }
}
/* CPU teammates of `actor`, in actor order */
static s32 cpu_mates(s32 actor, s32 *out) {
    s32 k, n = 0;
    for (k = 0; k < TagTeam_Count(); k++)
        if (k != actor && !TagTeam_IsEnemy(actor, k) && TagTeam_Player(k) < 0) out[n++] = k;
    return n;
}

static void mode1(void) {
    BtlMgrChr *p1 = BtlChar_Get(0), *ally = BtlChar_Get(2);
    phaseTick++;
    switch (phase) {
    case 0: /* the rules as functions */
        Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, 0);
        Port_TagTestCheck(!TagRules_CanHarm(0, 2) && TagRules_CanHarm(0, 1) && !TagRules_CanHarm(0, 0), 5000);
        Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, 1);
        Port_TagTestCheck(TagRules_CanHarm(0, 2) && TagRules_CanHarm(2, 0) && !TagRules_CanHarm(2, 2), 5001);
        Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, 0);
        Port_TagOptionSet(TAG_OPT_CPU_LEVEL_ALLIES, 0);
        Port_TagOptionSet(TAG_OPT_CPU_LEVEL_ENEMIES, 4);
        Port_TagTestCheck(TagRules_SideLevel(1, TAG_MODE_TEAM) == -1 && TagRules_SideLevel(0, TAG_MODE_TEAM) == 3 &&
                          TagRules_SideLevel(0, TAG_MODE_GAUNTLET) == -1, 5002);
        Port_TagOptionSet(TAG_OPT_CPU_LEVEL_ENEMIES, 0);
        Port_TagOptionSet(TAG_OPT_SPECIAL_DARKEN, 0);
        StgTint_Start(0, 0, 0.2f);
        Port_TagTestCheck(!StgTint_IsOn(0), 5003);
        Port_TagOptionSet(TAG_OPT_SPECIAL_DARKEN, 1);
        StgTint_Start(0, 0, 0.2f);
        Port_TagTestCheck(StgTint_IsOn(0), 5004);
        StgTint_Start(0, 1, 0.2f);
        { /* the handicap through the real loader: the maximum of the active form is recomputed */
            BtlMgrGauge *g = BtlMember_GetActiveGauge(p1);
            s32 base;
            TagRules_SetHealth(0, 100);
            BtlMember_LoadParams(p1, BtlMember_GetActiveIndex(p1), 0, 0.0f, 0);
            base = g->healthMax;
            TagRules_SetHealth(0, 150);
            BtlMember_LoadParams(p1, BtlMember_GetActiveIndex(p1), 0, 0.0f, 0);
            Port_TagRulesTrace(10, base, g->healthMax, 150);
            Port_TagTestCheck(g->healthMax == base * 3 / 2 && TagRules_HealthMax(0, 40000) == 60000, 5005);
            TagRules_SetHealth(0, 50);
            Port_TagTestCheck(TagRules_HealthMax(0, 40000) == 20000 && TagRules_HealthMax(0, 15000) == 10000, 5006);
            TagRules_SetHealth(0, 100);
            BtlMember_LoadParams(p1, BtlMember_GetActiveIndex(p1), 0, 0.0f, 0);
            g->health = g->healthMax;
        }
        next();
        break;
    case 1: /* (friendly fire is modes 6 and 7: driven by the player's own scripted presses) */
    case 2:
        next();
        break;
        if (phaseTick == 1) {
            Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, phase == 1);
            BtlMember_GetActiveGauge(p1)->health = BtlMember_GetActiveGauge(p1)->healthMax;
            hpBefore = BtlMember_GetActiveGauge(p1)->health;
            inject = 1;
        }
        if (phaseTick <= 2) { /* (placed once: the attack must be free to move its fighter) */
            place(2, 0, -25, 0);
            place(0, 0, 0, 0);
            place(1, 0, 60, 10000);
            place(3, 3000, 3000, 10000);
        }
        if (phaseTick < 200) TagTeam_SetCpuTarget(2, 1);
        if (phaseTick % 20 == 0)
            Port_TagRulesTrace(14, phase * 1000 + ally->action, BtlMember_GetActiveGauge(p1)->health,
                               BtlMember_GetActiveGauge(BtlChar_Get(1))->health);
        if (phaseTick == 200) {
            s32 hp = BtlMember_GetActiveGauge(p1)->health;
            inject = 0;
            Port_TagRulesTrace(11, phase, hpBefore, hp);
            Port_TagTestCheck(phase == 1 ? hp < hpBefore : hp == hpBefore, 5010 + phase);
            Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, 0);
            BtlMember_GetActiveGauge(p1)->health = BtlMember_GetActiveGauge(p1)->healthMax;
            BtlMember_GetActiveGauge(ally)->health = BtlMember_GetActiveGauge(ally)->healthMax;
            next();
        }
        break;
    case 3: /* keep target: a grab's pairing is undone, the attacker switch is off */
        if (phaseTick == 1) {
            place(1, 200, 0, 10000);
            place(3, -200, 0, 10000);
            place(2, 0, 400, 10000);
            Port_TagOptionSet(TAG_OPT_KEEP_TARGET, 1);
            Port_TagOptionSet(TAG_OPT_TARGET_ATTACKER, 2);
        }
        if (phaseTick == 5) Port_TagTestCheck(TagTeam_Target(0) == 1 || TagTeam_Target(0) == 3, 5019);
        if (phaseTick == 6) { hpBefore = TagTeam_Target(0); TagTeam_GrabContact(hpBefore == 1 ? 3 : 1, 0); TagTeam_TargetHit(0, hpBefore == 1 ? 3 : 1); }
        if (phaseTick == 12) Port_TagTestCheck(TagTeam_Target(0) == hpBefore, 5020);
        if (phaseTick == 13) { Port_TagOptionSet(TAG_OPT_KEEP_TARGET, 0); TagTeam_GrabContact(hpBefore == 1 ? 3 : 1, 0); }
        if (phaseTick == 19) {
            Port_TagTestCheck(TagTeam_Target(0) == (hpBefore == 1 ? 3 : 1), 5021);
            Port_TagOptionSet(TAG_OPT_TARGET_ATTACKER, 1);
            next();
        }
        break;
    case 4: /* taunt: Select alone from standing plays action 0x43; a new press stands up again */
        if (phaseTick == 1) { Port_TagOptionSet(TAG_OPT_TAUNT_BUTTON, 1); BtlAct_ClearQueue(p1); BtlAct_Request(p1, 0xB); }
        if (phaseTick == 10) gPad[0].held |= PAD_SELECT;
        if (phaseTick == 13) Port_TagTestCheck(p1->action == 0x43, 5030);
        if (phaseTick == 16) gPad[0].held |= PAD_CIRCLE;
        if (phaseTick == 19) {
            Port_TagTestCheck(p1->action != 0x43, 5031);
            Port_TagOptionSet(TAG_OPT_TAUNT_BUTTON, 0);
            next();
        }
        break;
    case 5: /* CPU revive: the CPU teammate dashes to the fallen player and revives it */
        if (phaseTick == 1) {
            Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 1);
            Port_TagOptionSet(TAG_OPT_REVIVE, 1);
            place(1, 3000, 0, 100000);
            place(3, -3000, 0, 100000);
            place(2, 0, 300, 0);
            place(0, 0, 0, 0);
            BtlMember_GetActiveGauge(ally)->blast = BtlMember_GetActiveGauge(ally)->blastMax;
            BtlMember_GetActiveGauge(ally)->health = BtlMember_GetActiveGauge(ally)->healthMax;
            BtlMember_GetActiveGauge(p1)->health = 0;
            BtlAct_ClearQueue(p1);
            BtlAct_Request(p1, 0xD8);
        }
        if (phaseTick > 1 && phaseTick < 600) {
            place(1, 3000, 0, 100000);
            place(3, -3000, 0, 100000);
            if (TagCpuRevive_Helper(0) == 2 && !hpBefore) { hpBefore = phaseTick; Port_TagRulesTrace(12, phaseTick, 0, 0); }
            if (BtlMember_GetActiveGauge(p1)->health > 0) {
                Port_TagRulesTrace(13, phaseTick, BtlMember_GetActiveGauge(p1)->health, BtlMember_GetActiveGauge(ally)->blast);
                Port_TagTestCheck(hpBefore > 0, 5040);
                Port_TagTestCheck(BtlMember_GetActiveGauge(ally)->blast <=
                                  BtlMember_GetActiveGauge(ally)->blastMax - Port_TagOption(TAG_OPT_REVIVE_STOCKS) * 100000 + 2000, 5041);
                Port_TagTestCheck(1, 99);
                phase = 99;
            }
        }
        if (phaseTick == 600) Port_TagTestCheck(0, 5042);
        break;
    }
}
static void pictures(s32 rich) {
    BtlMgrChr *ally = BtlChar_Get(2), *p1 = BtlChar_Get(0);
    place(1, 400, 300, 100000);
    place(3, -400, 300, 100000);
    place(2, 0, 30, 100000);
    place(0, 0, 0, 0);
    BtlMember_GetActiveGauge(ally)->health = 0;
    BtlMember_GetActiveGauge(p1)->blast = rich ? BtlMember_GetActiveGauge(p1)->blastMax : 100000;
    if (tick == 30) { BtlAct_ClearQueue(ally); BtlAct_Request(ally, 0xD8); }
}
/* 4 / 5: a Royal Rumble of the demo roster (CPU only): one standing fighter is knocked out every 1.5 s (credited
   to another standing fighter) until the match ends; port/tests/tag_rules_runtime.py --case rumble reads the
   traces (page=70..73). Mode 5 runs with ring-outs only: a knocked-out fighter must get up again 4 s later. */
static void rumble(s32 stun) {
    s32 i, victim = -1, by = -1;
    if (tick % 45) return;
    for (i = 0; i < TagTeam_Count(); i++) if (TagTeam_IsAlive(i)) { if (victim < 0) victim = i; else if (by < 0) by = i; }
    if (victim < 0 || by < 0) return; /* (the last one standing is the winner: it is not knocked out) */
    TagRumble_Damage(victim, by);
    if (stun && phase == 0) { phase = 1; hpBefore = victim; phaseTick = tick; }
    BtlMember_GetActiveGauge(BtlChar_Get(victim))->health = 0;
}
/* ---- scenes of the F9a / F12 proofs (port/tests/tag_rules_runtime.py --case ff|send|split|teams|revive-clips) ---- */

/* 6 / 7: friendly fire on / off, real hits.
   Ki blasts (ticks 30-200): P1's own scripted Triangle presses at enemy 1 with its CPU teammate (actor 2, holding still)
   standing in between: the teammate must lose health with friendly fire on and none with it off.
   Melee (ticks 230-400): enemy 1 attacks P1's CPU teammate (actor 2, holding still) with its own AI while its own
   teammate (enemy 3, holding still) stands beside that target in reach: with friendly fire on enemy 1's hits must
   also take health from enemy 3, with it off none. (Scripted Square presses, from a player's pad or a CPU's injected
   input, and requested punches never connected in this scene, on anyone: see the notes. The AI's own attacks do.)
   kind=11 a=kind(2 blast, 1 melee) b=before c=after (actor 2 for blasts, actor 3 for melee). */
static void friendly_fire(s32 mode) {
    BtlMgrGauge *victim = gauge(tick < 215 ? 2 : 3);
    if (tick == 30) {
        Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, mode == 6);
        place_facing(0, 0, 0, 0.0f); /* P1 faces its target, the teammate and the enemy face P1 */
        place_facing(2, 0, 22, 3.14159265f);
        place_facing(1, 0, 50, 3.14159265f); /* (not frozen: a frozen fighter is never reached by an attack) */
        place(3, 3000, 3000, 100000);
        mark(40, 0);
    }
    if (tick == 230) {
        place_facing(0, -300, 0, 0.0f);
        place_facing(2, 0, 0, 0.0f);
        place_facing(3, 0, 7, 0.0f); /* between the attacker and its target, in the way of its hits */
        place_facing(1, 0, 40, 3.14159265f);
        allyFree = 1;
        mark(41, 0);
    }
    if (tick == 30 || tick == 230) {
        s32 k;
        for (k = 0; k < 4; k++) gauge(k)->health = gauge(k)->healthMax;
        gauge(0)->ki = gauge(0)->kiMax;
        hpBefore = victim->health;
    }
    if (tick==200) {
        Port_TagTestCheck(TagTeam_Target(0)==1 && TagTeam_HudTarget(0)==1, 5040+mode);
        Port_TagTestCheck(TagTeam_CameraActor(0)==0 && !TagTeam_Paired(0), 5050+mode);
    }
    if (tick == 231) TagTeam_SetCpuTarget(1, 2); /* (once: setting it every frame keeps resetting the AI's plan) */
    if (tick == 400) { mark(42, 0); allyFree = 0; }
    if (tick > 30 && tick < 200 && tick % 12 == 1) { tap(0, PAD_TRIANGLE, 3); gauge(0)->ki = gauge(0)->kiMax; }
    if (tick > 30 && tick < 400 && tick % 15 == 0) {
        Port_TagRulesTrace(15, BtlChar_Get(1)->action * 1000 + TagTeam_Target(1), victim->health, gauge(2)->health);
        Port_TagRulesTrace(14, tick, gauge(1)->health, gauge(2)->health);
    }
    if (tick == 200 || tick == 400) {
        s32 kind = tick == 200 ? 2 : 1;
        Port_TagRulesTrace(11, kind, hpBefore, victim->health);
        Port_TagTestCheck(mode == 6 ? victim->health < hpBefore : victim->health == hpBefore, (kind == 1 ? 5010 : 5020) + mode);
        if (kind == 1) { Port_TagTestCheck(gauge(2)->health < gauge(2)->healthMax, 5030 + mode); Port_TagTestCheck(1, 99); }
    }
}

/* Stage geometry for the revival clips: the floor height under a point, and whether rock stands between two points. */
static s32 ground(f32 x, f32 z, f32 near, f32 *y) {
    struct { Vec4 a, b; } __attribute__((aligned(16))) seg;
    Vec4 hit;
    seg.a.x = seg.b.x = x; seg.a.z = seg.b.z = z; seg.a.w = seg.b.w = 1;
    seg.a.y = near - 3000; seg.b.y = near + 3000; /* (y grows downwards: from high above to far below) */
    if (!StgCol_TraceSegment(&seg) || !StgCol_GetHitPos(&hit)) return 0;
    *y = hit.y;
    return 1;
}
static s32 blocked(f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    struct { Vec4 a, b; } __attribute__((aligned(16))) seg;
    seg.a.x = x0; seg.a.y = y0; seg.a.z = z0; seg.a.w = 1;
    seg.b.x = x1; seg.b.y = y1; seg.b.z = z1; seg.b.w = 1;
    return StgCol_TraceSegment(&seg);
}
/* 16: a body and a helper on the floor with rock between them at chest height; 17: a body on high ground (at least
   80 units above the floor) and a helper on the floor below it. Searches the stage around the middle. */
static s32 find_scene(s32 mode, f32 floorY, f32 chest, Vec4 *body, Vec4 *helper) {
    static const f32 c16[16] = {1, .924f, .707f, .383f, 0, -.383f, -.707f, -.924f, -1, -.924f, -.707f, -.383f, 0, .383f, .707f, .924f};
    s32 i, j, d, k;
    f32 bestTop = 1.0e9f;
    for (k = 0; k <= 24; k++) for (i = -k; i <= k; i++) for (j = -k; j <= k; j++) {
        f32 bx = 75.0f * i, bz = 75.0f * j, by;
        if ((i < 0 ? -i : i) != k && (j < 0 ? -j : j) != k) continue; /* (ring k only: from the middle outwards) */
        if (!ground(bx, bz, floorY, &by)) continue;
        if (mode != 17 && (by - floorY > 8 || floorY - by > 8)) continue;
        if (mode == 17 && floorY - by < 80) continue;
        for (d = 0; d < 16; d++) {
            f32 r = mode == 16 ? 220.0f : mode == 17 ? 180.0f : 400.0f, hx = bx + r * c16[d], hz = bz + r * c16[(d + 4) & 15], hy;
            if (!ground(hx, hz, floorY, &hy) || hy - floorY > 8 || floorY - hy > 8) continue;
            if (mode != 17) { /* 16: rock in between; 8, 9: a clear line (also at twice the chest height) */
                if (blocked(bx, by - chest, bz, hx, hy - chest, hz) != (mode == 16)) continue;
                if (mode != 16 && blocked(bx, by - 4 * chest, bz, hx, hy - 4 * chest, hz)) continue;
                body->x = bx; body->y = by; body->z = bz; helper->x = hx; helper->y = hy; helper->z = hz;
                return 1;
            }
            if (by < bestTop) {
                bestTop = by;
                body->x = bx; body->y = by; body->z = bz; helper->x = hx; helper->y = hy; helper->z = hz;
            }
        }
    }
    return mode == 17 && bestTop < 1.0e9f;
}
/* (the search runs from the middle outwards: a scene near the start positions) */
static s32 find_near(s32 mode, f32 floorY, f32 chest, Vec4 *body, Vec4 *helper) {
    return find_scene(mode, floorY, chest, body, helper);
}
/* 8 / 9 / 16 / 17: P1 falls; its CPU teammate (actor 2) goes by itself ("Often") and revives it, moving by its own
   input: 8 on level ground 400 units away with a clear line; 9 from high above (it first flies up with its own R1);
   16 with a rock slope in between; 17 with the body on high ground. Scenes are searched on the stage (find_scene). Enemies far away and frozen. kind=16 a=tick b=helper action c=helper,
   kind=18 a=tick b=flat distance c=height difference (positive = helper above the body), kind=17 the height check. */
static s32 fallTick;
static void revive_clip(s32 mode) {
    BtlMgrChr *p1 = BtlChar_Get(0), *ally = BtlChar_Get(2);
    BtlMovePose *a = (BtlMovePose *)&ally->pose, *b = (BtlMovePose *)&p1->pose;
    if (tick == 30) {
        Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 0); /* nobody goes before the scene is set */
        Port_TagOptionSet(TAG_OPT_REVIVE, 1);
        place(0, 0, 0, 0);
        place(2, 0, 400, 0);
        fallTick = 60;
        {
            Vec4 body, helper;
            f32 chest = BtlCharApi_GetHeight(ally->objId) * 0.5f;
            s32 ok;
            if (mode == 16) {
                /* the start of the earlier "level" scene: the body at the middle, the helper 400 units away, with the
                   slope of a rock between them (the helper used to stop against it and give up) */
                f32 gy;
                body = b->pos; helper = a->pos;
                body.x = body.z = 0; helper.x = 0; helper.z = 400;
                ok = ground(0, 0, b->pos.y, &gy) && ground(0, 400, b->pos.y, &helper.y);
                body.y = gy;
                Port_TagRulesTrace(19, 16, blocked(0, gy - chest, 0, 0, helper.y - chest, 400), (s32)(gy - helper.y));
            } else ok = find_near(mode, b->pos.y, chest, &body, &helper);
            Port_TagRulesTrace(19, ok, (s32)body.x * 100000 + (s32)body.z, (s32)((b->pos.y - body.y) * 10));
            Port_TagRulesTrace(19, (s32)(chest * 10), (s32)helper.x * 100000 + (s32)helper.z, (s32)helper.y);
            if (!ok) { Port_TagTestCheck(0, 5040 + mode); Port_TagTestCheck(1, 99); phase = 99; return; }
            put(0, body.x, body.y, body.z, 0);
            put(2, helper.x, helper.y, helper.z, 0);
        }
        if (mode == 9) {
            /* what the earlier fixture did: write a height. kind=17 shows whether the fighter keeps it */
            a->pos.y = b->pos.y - 120;
            BtlChar_PoseToObj(ally, 1);
            fallTick = 0;
        }
        gauge(2)->blast = gauge(2)->blastMax;
        phase = 0;
    }
    if (tick <= 30 || phase == 99) return;
    park_enemies(0);
    if (mode == 9 && tick <= 42) Port_TagRulesTrace(17, tick, (s32)(b->pos.y - a->pos.y), ally->action);
    if (mode == 9 && tick == 45) climb = 1; /* the game's own flight: hold R1 */
    if (mode == 9 && climb) {
        if (tick % 10 == 0) Port_TagRulesTrace(17, tick, (s32)(b->pos.y - a->pos.y), ally->action);
        if (b->pos.y - a->pos.y > 120 || tick > 200) { climb = 0; fallTick = tick + 20; }
    }
    if (fallTick && tick == fallTick) {
        fall(0);
        Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 2);
        mark(1, (s32)(b->pos.y - a->pos.y));
    }
    if (!fallTick || tick < fallTick) return;
    if (tick % 10 == 0) {
        f32 x = a->pos.x - b->pos.x, z = a->pos.z - b->pos.z;
        Port_TagRulesTrace(16, tick, ally->action, TagCpuRevive_Helper(0));
        Port_TagRulesTrace(18, tick, (s32)sqrtf(x * x + z * z), (s32)(b->pos.y - a->pos.y));
    }
    if (phase == 0 && TagCpuRevive_Helper(0) == 2) { phase = 1; mark(2, tick); }
    if (phase <= 1 && gauge(0)->health > 0) {
        phase = 2;
        mark(3, tick);
        Port_TagRulesTrace(13, tick, gauge(0)->health, gauge(2)->blast);
        Port_TagTestCheck(1, 5040 + mode);
        phaseTick = tick;
    }
    if (phase == 2 && tick == phaseTick + 60) { Port_TagTestCheck(1, 99); phase = 99; }
    if (phase < 2 && tick == fallTick + 900) { Port_TagTestCheck(0, 5040 + mode); Port_TagTestCheck(1, 99); phase = 99; }
}

/* 13: "send a teammate" (F12c) as a player does it, roster 4,4 with P1: a CPU teammate falls 500 units away; P1 selects
   it with the target button (taps, as a player cycles targets); with no able CPU teammate there is no prompt and the
   send button answers "No teammate can revive right now"; then two CPU teammates become able (350 and 900 units from
   the body): the nearer one is offered, the button sends it and it revives the body. */
static s32 sc[8], scCount;
static void send_scene(void) {
    s32 body, cand, k, note, who = -1;
    if (tick == 30) {
        scCount = cpu_mates(0, sc);
        Port_TagRulesTrace(31, scCount, sc[0], scCount >= 3 ? sc[1] * 100 + sc[2] : -1);
        if (scCount < 3) { Port_TagTestCheck(0, 5069); Port_TagTestCheck(1, 99); phase = 99; return; }
        Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 0);
        Port_TagOptionSet(TAG_OPT_REVIVE, 1);
        place(0, 0, 0, 0);
        place(sc[0], 0, 500, 0);
        place(sc[1], 350, 500, 0);
        place(sc[2], -900, 500, 0);
        fall(sc[0]);
        gauge(sc[1])->blast = gauge(sc[2])->blast = 0; /* unable: no blast stocks */
        phase = 0; phaseTick = 0;
    }
    if (tick <= 30 || phase == 99) return;
    park_enemies(0);
    if (phase < 2) gauge(sc[1])->blast = gauge(sc[2])->blast = 0;
    phaseTick++;
    body = sc[0];
    switch (phase) {
    case 0:
        if (TagTeam_Target(0) == body) { mark(10, body); next(); break; }
        if (phaseTick % 12 == 1) tap(0, button(TAG_OPT_TARGET_BUTTON), 3);
        if (phaseTick % 12 == 6) Port_TagRulesTrace(32, 0, TagTeam_Target(0), phaseTick);
        if (phaseTick > 300) { Port_TagTestCheck(0, 5069); Port_TagTestCheck(1, 99); phase = 99; }
        break;
    case 1:
        cand = TagCpuRevive_SendCandidate(0, &k);
        if (phaseTick == 2) {
            s32 q;
            extern f32 TagRevive_Radius(void);
            for (q = 0; q < TagTeam_Count(); q++) {
                Vec4 p = ((BtlMovePose *)&BtlChar_Get(q)->pose)->pos;
                Port_TagRulesTrace(39, q * 1000 + (s32)TagRevive_Radius(), (s32)p.x * 100000 + (s32)p.z, (s32)(BtlCharApi_GetHeight(BtlChar_Get(q)->objId) * 10));
            }
            Port_TagRulesTrace(32, 1, cand, k);
            Port_TagTestCheck(cand < 0 && k == body, 5070);
        }
        if (phaseTick == 90) tap(0, button(TAG_OPT_REVIVE_SEND_BUTTON), 3);
        if (phaseTick == 96) {
            note = TagCpuRevive_Note(0, &who);
            Port_TagRulesTrace(32, 11, note, who);
            Port_TagTestCheck(note == 3 && TagTeam_Target(0) == body, 5071);
            mark(11, note);
        }
        if (phaseTick == 200) { gauge(sc[1])->blast = gauge(sc[1])->blastMax; gauge(sc[2])->blast = gauge(sc[2])->blastMax; next(); }
        break;
    case 2:
        cand = TagCpuRevive_SendCandidate(0, &k);
        if (phaseTick == 2) {
            Port_TagRulesTrace(32, 2, cand, k);
            Port_TagTestCheck(cand == sc[1] && k == body, 5072);
            mark(12, cand);
        }
        if (phaseTick == 120) tap(0, button(TAG_OPT_REVIVE_SEND_BUTTON), 3);
        if (phaseTick == 126) {
            note = TagCpuRevive_Note(0, &who);
            Port_TagRulesTrace(32, 12, note, who);
            Port_TagTestCheck(note == 1 && who == sc[1] && TagCpuRevive_Helper(body) == sc[1], 5073);
            mark(13, who);
        }
        if (phaseTick > 126 && phaseTick % 15 == 0) {
            Vec4 f = ((BtlMovePose *)&BtlChar_Get(sc[2])->pose)->pos;
            /* the farther CPU stays where it was */
            Port_TagRulesTrace(33, phaseTick, BtlChar_Get(sc[1])->action, (s32)(f.x + 900) * 1000 + (s32)(f.z - 500));
        }
        if (phaseTick > 126 && gauge(body)->health > 0) {
            mark(14, phaseTick);
            Port_TagTestCheck(1, 5074);
            next();
        }
        if (phaseTick == 126 + 900) { Port_TagTestCheck(0, 5074); Port_TagTestCheck(1, 99); phase = 99; }
        break;
    case 3:
        if (phaseTick == 90) { Port_TagTestCheck(1, 99); phase = 99; }
        break;
    }
}

/* 14: split screen, two local players on one team (BT3_TAG_PLAY=2, BT3_TAG_COOP) and a CPU teammate. P2 falls next to
   P1, who has no blast stocks (its own revival prompt shows, in red); P1 selects P2's body with the target button
   (the "send" prompt names the CPU); P2, down, watches the CPU (the "ask" prompt and the takeover prompt in its own
   view) and presses its ask button on its own controller: the CPU comes and revives P2. Works with BT3_TAG_TEAMS
   too (then P1 and P2 must share a team). */
static s32 splitP2, splitCpu;
static void split_scene(void) {
    s32 body = -1, cand, note, who = -1;
    if (tick == 30) {
        s32 mates[10];
        splitP2 = TagTeam_ControlActor(1);
        splitCpu = cpu_mates(0, mates) > 0 ? mates[0] : -1;
        Port_TagRulesTrace(34, splitP2, splitCpu,
                           TagTeam_ViewCount() * 100 + ((u32)splitP2 < 10u ? TagTeam_Team(splitP2) * 10 : 90) + TagTeam_Team(0));
        if ((u32)splitP2 >= (u32)TagTeam_Count() || splitCpu < 0 || TagTeam_IsEnemy(0, splitP2)) {
            Port_TagTestCheck(0, 5079); Port_TagTestCheck(1, 99); phase = 99; return;
        }
        Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 0);
        Port_TagOptionSet(TAG_OPT_REVIVE, 1);
        place(0, 0, 0, 0);
        place(splitP2, 0, 30, 0);
        place(splitCpu, 300, 250, 0);
        fall(splitP2);
        gauge(splitCpu)->blast = gauge(splitCpu)->blastMax;
        phase = 0; phaseTick = 0;
    }
    if (tick <= 30 || phase == 99) return;
    park_enemies(0);
    gauge(0)->blast = 0; /* P1 cannot pay for the revival itself */
    phaseTick++;
    switch (phase) {
    case 0:
        if (TagTeam_Target(0) == splitP2) { mark(20, splitP2); next(); break; }
        if (phaseTick % 12 == 1) tap(0, button(TAG_OPT_TARGET_BUTTON), 3);
        if (phaseTick > 300) { Port_TagTestCheck(0, 5079); Port_TagTestCheck(1, 99); phase = 99; }
        break;
    case 1:
        cand = TagCpuRevive_AskCandidate(1, &body);
        /* P2 changes the watched fighter with its own target button until it watches the CPU teammate */
        if (cand < 0 && phaseTick % 20 == 1 && phaseTick < 200) tap(1, button(TAG_OPT_TARGET_BUTTON), 3);
        if (phaseTick % 30 == 2) {
            s32 sb, sh = TagCpuRevive_SendCandidate(0, &sb);
            Port_TagRulesTrace(35, cand * 100 + body, sh * 100 + sb, TagTeam_ViewActor(1) * 100 + TagRevive_Nearby(0));
        }
        if (phaseTick == 210) {
            s32 sb, sh = TagCpuRevive_SendCandidate(0, &sb);
            Port_TagTestCheck(cand == splitCpu && body == splitP2, 5080);
            Port_TagTestCheck(sh == splitCpu && sb == splitP2, 5081);
            mark(21, cand);
        }
        /* (mode 20: P1 sends the CPU instead, while it stands in the revival range without the stocks) */
        if (phaseTick == 330) {
            if (Port_TagRulesTest() == 20) tap(0, button(TAG_OPT_REVIVE_SEND_BUTTON), 3);
            else tap(1, button(TAG_OPT_REVIVE_ASK_BUTTON), 3);
        }
        if (phaseTick == 336) {
            note = TagCpuRevive_Note(Port_TagRulesTest() == 20 ? 0 : 1, &who);
            Port_TagRulesTrace(36, note, who, TagCpuRevive_Helper(splitP2));
            Port_TagTestCheck(note == 1 && who == splitCpu && TagCpuRevive_Helper(splitP2) == splitCpu, 5082);
            mark(22, who);
            next();
        }
        break;
    case 2:
        if (gauge(splitP2)->health > 0) { mark(23, phaseTick); Port_TagTestCheck(1, 5083); next(); }
        if (phaseTick == 900) { Port_TagTestCheck(0, 5083); Port_TagTestCheck(1, 99); phase = 99; }
        break;
    case 3:
        if (phaseTick == 60) { Port_TagTestCheck(1, 99); phase = 99; }
        break;
    }
}

/* 15: three to five teams (BT3_TAG_TEAMS), CPU only, "CPU Revives On Its Own" = Often: team 0's two fighters stand
   near the middle, every other team is frozen far away. Team 0's first fighter falls, then (after it is up) the
   second: each time the other one must decide by itself (kind=6 c>=10000) and revive it. */
static s32 tm[2], tmFalls;
static Vec4 tmBody, tmHelper;
static s32 find_scene(s32, f32, f32, Vec4 *, Vec4 *);
static void teams_scene(void) {
    s32 k, n = 0;
    if (tick == 30) {
        for (k = 0; k < TagTeam_Count() && n < 2; k++) if (TagTeam_Team(k) == 0) tm[n++] = k;
        Port_TagRulesTrace(37, n, tm[0], tm[1]);
        Port_TagOptionSet(TAG_OPT_REVIVE, 1);
        Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 2);
        { /* a clear stretch of floor near the middle (the middle of some stages is a rock) */
            BtlMovePose *q = (BtlMovePose *)&BtlChar_Get(tm[0])->pose;
            s32 ok = find_scene(8, q->pos.y, BtlCharApi_GetHeight(BtlChar_Get(tm[0])->objId) * 0.5f, &tmBody, &tmHelper);
            Port_TagRulesTrace(19, ok, (s32)tmBody.x * 100000 + (s32)tmBody.z, (s32)tmHelper.x * 100000 + (s32)tmHelper.z);
            if (!ok) { tmBody = q->pos; tmHelper = q->pos; tmHelper.x += 250; }
        }
        tmFalls = 0; phase = 0; phaseTick = tick;
    }
    if (tick <= 30 || phase == 99) return;
    park_enemies(tm[0]);
    /* (standing: full blast stocks and health, so the one just revived, back with a quarter, may go next) */
    for (k = 0; k < 2; k++) if (gauge(tm[k])->health > 0) { gauge(tm[k])->blast = gauge(tm[k])->blastMax; gauge(tm[k])->health = gauge(tm[k])->healthMax; }
    if (phase == 0 && tick == phaseTick + 25) {
        put(tm[tmFalls], tmBody.x, tmBody.y, tmBody.z, 0);
        put(tm[1 - tmFalls], tmHelper.x, tmHelper.y, tmHelper.z, 0);
    }
    if (phase == 0 && tick >= phaseTick + 30) {
        fall(tm[tmFalls]);
        Port_TagRulesTrace(20, tmFalls, tm[tmFalls], tick);
        phase = 1; phaseTick = tick;
    }
    if (phase == 1 && gauge(tm[tmFalls])->health > 0) {
        Port_TagRulesTrace(38, tmFalls, tm[tmFalls], tick - phaseTick);
        Port_TagTestCheck(1, 5090 + tmFalls);
        tmFalls++;
        phase = 0; phaseTick = tick + 60;
        if (tmFalls == 2) { Port_TagTestCheck(1, 99); phase = 99; }
    }
    if (phase == 1 && tick == phaseTick + 900) { Port_TagTestCheck(0, 5090 + tmFalls); Port_TagTestCheck(1, 99); phase = 99; }
}

/* 21: CPU level per side in a live match (roster 3,3, one player; levels from the settings file): every fighter's
   member level and the level its AI runs with. kind=40 a=actor b=team*10+(player>=0) c=member level*1000+AI level. */
/* 31 / 32 (integration live runs, dev/live_menu.py team): a menu-started team match that reaches its result
   screen: from 30 s on, one standing fighter of the teams other than P1's falls every 3 s. 32 also: at 10 s the
   tag meters of P1's team fill (a CPU starts a tag attack by itself) and at 13 s one of P1's CPU teammates falls
   (Revive by CPU Teammates can send another). kind=41 a=actor b=tick c=what (1 enemy down, 2 ally down, 3 meters). */
static void live_scene(s32 mode) {
    extern void TagAttack_TestFill(s32);
    extern s32 TagBalance_Damage(void *, s32, s32, s32);
    s32 i, me = TagTeam_ControlActor(0);
    if (me < 0) me = 0;
    if (mode == 32 && tick == 300)
        for (i = 0; i < TagTeam_Count(); i++)
            if (!TagTeam_IsEnemy(me, i)) { TagAttack_TestFill(i); Port_TagRulesTrace(41, i, tick, 3); }
    if (mode == 32 && tick == 390)
        for (i = 0; i < TagTeam_Count(); i++)
            if (i != me && !TagTeam_IsEnemy(me, i) && TagTeam_IsAlive(i) && TagTeam_Player(i) < 0) {
                fall(i); Port_TagRulesTrace(41, i, tick, 2); break;
            }
    if (tick >= 900 && tick % 90 == 0)
        for (i = 0; i < TagTeam_Count(); i++)
            if (TagTeam_IsEnemy(me, i) && TagTeam_IsAlive(i)) { TagBalance_Damage(BtlChar_Get(i), 2000000, 0x40, me); Port_TagRulesTrace(41, i, tick, 1); break; }
}
static void level_scene(void) {
    extern BtlMgrMember *BtlMember_GetActive(BtlMgrChr *);
    extern s32 BtlAiMgr_GetLevel(s32);
    s32 i;
    if (tick != 60 && tick != 300) return;
    for (i = 0; i < TagTeam_Count(); i++)
        Port_TagRulesTrace(40, i, TagTeam_Team(i) * 10 + (TagTeam_Player(i) >= 0),
                           BtlMember_GetActive(BtlChar_Get(i))->cpuLevel * 1000 + BtlAiMgr_GetLevel(i));
    if (tick == 300) Port_TagTestCheck(1, 99);
}

/* 22-25: tally of "CPU Revives On Its Own" (22 Sometimes / level 0, 23 Sometimes / top level, 24 Often / level 0,
   25 Often / top level), CPU only, BT3_TAG_TEAMS=5,4,1 with no time limit: the other teams are frozen far away. Team 0
   (five CPUs) stands on clear floor; 24 times one of them falls at the same spot and the four others are put at
   150 / 400 / 900 / 1300 units from it, with 100 / 60 / 40 % health (rotating per fall, so every helper sees every
   distance and health). kind=20 a=fall b=body c=tick; kind=22 a=fall*10+helper b=distance c=health %; kind=23
   a=fall b=helper c=frames from the fall to its decision; kind=24 a=fall b=frames to the revival (-1: none in 20 s);
   the rolls are the source's kind=6 (helper, body, chance per thousand, +10000 when it went). */
static Vec4 tyBase;
static s32 tyBody = -1, tyFall, tyFalls, tyNext, tyDecided, tyPct[10];
static void tally2_scene(s32 mode) {
    static const f32 dist[4] = {150, 400, 900, 1300};
    static const s32 pct[3] = {100, 60, 40};
    extern s32 CpuLevel_FromSetting(u32);
    extern BtlMgrMember *BtlMember_GetActive(BtlMgrChr *);
    s32 i, k, mates[10], n = 0;
    for (i = 0; i < TagTeam_Count(); i++) if (TagTeam_Team(i) == 0) mates[n++] = i;
    if (tick == 30) {
        Vec4 h;
        BtlMovePose *q = (BtlMovePose *)&BtlChar_Get(mates[0])->pose;
        Port_TagOptionSet(TAG_OPT_REVIVE, 1);
        Port_TagOptionSet(TAG_OPT_CPU_REVIVE, mode >= 24 ? 2 : 1);
        for (i = 0; i < n; i++) BtlMember_GetActive(BtlChar_Get(mates[i]))->cpuLevel = CpuLevel_FromSetting(mode & 1 ? 4 : 0);
        if (!find_scene(8, q->pos.y, BtlCharApi_GetHeight(BtlChar_Get(mates[0])->objId) * 0.5f, &tyBase, &h)) tyBase = q->pos;
        Port_TagRulesTrace(37, n, (s32)tyBase.x, (s32)tyBase.z);
        tyNext = 60;
    }
    if (tick < 30 || phase == 99) return;
    for (i = 0, k = 0; i < TagTeam_Count(); i++)
        if (TagTeam_Team(i) != 0) { place(i, tyBase.x + 2600 + 150 * k, tyBase.z + 2600, 100000); k++; }
    for (i = 0; i < n; i++) {
        BtlMgrGauge *g = gauge(mates[i]);
        if (mates[i] == tyBody || g->health <= 0) continue;
        g->blast = g->blastMax;
        g->health = g->healthMax * (tyPct[i] ? tyPct[i] : 100) / 100;
    }
    if (tyBody >= 0) {
        s32 helper = TagCpuRevive_Helper(tyBody);
        if (!tyDecided && helper >= 0) { tyDecided = 1; Port_TagRulesTrace(23, tyFall, helper, tick - tyFalls); }
        if (gauge(tyBody)->health > 0 || tick - tyFalls > 600) {
            Port_TagRulesTrace(24, tyFall, gauge(tyBody)->health > 0 ? tick - tyFalls : -1, 0);
            if (gauge(tyBody)->health <= 0) { /* nobody came: stand it up for the next fall */
                gauge(tyBody)->health = gauge(tyBody)->healthMax;
                BtlAct_ClearQueue(BtlChar_Get(tyBody)); BtlAct_Request(BtlChar_Get(tyBody), 0xB);
            }
            tyBody = -1; tyFall++; tyNext = tick + 120;
            if (tyFall >= 24) { Port_TagTestCheck(1, 99); phase = 99; }
        }
        return;
    }
    if (tick == tyNext - 20) { /* the scene of the next fall */
        s32 body = mates[tyFall % n], j = 0;
        put(body, tyBase.x, -2.0e8f, tyBase.z, 0);
        for (i = 0; i < n; i++) {
            f32 a;
            if (mates[i] == body) { tyPct[i] = 100; continue; }
            a = 1.5708f * j;
            k = (j + tyFall) & 3;
            place(mates[i], tyBase.x + dist[k] * sinf(a), tyBase.z + dist[k] * cosf(a), 0);
            tyPct[i] = pct[(j + tyFall) % 3];
            Port_TagRulesTrace(22, tyFall * 10 + mates[i], (s32)dist[k], tyPct[i]);
            j++;
        }
    }
    if (tick == tyNext) {
        tyBody = mates[tyFall % n];
        fall(tyBody);
        tyFalls = tick; tyDecided = 0;
        Port_TagRulesTrace(20, tyFall, tyBody, tick);
    }
}

/* 26: a player's own melee on a teammate (friendly fire on): P1 faces +z with enemy 1 (its target, holding still)
   touching distance in front and its CPU teammate (actor 2, holding still) beside that enemy, also in front of P1 and
   touching. P1 presses Square (its controller). kind=26 a=tick b=enemy health c=teammate health, kind=27 a=tick b=P1
   action c=distance to the teammate; check 5100 = the teammate lost health, 5101 = the enemy did. */
static void player_melee(void) {
    if (tick == 30) {
        Port_TagOptionSet(TAG_OPT_FRIENDLY_FIRE, 1);
        place_facing(0, 0, 0, 0.0f);
        place_facing(1, 0, 14, 3.14159265f);
        place_facing(2, 7, 12, 3.14159265f);
        place(3, 3000, 3000, 100000);
        gauge(1)->health = gauge(1)->healthMax;
        gauge(2)->health = gauge(2)->healthMax;
        while (TagTeam_Target(0) != 1) TagTeam_CycleTarget(0);
    }
    if (tick > 30 && tick < 300 && tick % 8 == 1) tap(0, PAD_SQUARE, 2);
    if (tick > 30 && tick % 15 == 0) {
        Vec4 a = ((BtlMovePose *)&BtlChar_Get(0)->pose)->pos, b = ((BtlMovePose *)&BtlChar_Get(2)->pose)->pos;
        Port_TagRulesTrace(26, tick, gauge(1)->health, gauge(2)->health);
        Port_TagRulesTrace(27, tick, BtlChar_Get(0)->action * 100 + TagTeam_Target(0), (s32)sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)));
    }
    if (tick == 320) {
        Port_TagRulesTrace(28, gauge(1)->healthMax - gauge(1)->health, gauge(2)->healthMax - gauge(2)->health, 0);
        if (gauge(1)->health < gauge(1)->healthMax) Port_TagTestCheck(1, 5101);
        Port_TagTestCheck(gauge(2)->health < gauge(2)->healthMax, 5100);
        Port_TagTestCheck(1, 99);
    }
}

void TagRules_TestTick(void) {
    s32 mode = Port_TagRulesTest();
    if (!mode) return;
    pad_tick();
    if (!TagTeam_Active() || !BtlSeq_IsFighting() || (Battle_GetWork()->flags & BATTLE_FLAG_PAUSE)) return;
    tick++;
    if (tick < 30) return;
    if (mode == 1 && phase < 99) mode1();
    if (mode == 2 || mode == 3) pictures(mode == 3);
    if (mode == 6 || mode == 7) friendly_fire(mode);
    if (mode == 8 || mode == 9 || mode == 16 || mode == 17) revive_clip(mode);
    if (mode == 13) send_scene();
    if (mode == 14 || mode == 20) split_scene();
    if (mode == 15) teams_scene();
    if (mode == 21) level_scene();
    if (mode == 31 || mode == 32) live_scene(mode);
    if (mode >= 22 && mode <= 25) tally2_scene(mode);
    if (mode == 26) player_melee();
    if (mode == 10 || mode == 11) {
        /* F12a tallies (CPU only, 5 v 5, enemies far away and frozen): team 0's CPUs at level 0 (10) or 4 (11);
           every 8 s one standing fighter of team 0 falls, 12 times. tagrules kind=6 traces every roll (chance in
           thousandths; +10000 = it went), kind=13 below each revival. */
        static s32 falls, lastFall;
        s32 i, k;
        extern s32 CpuLevel_FromSetting(u32);
        extern BtlMgrMember *BtlMember_GetActive(BtlMgrChr *);
        if (tick == 30) {
            Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 1);
            Port_TagOptionSet(TAG_OPT_REVIVE, 1);
            for (i = 0; i < TagTeam_Count(); i++) {
                if (TagTeam_Team(i) == 0) BtlMember_GetActive(BtlChar_Get(i))->cpuLevel = CpuLevel_FromSetting(mode == 10 ? 0 : 4);
            }
        }
        for (i = 0, k = 0; i < TagTeam_Count(); i++) if (TagTeam_Team(i) == 1) place(i, 2500 + 300 * k++, 2500, 100000);
        /* (team 0 would chase the frozen enemies across the map and fall beside them, where nobody may go: keep the
           standing ones that are not helping on a ring around the middle) */
        if (tick % 60 == 0) for (i = 0, k = 0; i < TagTeam_Count(); i++)
            if (TagTeam_Team(i) == 0 && TagTeam_IsAlive(i) && !TagCpuRevive_Holding(i)) { place(i, 250.0f * (k % 3) - 250, 200.0f * (k / 3), 0); k++; }
        for (i = 0; i < TagTeam_Count(); i++) {
            BtlMgrGauge *g = BtlMember_GetActiveGauge(BtlChar_Get(i));
            if (TagTeam_Team(i) == 0 && g->health > 0) { if (g->health < g->healthMax) g->health = g->healthMax; g->blast = g->blastMax; }
        }
        s32 standingTeam = 0;
        for (i = 0; i < TagTeam_Count(); i++) if (TagTeam_Team(i) == 0 && TagTeam_IsAlive(i)) standingTeam++;
        if (falls < 12 && tick >= 60 && tick - lastFall >= 100 && standingTeam >= 2) {
            for (k = 0; k < TagTeam_Count(); k++) {
                i = (falls * 2 + k * 2) % TagTeam_Count();
                if (TagTeam_Team(i) == 0 && TagTeam_IsAlive(i) && !TagCpuRevive_Holding(i)) break;
            }
            if (k < TagTeam_Count()) {
                BtlMember_GetActiveGauge(BtlChar_Get(i))->health = 0;
                BtlAct_ClearQueue(BtlChar_Get(i)); BtlAct_Request(BtlChar_Get(i), 0xD8);
                Port_TagRulesTrace(20, falls, i, tick);
                falls++; lastFall = tick;
            }
        }
        if (falls >= 12 && tick - lastFall >= 300) Port_TagTestCheck(1, 99);
    }
    if (mode == 12) {
        /* F12b: P1 falls next to nothing; it watches its CPU teammate and presses the ask button: that CPU must
           travel over and revive it. */
        BtlMgrChr *p1 = BtlChar_Get(0);
        s32 body;
        if (tick == 30) {
            Port_TagOptionSet(TAG_OPT_CPU_REVIVE, 0);
            Port_TagOptionSet(TAG_OPT_REVIVE, 1);
            place(1, 3000, 0, 100000); place(3, -3000, 0, 100000);
            place(0, 0, 0, 0); place(2, 0, 500, 0);
            BtlMember_GetActiveGauge(BtlChar_Get(2))->blast = BtlMember_GetActiveGauge(BtlChar_Get(2))->blastMax;
            BtlMember_GetActiveGauge(p1)->health = 0;
            BtlAct_ClearQueue(p1); BtlAct_Request(p1, 0xD8);
        }
        if (tick > 30 && tick < 900) {
            place(1, 3000, 0, 100000); place(3, -3000, 0, 100000);
            if (phase == 0 && TagCpuRevive_AskCandidate(0, &body) == 2) {
                gPad[0].pressed |= TagControl_Button(Port_TagOption(TAG_OPT_REVIVE_ASK_BUTTON));
                phase = 1; Port_TagRulesTrace(21, tick, 2, body);
            }
            if (phase == 1 && BtlMember_GetActiveGauge(p1)->health > 0) { phase = 2; Port_TagTestCheck(1, 5060); Port_TagTestCheck(1, 99); }
        }
        if (tick == 900) Port_TagTestCheck(phase == 2, 5060);
    }
    if (mode == 4) rumble(0);
    if (mode == 5) {
        if (phase == 1 && tick == phaseTick + 125) {
            Port_TagTestCheck(BtlMember_GetActiveGauge(BtlChar_Get(hpBefore))->health > 0, 5050); /* stunned, back up */
            phase = 2;
        }
        rumble(1);
    }
}
#endif

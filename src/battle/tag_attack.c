/* Tag team attacks. A fighter with a full tag meter presses Charge Ki +
 * Triangle + Left; a teammate with a full meter who targets the same enemy
 * answers with the same input within five seconds (a CPU teammate answers by
 * itself). The starter dashes in; when the dash connects the three fighters
 * play one attack plan (tag_plan.h): their own animation banks, plan roots,
 * a private camera, cues for sparks, sounds, beams and the damage. Everything
 * runs on the real fighters; the plan owns them from the dash until the
 * hand-back, and nobody else can touch them meanwhile. Available in local and online
 * team matches. */
#include "common.h"
#include "battle/tag_attack.h"
#include "battle/tag_plan.h"
#include "battle/tag_team.h"
#include "battle/tag_options.h"
#include "battle/tag_fusion.h"
#include "battle/tag_assist.h"
#include "battle/tag_clash.h"
#include "battle/tag_session.h"
#include "battle/tag_lobby.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/bobj_a.h"
#include "battle/btl_seq.h"
#include "battle/btl_cam.h"
#include "battle/eft_h.h"
#include "battle/tag_assist_profiles.h"
#include "battle/tag_attack_clips.h"
#include "tag_beam_colors.inc"
#include "sys/pad.h"

typedef struct StgGroundHitView { f32 x, y, z; u8 rest[0x24]; } StgGroundHitView;
#include <string.h>
extern void *Port_TagAlloc(s32);
extern s32 File_UpdateRequests(void);
extern s32 BtlRes_Request(s32, s32, s32, s32), BtlObj_Create(s32, void *, s32), BtlObj_Destroy(s32);
extern void *BtlRes_GetSlot(s32);
extern void BtlRes_Free(s32);
extern BobjObj *BtlObj_Get(s32);
extern void BtlObjXf_Update(BobjObj *), BtlObjPose_CalcMatrices(BobjObj *), BtlObj_UpdateChains(BobjObj *);
extern void Quat_FromEuler(Quat *, Vec4 *);
extern s32 PortGame_Model(s32, s32, s32), PortGame_Animation(s32);
extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern BobjObj *BtlChar_GetObj(BtlMgrChr *);
extern s32 BtlChar_IsFrozen(BtlMgrChr *), BtlChar_TestFlag(BtlMgrChr *, s32);
extern void BtlChar_SetHeldFlag(BtlMgrChr *, s32), BtlChar_ClearFlag(BtlMgrChr *, s32);
extern void BtlChar_SetFxBit(BtlMgrChr *, s32), BtlChar_PoseToObj(BtlMgrChr *, s32);
extern void BtlAnim_Play(BtlMgrChr *, s32, f32), BtlAnim_AdvanceLoop(BtlMgrChr *, s32);
extern s32 BtlAnim_AdvanceThen(BtlMgrChr *, s32, f32, s32), BtlAnim_GetId(BtlMgrChr *);
extern u32 BtlAnim_GetFlags(s32);
extern void BtlAct_ClearQueue(BtlMgrChr *), BtlAct_Request(BtlMgrChr *, s32);
extern void BtlAct_SetQueue(BtlMgrChr *, u32, s32);
extern s32 BtlParam_GetDashSound(BtlMgrChr *), BtlSuper_GetType(BtlMgrChr *, s32), BtlSuper_GetHitDirKind(BtlMgrChr *, s32);
extern void BtlCharSnd_PlayCommon(BtlMgrChr *, s32), BtlCharSnd_PlayVoice(BtlMgrChr *, s32);
extern void BtlCharSnd_CalcVolPan(Vec4 *, s32 *, s32 *, f32, f32);
extern void BtlCharSnd_PlayOwn(BtlMgrChr *, s32);
extern s32 BtlSuper_GetFlags(BtlMgrChr *, s32), BtlOpp_GetParamWord0(BtlMgrChr *);
extern void Voice_PlayCharaEx(s32, s32, s32, s32, s32);
extern s32 Voice_IsStopped(s32);
extern void Voice_Stop(s32);
extern void BtlObj_SetSubState(BobjObj *, s32, s32), BtlObj_SetEyeFrame(BobjObj *, s32);
extern u32 BtlInput_GetKeyMask(BtlMgrChr *, s32);
extern BobjPart *BtlObj_GetNode(BobjObj *, s32);
extern void BtlCharApi_GetNodePos(s32, s32, Vec4 *);
extern f32 BtlCharApi_GetHeight(s32);
extern void BtlCharApi_GetNodeMtx(s32, s32, Mtx44 *);
extern void Mtx_StoreIdentity(Mtx44 *);
extern void Quat_FromMtx(Quat *, Mtx44 *);
extern void Quat_Mul(Quat *, Quat *, Quat *);
extern s32 BtlCharApi_GetChara(s32), BtlCharApi_IsInRushSequence(s32), BtlCharApi_IsChanging(s32);
extern s32 BtlStage_ProbeGround(s32, Vec4 *, StgGroundHitView *);
extern f32 BtlStage_GetInnerRadius(void), BtlStage_GetTop(void);
extern f32 sinf(f32), cosf(f32), atan2f(f32, f32), sqrtf(f32);
extern s32 TagBalance_Damage(void *, s32, s32, s32);
extern EftHSlot *EftShot_GetSlot(s32, s32);
extern void EftShot_CreateSlotTask(s32, s32), EftShot_Start(EftHStartArg *), EftShot_SetCharPool(s32);
extern s32 EftShot_GetCurSlot(s32), BtlPool_GetCurrent(void);
extern void EftShot_SetCurSlot(s32, s32), BtlPool_SetCurrent(s32), BtlTask_Kill(EftHTask *);
extern s32 EftImpact_SpawnHit(void *), EftImpact_SpawnHitScaled(void *, f32), EftImpact_SpawnBlast(void *, f32, f32);
extern f32 BtlScene_GetCharScale(s32);
extern s32 BtlKiBlast_GetTypeOf(BtlMgrChr *, u32), BtlKiBlast_GetUnk3Of(BtlMgrChr *, u32);
extern f32 BtlKiBlast_GetUnk28Of(BtlMgrChr *, u32), BtlKiBlast_GetUnk2COf(BtlMgrChr *, u32);
extern void *EftChar_GetList(s32, s32);
typedef struct TagKiBlastArg {
    Vec4 dir;
    s16 srcId, objId, node, unk16, kind;
    u8 type, unk1B;
    s16 life, unk1E;
    f32 speed, turn, radius, unk2C;
    s32 level, unk34, canHit, unk3C;
    u8 unk40[0x10];
} __attribute__((aligned(16))) TagKiBlastArg;
extern void EftKiBlast_Fire(TagKiBlastArg);
extern s32 ScrWarp_Spawn(s32, Vec4 *, f32, f32, f32, f32, f32);
extern s32 Port_TagAttackTest(void), Port_TagAttackTestValue(s32);
extern void Port_TagAttackTrace(s32, s32, s32, s32, s32);
extern void TagAttack_TestTick(s32);

#define CAP PORT_FIGHTER_CAPACITY
#define HZ 30
#define OFFER_TICKS (5 * HZ)
#define BUFFER_TICKS 7
#define DASH_TICKS (8 * HZ)
#define DASH_SPEED 14.0f
#define DASH_REACH 1000.0f
#define CONTACT 13.0f
#define PI 3.14159265f
#define DEG (PI / 180.0f)
/* Native damage flags: ultimate-class, exact, no combo scaling, no animation halving; nonlethal until the end.
   The damage settings (tag_attack_damage.c) add "no defense" unless damage goes by the enemy's toughness, and
   give each attack its own amount. */
extern s32 TagAttackDamage_Flags(void), TagAttackDamage_Budget(const char *plan);
#define HIT_FLAGS (0x02000582 | TagAttackDamage_Flags())
#define FINAL_FLAGS ((HIT_FLAGS & ~0x400) | 8)

typedef struct ImpactArg { Vec4 pos, dir; s32 id, objId, unk28, unk2C; } ImpactArg;
enum { PH_NONE, PH_OFFER, PH_DASH, PH_PLAY };
enum { EV_OFFER = 1, EV_ACCEPT, EV_DASH, EV_MISS, EV_START, EV_CUE, EV_DONE, EV_CANCEL, EV_DAMAGE, EV_REFUSE };

typedef struct Fit { f32 fromX, fromZ, toX, toZ; s32 start, contact, relStart, relEnd; f32 fromY, toY; } Fit;
typedef struct Role {
    s32 actor, seg, anim, hidden, hadHidden, beam, beamSlot, borrowed, beamFire, beamStarted, faceSet, talkUntil;
    s32 sndCue, sndSent;  /* beam sounds: the beam cue they were played for (index + 1), 1 charge / 2 fire sent */
    s32 hold;             /* the hold clip (1100..1114) the segment plays, else 0 */
    s32 nelson;           /* the nelson clip (1200 holder, 1210 victim) the segment plays, else 0 */
    s32 sphereBeam;       /* the sphere is drawn with a straight-beam pack (smaller per unit) */
    s32 limbsFrame, hasAttach;
    f32 attachOff[3];
    f32 wantYaw;          /* the yaw pose_role set this update (reasserted in TagAttack_HeadMode) */
    s32 weaponBit, weaponOrig, weaponOut;   /* weapon user: object flag that draws the weapon, its value at the start */
    s32 yawFixes;
    f32 holdFrame;        /* its phase frame this update */
    s32 lookOn;           /* head turned toward a plan target this update */
    s32 bad;              /* the segment's clip was replaced (it threw the body away) */
    f32 groundLift;       /* how far ground_guard lifted the body this update */
    f32 lookW, lookYaw, lookPitch, lookYawPrev;   /* head tracking: weight, smoothed angles, last facing */
    f32 frontOff;         /* the turn that puts the pose's visible front on the root's facing (beam_facing) */
    f32 chestRel;         /* chest front relative to the root's facing, smoothed (head tracking reference) */
    f32 hist[7][2];       /* last 7 frames: chest and face azimuth relative to the root's facing */
    s32 histN, faceCal;
    f32 faceLocal[3], faceBias;     /* the face direction in the head node's frame (calibrated on the first scene frame) */
    TagPlanClip clip;
    u32 hitMask;
    Fit fit;
    f32 snap[3];          /* the contact shift of its last hit tick (contact_snap), eased out after it */
    s32 snapT;            /* that hit tick */
    s32 snapFrame;        /* the update its contact shift was measured in */
    f32 snapDown;         /* how far that shift took it down */
    s32 posedFrame, earlyFrame;   /* the update it was last posed in; posed early by a striker's contact */
} Role;
typedef struct Scene {
    s32 phase, plan, initiator, acceptor, victim, age, step, wall, tick, hold, cue, frame, ranFrame;
    u32 handbackMask;
    s32 frozen;           /* this update is a hitstop picture (the plan clock held): no clip blend moves on */
    s32 startHp, budget, paid, sacPaid, weight, sacrifice, startBuffer, swapColours;
    s32 galickStream;
    s32 second;           /* the call was Charge Ki + Triangle + Right (the pair's second attack) */
    s32 fusionChara, fusionRes, fusionObj, fusionActive, fusionWait, fusionLeadHadHid, fusionPartHadHid;
    s32 nelsonHasShift;
    f32 nelsonShift[3];   /* baked full-nelson holder root shift kept across the hold and fall */
    u32 sphereBlast[8];   /* cue indices handled natively by EftKiBlast_Fire */
    u32 sphereTried[8];   /* 3-key sphere cues already checked at launch key */
    Vec4 anchor;
    f32 yaw, ca, sa, scale, lift;
    Role role[TAG_ROLES];
    s32 shakeAt[4], shakeLen[4]; f32 shakeAmp[4];
    s32 flashAt, flashLen; u8 flashRgb[3]; f32 flashPeak;
} Scene;

static Scene sc;
static s32 meter[CAP], chordHeld[CAP], chordRetry[CAP], buffered[CAP], frameNo, rng = 12345, cameraFrames, clipFails, clipLoads;
static s32 chordDir[CAP], bufferedDir[CAP];     /* 1 Left, 2 Right */
static s32 refuseTicks[CAP], refuseWho[CAP];     /* a refused call's line on the HUD: -1 the caller, else the teammate */
static s32 viewFrames[CAP], sharedFrames;   /* test counters: scene camera frames per view's fighter, shared */
#define HANDBACK_VIEWS 45   /* (fixture: views measured after a hand-back, per visible view; handback_probe) */
static s32 handbackLeft, handbackViews;
static f32 handbackEye = 1e9f, handbackSight = 1e9f;
static EftShotParam borrowedParams[TAG_ROLES];
static const s16 nonKiBT3[] = {55, 56, 57, 60, 69, 70, 150, 157, 158};

static s32 option(s32 id) { return Port_TagOption(id); }
static void trace(s32 event, s32 a, s32 b, s32 c);
static s32 full_ticks(void) { return option(TAG_OPT_TAG_ATTACK_SECONDS) * HZ; }
static s32 rand_n(s32 n) { rng = (u32)rng * 1103515245u + 12345u; return (s32)((u32)rng >> 16) % (n > 0 ? n : 1); }
static BtlMovePose *pose_of(s32 actor) { return (BtlMovePose *)&BtlChar_Get(actor)->pose; }
static s32 chara_of(s32 actor) { BtlMgrChr *c = BtlChar_Get(actor); return c->members[c->curMember].chara; }
static s32 alive(s32 actor) {
    return (u32)actor < (u32)TagTeam_Count() && TagTeam_IsAlive(actor) &&
           !BtlChar_TestFlag(BtlChar_Get(actor), 7) && !TagFusion_Hidden(actor);
}
static s32 giant(s32 actor) {
    BobjObj *obj = BtlChar_GetObj(BtlChar_Get(actor));
    return obj && obj->mdl.param && ((u8 *)obj->mdl.param)[2] == 4;
}
extern s32 TagNet_Active(void);
static s32 available(void) {
    return TagTeam_Active() && option(TAG_OPT_TAG_ATTACKS) && !TagLobby_Practice() &&
           TagSession_Mode() != TAG_MODE_FREE_FOR_ALL;
}
s32 TagAttack_Active(void) { return sc.phase >= PH_DASH; }
s32 TagAttack_IsPlaying(void) { return sc.phase == PH_PLAY; }
static s32 tagKiBlastFiring;
s32 TagAttack_AllowKiBlast(void) { return tagKiBlastFiring; }

/* ---- who may take part ---------------------------------------------------------------------------------- */

static s32 has_anim(s32 actor, s32 anim) {
    BobjObj *obj = BtlChar_GetObj(BtlChar_Get(actor));
    u32 size;
    if (!obj || anim < 0 || anim >= BOBJ_ANIM_MAX || !obj->mdl.anims[anim]) return 0;
    size = *(u32 *)obj->mdl.anims[anim];
    return size >= 32 && size <= 49152;
}
/* The reviewed beam technique slot (as the beam assist chooses it), or -1. */
static s32 beam_slot(s32 actor) {
    BtlMgrChr *c = BtlChar_Get(actor);
    s32 slot, chara = chara_of(actor);
    s32 reviewed = PortGame_IsBT4() ? ((u32)chara < 250 ? tagAssistBT4OwnSlot[chara] : -2)
                                    : ((u32)chara < 161 ? tagAssistOwnSlot[chara] : -2);
    if (chara == 22 || chara == 23) {
        /* Piccolo (Early: slot 4, End: slot 2 on BT4 / slot 3 on BT3): Special Beam Cannon (with spiral rings), else slot 2 */
        s32 sbc = chara == 22 ? 4 : (PortGame_IsBT4() ? 2 : 3);
        EftHSlot *fx = EftShot_GetSlot(actor, sbc);
        reviewed = fx && fx->pack && fx->param && fx->param->type == 0 && BtlSuper_GetHitDirKind(c, sbc) != 1 &&
                   BtlSuper_GetHitDirKind(c, sbc) != 9 ? sbc : 2;
    }
    if (reviewed == -1) return -1;
    for (slot = 2; slot <= 4; slot++) {
        EftHSlot *fx = EftShot_GetSlot(actor, slot);
        s32 kind = BtlSuper_GetType(c, slot);
        if ((reviewed >= 2 ? slot == reviewed : kind == 2) && BtlSuper_GetHitDirKind(c, slot) != 1 &&
            BtlSuper_GetHitDirKind(c, slot) != 9 && fx && fx->pack && fx->param && fx->param->type == 0)
            return slot;
    }
    return -1;
}
/* The firing clip of the fighter's own beam block, 364 (the generic clash stance), or -1. */
static s32 beam_fire_clip(s32 actor) {
    s32 slot = beam_slot(actor);
    if (slot >= 2 && has_anim(actor, 196 + 34 * slot) && has_anim(actor, 196 + 34 * slot - 2) &&
        !(BtlAnim_GetFlags(196 + 34 * slot) & 0x20000000)) return 196 + 34 * slot;
    if (has_anim(actor, 0x16C) && !(BtlAnim_GetFlags(0x16C) & 0x20000000)) return 0x16C;
    return -1;
}
static s32 rush_only(s32 actor) {
    BtlMgrChr *c = BtlChar_Get(actor);
    s32 slot, kind;
    for (slot = 2; slot <= 4; slot++) {
        kind = BtlSuper_GetType(c, slot);
        if (kind != 4 && kind != 5 && kind != 6 && kind != 8) return 0;
    }
    return 1;
}
static s32 is_ki(s32 actor) {
    s32 i, chara = chara_of(actor);
    if (!PortGame_IsBT4())
        for (i = 0; i < (s32)(sizeof(nonKiBT3) / sizeof(nonKiBT3[0])); i++) if (chara == nonKiBT3[i]) return 0;
    if (rush_only(actor)) return 0;
    return beam_fire_clip(actor) >= 0;   /* no usable beam pose: the melee role */
}
/* May fill its meter and take part at all. */
static s32 eligible(s32 actor) {
    return alive(actor) && !giant(actor) && !TagLobby_Hidden(actor) && !BtlCharApi_IsChanging(BattleSide_GetObjId(actor));
}
static s32 team_has_partner(s32 actor) {
    s32 i;
    for (i = 0; i < TagTeam_Count(); i++) if (i != actor && !TagTeam_IsEnemy(actor, i) && eligible(i)) return 1;
    return 0;
}
static s32 meter_full(s32 actor) { return meter[actor] >= full_ticks(); }
static s32 busy(s32 actor) {
    BtlMgrChr *c = BtlChar_Get(actor);
    return BtlChar_IsFrozen(c) || BtlClash_Opponent(actor) >= 0 || TagTeam_Paired(actor) || TagAssist_Active(actor) ||
           TagFusion_Requester(actor) >= 0 || BtlCharApi_IsInRushSequence(c->objId);
}
/* The native moments a rush may start from: neutral, moving, or charging past its entry. */
static s32 rush_window(s32 actor) {
    BtlMgrChr *c = BtlChar_Get(actor);
    s32 a = c->action;
    if (busy(actor)) return 0;
    return a == 11 || a == 13 || a == 14 || (a == 55 && BtlAnim_GetId(c) != 54);
}
static f32 distance(s32 a, s32 b) {
    Vec4 p = pose_of(a)->pos, q = pose_of(b)->pos;
    f32 x = p.x - q.x, y = p.y - q.y, z = p.z - q.z;
    return sqrtf(x * x + y * y + z * z);
}
static s32 victim_action_ok(s32 a) {
    return (a >= 11 && a <= 179) || a == 189 || (a >= 192 && a <= 204) || (a >= 206 && a <= 209) ||
           (a >= 211 && a <= 214) || a == 223 || a == 224;
}
static s32 victim_ok(s32 initiator, s32 victim) {
    if ((u32)victim >= (u32)TagTeam_Count() || !TagTeam_IsEnemy(initiator, victim) || !eligible(victim)) return 0;
    if (busy(victim) || !victim_action_ok(BtlChar_Get(victim)->action)) return 0;
    return distance(initiator, victim) <= DASH_REACH;
}
/* Tag attack cost (setting tag_attack_cost): besides the meter each of the two fighters pays nothing, 1 or 2 blast
   stocks, or 2 ki bars, when the dash connects. A call needs the caller and a teammate who can both pay. */
#define STOCK_UNIT 100000
#define KI_BAR 20000
static s32 cost_kind(void) { s32 k = option(TAG_OPT_TAG_ATTACK_COST); return k < 0 || k > 3 ? 0 : k; }
static s32 cost_need(void) { static const s8 n[4] = {0, 1, 2, 2}; return n[cost_kind()]; }
static s32 cost_have(s32 actor) {
    BtlMgrGauge *g = BtlMember_GetActiveGauge(BtlChar_Get(actor));
    return cost_kind() == 3 ? g->ki / KI_BAR : g->blast / STOCK_UNIT;
}
static s32 can_pay(s32 actor) { return cost_kind() == 0 || cost_have(actor) >= cost_need(); }
static void pay_cost(s32 actor) {
    BtlMgrGauge *g = BtlMember_GetActiveGauge(BtlChar_Get(actor));
    s32 due = cost_need() * (cost_kind() == 3 ? KI_BAR : STOCK_UNIT);
    if (cost_kind() == 0) return;
    if (cost_kind() == 3) g->ki -= due < g->ki ? due : g->ki;   /* whatever it still has (no refusal after the dash) */
    else g->blast -= due < g->blast ? due : g->blast;
    trace(EV_CUE, 600, actor, cost_kind() == 3 ? g->ki : g->blast);
}
static s32 can_accept(s32 actor, s32 initiator, s32 victim) {
    (void)victim;
    /* CPU Tag Attacks Off: a CPU teammate never answers (a player still does) */
    if (!TagOption_CpuAnswers(option(TAG_OPT_TAG_ATTACK_CPU)) && TagTeam_InputPlayer(actor) < 0) return 0;
    return actor != initiator && !TagTeam_IsEnemy(actor, initiator) && eligible(actor) && meter_full(actor) &&
           !busy(actor) && !TagTeam_IsEnemy(actor, initiator) && can_pay(actor);
}
/* A teammate who could answer a call of `actor` (full meter and the cost), or -1. */
static s32 joiner(s32 actor) {
    s32 i;
    for (i = 0; i < TagTeam_Count(); i++) if (can_accept(i, actor, TagTeam_Target(actor))) return i;
    return -1;
}
static s32 can_start(s32 actor) {
    return eligible(actor) && meter_full(actor) && rush_window(actor) && victim_ok(actor, TagTeam_Target(actor)) &&
           can_pay(actor) && (cost_kind() == 0 || joiner(actor) >= 0);
}
s32 TagAttack_Participant(s32 actor) {
    s32 r;
    if (sc.phase < PH_DASH) return 0;
    for (r = 0; r < TAG_ROLES; r++) if (sc.role[r].actor == actor) return 1;
    return 0;
}
/* The game's own voice lines of the cast stay silent from the dash to the hand-back: the technique calls its
   animations raise (a partner's "Light Grenade" in a Double Finish, Kid Trunks' call during the fusion dance) and
   its ki blast and dash shouts. The plan places every line of the scene (play_line plays through
   BtlCharSnd_PlayVoice / Voice_PlayCharaEx, which are not held). Asked by BtlChar_PlayVoice (lines of kind 15 and
   up) and BtlCharSnd_PlayTechSounds (the call lines only, never the technique's sounds). */
s32 TagAttack_MutesVoice(s32 actor) { return TagAttack_Participant(actor); }

/* ---- meters and input ---------------------------------------------------------------------------------- */

/* The tag chord: Charge Ki + Triangle + Left (1), or + Right (2) with the second-attack setting on; Right is only
   taken with a full meter and a teammate who could join, else it stays the native super. */
static s32 second_input(void) { return option(TAG_OPT_TAG_ATTACK_SECOND) != 0; }
static s32 chord(s32 actor) {
    s32 player = TagTeam_InputPlayer(actor);
    BtlMgrChr *c = BtlChar_Get(actor);
    u32 held, charge, tri;
    s32 left, right;
    f32 sx, sy;
    if (player < 0 || player >= PAD_COUNT) return 0;
    held = gPad[player].held;
    charge = BtlInput_GetKeyMask(c, 5);
    tri = BtlInput_GetKeyMask(c, 3);
    sx = gPad[player].left[0]; sy = gPad[player].left[1];
    left = (held & PAD_LEFT) || (sx < -0.5f && sx * sx > sy * sy);
    right = (held & PAD_RIGHT) || (sx > 0.5f && sx * sx > sy * sy);
    if (!(charge && tri && (held & charge) && (held & tri))) return 0;
    if (left) return 1;
    if (right && second_input() && meter_full(actor) && team_has_partner(actor)) return 2;
    return 0;
}
/* Charge Ki held without Triangle: the caller's hint names both attacks (HUD). */
static s32 charge_only(s32 actor) {
    s32 player = TagTeam_InputPlayer(actor);
    BtlMgrChr *c = BtlChar_Get(actor);
    u32 charge, tri;
    if (player < 0 || player >= PAD_COUNT) return 0;
    charge = BtlInput_GetKeyMask(c, 5); tri = BtlInput_GetKeyMask(c, 3);
    return charge && (gPad[player].held & charge) && !(gPad[player].held & tri);
}
u32 TagAttack_InputMask(s32 actor, u32 held) {
    extern u32 TagChase_InputMask(s32);
    BtlMgrChr *c;
    u32 chase = TagChase_InputMask(actor);   /* Cross and Triangle of a running team chase's two fighters */
    (void)held;
    if (!available() || (u32)actor >= (u32)TagTeam_Count() || !chordHeld[actor]) return chase;
    c = BtlChar_Get(actor);
    /* The chord never reaches the native Charge + Triangle special. */
    return chase | BtlInput_GetKeyMask(c, 3) | (chordDir[actor] == 2 ? PAD_RIGHT : PAD_LEFT);
}
/* The team chase (tag_chase.c) pays from and adds to the tag meter: a full meter's ticks, a fighter's ticks. */
s32 TagAttack_MeterFullTicks(void) { return full_ticks(); }
s32 TagAttack_MeterTicks(s32 actor) { return (u32)actor < (u32)CAP ? meter[actor] : 0; }
void TagAttack_SetMeterTicks(s32 actor, s32 ticks) { if ((u32)actor < (u32)CAP) meter[actor] = ticks < 0 ? 0 : ticks; }
s32 TagAttack_Meter(s32 actor) {
    s32 n = full_ticks();
    if ((u32)actor >= (u32)CAP || n <= 0) return 0;
    return meter[actor] >= n ? 1000 : meter[actor] * 1000 / n;
}
/* HUD: the cost (kind 0 none, 1 stocks, 2 ki bars; units needed and owned), a refused call's line, the hint of
   both attacks while Charge Ki is held, and the attack an offer calls. */
void TagAttack_HudInfo(s32 actor, s32 *out) {
    s32 k = cost_kind(), mate, l, r, a, b;
    out[0] = k == 0 ? 0 : k == 3 ? 2 : 1; out[1] = cost_need(); out[2] = (u32)actor < (u32)TagTeam_Count() ? cost_have(actor) : 0;
    out[3] = (u32)actor < (u32)CAP ? refuseTicks[actor] : 0;
    out[4] = out[3] > 0 ? (refuseWho[actor] >= 0 ? chara_of(refuseWho[actor]) : -1) : -1;
    out[5] = out[6] = out[7] = out[8] = out[9] = -1;
    if (!available() || (u32)actor >= (u32)TagTeam_Count()) return;
    if (second_input() && sc.phase == PH_NONE && TagTeam_InputPlayer(actor) >= 0 && meter_full(actor) &&
        team_has_partner(actor) && charge_only(actor)) {
        mate = joiner(actor);
        if (mate < 0) for (mate = 0; mate < TagTeam_Count(); mate++) if (mate != actor && !TagTeam_IsEnemy(actor, mate) && eligible(mate)) break;
        if (mate < TagTeam_Count()) {
            l = choose_plan_dir(actor, mate, 0, &a, &b); r = choose_plan_dir(actor, mate, 1, &a, &b);
            out[5] = l; out[6] = r;
        }
    }
    if (sc.phase == PH_OFFER && actor != sc.initiator && !TagTeam_IsEnemy(actor, sc.initiator))
        out[7] = choose_plan_dir(sc.initiator, actor, sc.second, &a, &b);
    if (sc.phase == PH_OFFER && actor == sc.initiator && (mate = joiner(actor)) >= 0) {
        out[8] = choose_plan_dir(actor, mate, sc.second, &a, &b);   /* the caller: whom it calls, for what */
        out[9] = chara_of(mate);
    }
}
const char *TagAttack_PlanTitle(s32 plan) { return (u32)plan < (u32)TagPlan_Count() ? tagPlans[plan].title : ""; }
s32 TagAttack_Offer(s32 actor) {
    if (sc.phase != PH_OFFER || actor == sc.initiator || (u32)actor >= (u32)TagTeam_Count() ||
        TagTeam_IsEnemy(actor, sc.initiator)) return -1;
    return sc.initiator;
}

static void reset_network_rush(void);
/* Keep the mash independent of low-health idles and of the scene, which
   is gone by the first native fall update. Each body owns its own counter. */
typedef struct TagDown {
    s32 pending, ticks, member, chara, hp;
} TagDown;
static TagDown down[CAP];

s32 TagAttack_Down(s32 actor) {
    return (u32)actor < (u32)CAP && down[actor].ticks > 0;
}

/* First update returns the landing/fall action. Later updates let the
   normal fall, ground impact, mash and timed get-up handlers run. */
s32 TagAttack_Recovery(s32 actor, s32 action, s32 remaining) {
    TagDown *d;
    BtlMgrChr *c;
    s32 request;
    if (!TagAttack_Down(actor)) return 0;
    d = &down[actor];
    c = BtlChar_Get(actor);
    request = d->pending;
    d->pending = 0;
    if (!alive(actor) || c->curMember != d->member || chara_of(actor) != d->chara ||
        BtlMember_GetActiveGauge(c)->health < d->hp || --d->ticks <= 0 ||
        (!request && (remaining <= 0 || (action != 0xCD && (action < 0xD8 || action > 0xDE))))) {
        d->ticks = 0;
        return 0;
    }
    d->hp = BtlMember_GetActiveGauge(c)->health;
    return request ? request : 1;
}

void TagAttack_Reset(void) {
    memset(down, 0, sizeof(down));
    /* Every peer starts on the same clock regardless of prior local fights, practice or rematches. */
    if (TagNet_Active()) {
        frameNo = 0; rng = 12345;
        memset(chordDir, 0, sizeof(chordDir));
        memset(bufferedDir, 0, sizeof(bufferedDir));
        memset(refuseTicks, 0, sizeof(refuseTicks));
        memset(refuseWho, 0, sizeof(refuseWho));
        reset_network_rush();
    }
    memset(&sc, 0, sizeof(sc));
    memset(meter, 0, sizeof(meter));
    memset(chordHeld, 0, sizeof(chordHeld));
    memset(chordRetry, 0, sizeof(chordRetry));
    memset(buffered, 0, sizeof(buffered));
    sc.initiator = sc.acceptor = sc.victim = -1;
    sc.fusionChara = sc.fusionRes = sc.fusionObj = -1;
    sc.role[0].actor = sc.role[1].actor = sc.role[2].actor = -1;
    TagClips_Reset();
}

static u8 *fusionCharaWork;
static void set_obj_active(BobjObj *o, s32 v) { if (o) *(s32 *)((u8 *)o + 8) = v; }
static BobjObj *role_obj(s32 ri) {
    if (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0) return BtlObj_Get(sc.fusionObj);
    return BtlChar_GetObj(BtlChar_Get(sc.role[ri].actor));
}
static s32 role_obj_id(s32 ri) {
    if (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0) return sc.fusionObj;
    return BattleSide_GetObjId(sc.role[ri].actor);
}
static s32 role_chara(s32 ri) {
    if (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionChara >= 0) return sc.fusionChara;
    return chara_of(sc.role[ri].actor);
}
static s32 actor_obj_id(s32 actor) {
    if (sc.fusionActive && sc.fusionObj >= 0 && actor == sc.role[TAG_ROLE_LEAD].actor) return sc.fusionObj;
    return BattleSide_GetObjId(actor);
}
/* While a fusion stands in for the lead, the lead's effects (the fusion's beam, aura) are drawn although his own
   model is hidden: his root follows the fusion's (pose_role), the beam leaves the fusion's hands. */
s32 TagAttack_FusionShowsFx(s32 objId) {
    s32 a = sc.role[TAG_ROLE_LEAD].actor;
    if (sc.phase != PH_PLAY || !sc.fusionActive || sc.fusionObj < 0 || a < 0 || sc.role[TAG_ROLE_LEAD].hidden) return 0;
    return BattleSide_GetObjId(a) == objId;
}
static void step_fusion_preload(void) {
    void *slot;
    BobjObj *fobj;
    if (sc.fusionRes < 0 || sc.fusionObj >= 0) return;
    if (!File_UpdateRequests()) return;
    slot = BtlRes_GetSlot(sc.fusionRes);
    if (!slot || !*(void **)slot) return;
    sc.fusionObj = BtlObj_Create(0, slot, 0);
    if (sc.fusionObj < 0) return;
    fobj = BtlObj_Get(sc.fusionObj);
    if (!fobj) { sc.fusionObj = -1; return; }
    if (!fobj->work) {
        if (!fusionCharaWork) fusionCharaWork = (u8 *)Port_TagAlloc(sizeof(BobjWork));
        if (fusionCharaWork) {
            memset(fusionCharaWork, 0, sizeof(BobjWork));
            fobj->work = (BobjWork *)fusionCharaWork;
        }
    }
    BtlObjAnim_Init(fobj);
    BtlObjAnim_Play(fobj, 0, 0, 1);
}
static void cleanup_fusion(void) {
    if (sc.fusionActive) {
        if (sc.role[TAG_ROLE_LEAD].actor >= 0 && !sc.fusionLeadHadHid)
            BtlChar_ClearFlag(BtlChar_Get(sc.role[TAG_ROLE_LEAD].actor), 0xB);
        if (sc.role[TAG_ROLE_PARTNER].actor >= 0 && !sc.fusionPartHadHid)
            BtlChar_ClearFlag(BtlChar_Get(sc.role[TAG_ROLE_PARTNER].actor), 0xB);
        sc.fusionActive = 0;
    }
    if (sc.fusionObj >= 0) { BtlObj_Destroy(sc.fusionObj); sc.fusionObj = -1; }
    if (sc.fusionRes >= 0) { BtlRes_Free(sc.fusionRes); sc.fusionRes = -1; }
    sc.fusionChara = -1;
    sc.fusionWait = 0;
}
static void ensure_fusion_preload(s32 plan) {
    s32 fc = (plan >= 0 && plan < TagPlan_Count()) ? tagPlans[plan].fusionChara : -1;
    if (fc < 0) return;
    if (sc.fusionChara == fc && sc.fusionRes >= 0) { step_fusion_preload(); return; }
    cleanup_fusion();
    sc.fusionChara = fc;
    sc.fusionRes = BtlRes_Request(0, PortGame_Model(fc, 0, 0), PortGame_Animation(fc), -1);
    step_fusion_preload();
}

static void reset_face(s32 ri);
static s32 hold_exp(s32 n);
static f32 body_clearance(s32 actor, s32 *lowBone);
static s32 scene_camera(Vec4 *eye, Vec4 *look, f32 *roll);
static Vec4 bone_pos(s32 actor, s32 bone);
static s32 crashActor = -1, crashFrom, crashUntil;   /* pending crash dust (crash_update) */
static f32 crashDust;   /* its size (the plan's "dust"; 0: the fighter's own landing dust) */
static void crash_update(void);
static s32 burstAt;        /* (the last burst: tick and place, for the comet colour; set below) */
static Vec4 burstPos;
static void weapon_update(s32 ri, s32 restore);
static s32 role_of_obj(s32 objId);
static f32 wrap_angle(f32 a);
static void trace(s32 event, s32 a, s32 b, s32 c) { Port_TagAttackTrace(event, sc.plan, a, b, c); }

/* ---- plan selection ------------------------------------------------------------------------------------ */

static s32 chosenSwap;   /* the last choice swapped the roles of a one-file pair plan */
static s32 forcedPlan = -1;
/* Fixture probes (argument 10): 1/2 leave out a burst's large/small blast, 8 keep drawing a stopped shooter's
   effects, 16 draw no effect of the attackers, 32 no plan flashes, 64 no auras, 128 no balls, 256 no hit sparks. */
static s32 probe_bit(s32 bit) { return Port_TagAttackTest() && Port_TagAttackTestValue(10) > 0 && (Port_TagAttackTestValue(10) & bit); }   /* the test fixture plays this plan (a test_only plan, never chosen for players) */
void TagAttack_TestForcePlan(s32 plan) { forcedPlan = plan; }
static s32 in_list(const s16 *list, s32 chara) {
    s32 i;
    if (list[0] == -2) return 1;   /* anybody */
    for (i = 0; i < 12 && list[i] >= 0; i++) if (list[i] == chara) return 1;
    return 0;
}
/* The plan for this cast; fills the plan's lead and partner actors. -1: none. A pair special decides who plays
   its lead role: its lead character, or (swap) whichever of the two dashed in. */
static s32 choose_plan_dir(s32 initiator, s32 partner, s32 right, s32 *lead, s32 *other) {
    s32 i, ci = chara_of(initiator), cp = chara_of(partner), disc = PortGame_IsBT4() ? 2 : 1, ki, so = second_input();
    chosenSwap = 0;
    right = right && so;
    if (forcedPlan >= 0 && forcedPlan < TagPlan_Count() && Port_TagAttackTest()) {
        *lead = initiator; *other = partner; return forcedPlan;
    }
    for (i = 0; i < TagPlan_PairCount(); i++) {
        const TagPlanPair *p = &tagPlanPairs[i];
        if (!(p->disc & disc) || p->lead[0] < 0) continue;
        /* with the second input on, the Team Spirit Bomb (option 1) and the rows marked second (2) are the pair's
           Right attack and Right takes nothing else (else the generic attack); with it off, option 1 needs its
           switch and option 2 is an ordinary pair */
        if (p->option == 1 && !(so ? right : option(TAG_OPT_TAG_ATTACK_SPIRIT_BOMB))) continue;
        if (p->option == 2 && so && !right) continue;
        if (right && p->option == 0) continue;
        if (in_list(p->lead, ci) && in_list(p->partner, cp)) { *lead = initiator; *other = partner; return p->planLead; }
        if (in_list(p->lead, cp) && in_list(p->partner, ci)) {
            if (p->swap) { *lead = initiator; *other = partner; chosenSwap = p->planLead == p->planPartner; }
            else { *lead = partner; *other = initiator; }
            return p->planPartner;
        }
    }
    *lead = initiator; *other = partner;
    ki = (is_ki(initiator) ? 1 : 0) | (is_ki(partner) ? 2 : 0);
    return tagPlanGeneral[ki == 3 ? 0 : ki == 0 ? 1 : ki == 1 ? 2 : 3];
}
static s32 choose_plan(s32 initiator, s32 partner, s32 *lead, s32 *other) {
    return choose_plan_dir(initiator, partner, sc.second, lead, other);
}

/* ---- space --------------------------------------------------------------------------------------------- */

static f32 ground_below(f32 x, f32 y, f32 z, s32 *found) {
    Vec4 probe;
    StgGroundHitView hit;
    probe.x = x; probe.y = y; probe.z = z; probe.w = 1;
    BtlStage_ProbeGround(-1, &probe, &hit);
    *found = hit.y > probe.y + 0.01f;
    return hit.y;
}
/* Anchor point (x, y, z) to the world; y down. */
static void to_world(const f32 *p, Vec4 *out) {
    f32 x = p[0] * sc.scale, y = p[1] * sc.scale, z = p[2] * sc.scale;
    out->x = sc.anchor.x + x * sc.ca + z * sc.sa;
    out->y = sc.anchor.y + y;
    out->z = sc.anchor.z - x * sc.sa + z * sc.ca;
    out->w = 1.0f;
}
static void axes_world(const f32 *v, Vec4 *out) {
    out->x = (v[0] * sc.ca + v[2] * sc.sa) * sc.scale;
    out->y = v[1] * sc.scale;
    out->z = (-v[0] * sc.sa + v[2] * sc.ca) * sc.scale;
    out->w = 0;
}
static void place_anchor(void) {
    Vec4 v = pose_of(sc.victim)->pos, s = pose_of(sc.initiator)->pos;
    const TagPlan *p = &tagPlans[sc.plan];
    f32 inner = BtlStage_GetInnerRadius(), r, d;
    s32 found;
    f32 g;
    sc.yaw = atan2f(s.x - v.x, s.z - v.z);
    sc.ca = cosf(sc.yaw); sc.sa = sinf(sc.yaw);
    sc.scale = 1.0f;
    sc.anchor = v;
    g = ground_below(v.x, v.y - 2000.0f, v.z, &found);
    if (found) sc.anchor.y = g - p->ground;
    /* A plan wider than the room slides toward the centre, then shrinks (at most to 0.3). */
    r = p->radius + 130.0f;
    if (inner > 0 && r > inner) { sc.scale = inner / r; if (sc.scale < 0.3f) sc.scale = 0.3f; }
    d = sqrtf(sc.anchor.x * sc.anchor.x + sc.anchor.z * sc.anchor.z);
    if (inner > 0 && d + r * sc.scale > inner && d > 0.001f) {
        f32 keep = inner - r * sc.scale;
        if (keep < 0) keep = 0;
        sc.anchor.x *= keep / d; sc.anchor.z *= keep / d;
    }
    /* Grounded plans next to tall terrain (canyon walls, rocks): the staging slides to the nearby spot (up to
       240 units, inside the arena) where the least ground rises above the scene's floor under its root keys and
       fixed camera points, so that rock neither hides the fighters nor stands between them. */
    {
        s32 ri, k, floorKeys = 0, cand, best = -1;
        f32 bestScore = 0, base = sc.anchor.y + p->ground * sc.scale;
        Vec4 start = sc.anchor;
        for (ri = 0; ri < TAG_ROLES; ri++)
            for (k = 0; k < p->actor[ri].keys; k++) floorKeys += (p->actor[ri].key[k].flags & TAG_KEY_FLOOR) != 0;
        for (cand = 0; floorKeys > 0 && cand < 25; cand++) {
            f32 score = 0, ang = (cand - 1) % 8 * (PI / 4.0f), dist = cand == 0 ? 0.0f : 80.0f * (1 + (cand - 1) / 8);
            sc.anchor.x = start.x + sinf(ang) * dist; sc.anchor.z = start.z + cosf(ang) * dist;
            if (inner > 0 && sqrtf(sc.anchor.x * sc.anchor.x + sc.anchor.z * sc.anchor.z) + r * sc.scale > inner + 1.0f &&
                cand > 0) continue;
            {   /* this spot's own floor */
                f32 g0 = ground_below(sc.anchor.x, start.y - 2000.0f, sc.anchor.z, &found);
                base = found ? g0 : start.y + p->ground * sc.scale;
            }
            for (ri = 0; ri < TAG_ROLES; ri++) {
                const TagPlanActor *a = &p->actor[ri];
                for (k = 0; k < a->keys; k += a->keys > 24 ? a->keys / 24 : 1) {
                    Vec4 w;
                    f32 top;
                    to_world(a->key[k].pos, &w);
                    top = ground_below(w.x, base - 3000.0f, w.z, &found);
                    if (found && top < base - 15.0f) score += base - 15.0f - top;
                    /* a floor key over a pit stands far below the others */
                    if (found && (a->key[k].flags & TAG_KEY_FLOOR) && top > base + 15.0f) score += top - base - 15.0f;
                }
            }
            for (k = 0; k < 16; k++) {   /* the space around the fight, where most camera eyes are */
                f32 rr = (k < 8 ? 60.0f : 120.0f) * sc.scale, aa = (k & 7) * (PI / 4.0f), top;
                top = ground_below(sc.anchor.x + sinf(aa) * rr, base - 3000.0f, sc.anchor.z + cosf(aa) * rr, &found);
                if (found && top < base - 25.0f) score += (base - 25.0f - top) * 0.5f;
            }
            for (k = 0; k < p->cams; k++) if (p->cam[k].eye.kind == TAG_POINT_FIXED) {
                f32 e[3], top;
                Vec4 w;
                e[0] = p->cam[k].eye.x; e[1] = p->cam[k].eye.y; e[2] = p->cam[k].eye.z;
                to_world(e, &w);
                top = ground_below(w.x, base - 3000.0f, w.z, &found);
                if (found && top < w.y) score += w.y - top;
            }
            score += dist * 0.05f;   /* stay near the fight */
            if (best < 0 || score < bestScore) { best = cand; bestScore = score; }
            if (cand == 0 && score <= 0.0f) break;
        }
        if (best > 0) {
            f32 ang = (best - 1) % 8 * (PI / 4.0f), dist = 80.0f * (1 + (best - 1) / 8);
            sc.anchor.x = start.x + sinf(ang) * dist; sc.anchor.z = start.z + cosf(ang) * dist;
            g = ground_below(sc.anchor.x, sc.anchor.y - 2000.0f, sc.anchor.z, &found);
            if (found) sc.anchor.y = g - p->ground;
            trace(EV_CUE, 301, best, (s32)bestScore);
        } else sc.anchor = start;
    }
    /* Terrain: the whole staging rises until no airborne root key is inside the ground (mesas, slopes); the
       fighters keep their places relative to each other. "floor" keys follow the terrain by themselves. */
    {
        s32 ri, k;
        f32 lift = 0;
        for (ri = 0; ri < TAG_ROLES; ri++) {
            const TagPlanActor *a = &p->actor[ri];
            for (k = 0; k < a->keys; k++) {
                Vec4 w;
                f32 top;
                if (a->key[k].flags & TAG_KEY_FLOOR) continue;
                to_world(a->key[k].pos, &w);
                top = ground_below(w.x, w.y - 3000.0f, w.z, &found);
                if (found && w.y + 12.0f - top > lift) lift = w.y + 12.0f - top;
            }
        }
        if (lift > 1500.0f) lift = 1500.0f;
        sc.anchor.y -= lift;
        sc.lift = lift;
    }
}
/* "terrain" keys (TAG_KEY_TERRAIN, and every key after the first one): the real ground under the key's spot minus
   the staging's ground line there (y down: > 0 = the ground lies lower, the staging lift or a dip). Root heights are
   then measured from the real ground: a grounded ending stands, lies and lands on the terrain (the staging is lifted
   at least 12 units over the highest ground along the whole path, so its ground line floated over flat and lower
   ground). Ground more than 60 units under the line (a chasm, a staging lifted over a tower) keeps the staged
   height. Interpolated between the keys like the root itself, from 0 on the key before the first terrain key. */
static f32 terrain_key_delta(const TagPlanActor *a, s32 k) {
    s32 j, found;
    Vec4 w;
    f32 g, d;
    for (j = 0; j <= k && !(a->key[j].flags & TAG_KEY_TERRAIN); j++) {}
    if (j > k) return 0.0f;
    to_world(a->key[k].pos, &w);
    g = ground_below(w.x, sc.anchor.y - 400.0f, w.z, &found);
    if (!found) return 0.0f;
    d = g - (sc.anchor.y + tagPlans[sc.plan].ground * sc.scale);
    return d > 60.0f ? 0.0f : d;
}
static f32 terrain_delta(const TagPlanActor *a, f32 t) {
    s32 i, first, n = a->keys;
    f32 u;
    for (first = 0; first < n && !(a->key[first].flags & TAG_KEY_TERRAIN); first++) {}
    if (first >= n || (first > 0 && t <= a->key[first - 1].t)) return 0.0f;   /* no terrain keys / before them */
    /* a role on the terrain from its first key (a plan played on the real ground throughout) has it from tick 0;
       the ramp from 0 left the first tick at the staging's height, up to 35 units over the ground */
    if (t <= a->key[0].t) return terrain_key_delta(a, 0);
    if (t >= a->key[n - 1].t) return terrain_key_delta(a, n - 1);
    for (i = 0; i < n - 1 && !(a->key[i].t <= t && t < a->key[i + 1].t); i++) {}
    u = (a->key[i + 1].flags & TAG_KEY_CUT) ? 0.0f
      : TagPlan_Ease((t - a->key[i].t) / (f32)(a->key[i + 1].t - a->key[i].t), a->key[i + 1].ease);
    return terrain_key_delta(a, i) + (terrain_key_delta(a, i + 1) - terrain_key_delta(a, i)) * u;
}
/* Fit offset of a role at plan time t. */
static void fit_at(const Fit *f, s32 t, f32 *x, f32 *y, f32 *z) {
    f32 u;
    if (f->contact <= 0 && f->relEnd <= 0) { *x = *y = *z = 0; return; }
    if (t < f->start) { *x = f->fromX; *y = f->fromY; *z = f->fromZ; return; }
    if (t < f->contact) {
        u = TagPlan_Ease((f32)(t - f->start) / (f32)(f->contact - f->start > 0 ? f->contact - f->start : 1), TAG_EASE_SMOOTH);
        *x = f->fromX + (f->toX - f->fromX) * u; *y = f->fromY + (f->toY - f->fromY) * u;
        *z = f->fromZ + (f->toZ - f->fromZ) * u; return;
    }
    if (f->relEnd > f->relStart && t >= f->relStart) {
        u = t >= f->relEnd ? 1.0f : TagPlan_Ease((f32)(t - f->relStart) / (f32)(f->relEnd - f->relStart), TAG_EASE_SMOOTH);
        *x = f->toX * (1 - u); *y = f->toY * (1 - u); *z = f->toZ * (1 - u); return;
    }
    *x = f->toX; *y = f->toY; *z = f->toZ;
}
/* The share of the ground under a role at plan time t in its height (the PCSX2 player's floor weight): 1 on a
   floor key, 0 on an airborne one, eased between them like the root, from a floor key to an airborne key (a
   take-off) and back (a landing). */
static f32 floor_weight(const TagPlanActor *a, f32 t) {
    const TagPlanKey *ks = a->key;
    s32 i, n = a->keys;
    f32 wa, wb;
    if (n <= 0) return 0.0f;
    if (t <= ks[0].t || n == 1) return (ks[0].flags & TAG_KEY_FLOOR) ? 1.0f : 0.0f;
    if (t >= ks[n - 1].t) return (ks[n - 1].flags & TAG_KEY_FLOOR) ? 1.0f : 0.0f;
    for (i = 0; i < n - 1 && !(ks[i].t <= t && t < ks[i + 1].t); i++) {}
    wa = (ks[i].flags & TAG_KEY_FLOOR) ? 1.0f : 0.0f;
    if (ks[i + 1].flags & TAG_KEY_CUT) return wa;
    wb = (ks[i + 1].flags & TAG_KEY_FLOOR) ? 1.0f : 0.0f;
    return wa + (wb - wa) * TagPlan_Ease((t - ks[i].t) / (f32)(ks[i + 1].t - ks[i].t), ks[i + 1].ease);
}
/* World root and yaw of a role at plan time t. */
static void root_world(s32 r, f32 t, Vec4 *pos, f32 *yaw, f32 *pitch, f32 *roll) {
    const TagPlanActor *a = &tagPlans[sc.plan].actor[r];
    f32 p[3], rot[3], fx, fy, fz, g, w = 0.0f;
    s32 floor, found;
    TagPlan_RootAt(a, t, p, rot, &floor);
    /* a root on the plan's ground line (a fighter lying or standing on the ground there) follows the terrain
       like a floor key: without it a smashed-down enemy stayed 25-33 units over the ground the staging rose to
       (Goten and Trunks, SSJ4 Final, Double Trouble) and its crash dust showed in the air */
    if (!floor && tagPlans[sc.plan].ground > 0 && p[1] >= tagPlans[sc.plan].ground - 0.5f) floor = 1;
    /* Between a floor key and an airborne one the ground under the fighter weighs in by the floor weight (as in
       the PCSX2 player): a take-off leaves the ground where the fighter stands and a landing ends on it. Without
       it the root jumped to the staging's ground line on the take-off tick (the staging rises over the highest
       ground and sits on the ground under the victim's start): an enemy launched by a blow popped 10-11 units
       up on the blow's own frame (Father-Son Kamehameha), away from the fist. */
    if (!floor) w = floor_weight(a, t);
    to_world(p, pos);
    fit_at(&sc.role[r].fit, (s32)t, &fx, &fy, &fz);
    pos->x += fx; pos->z += fz;
    if (!floor) pos->y += fy * (1.0f - w);   /* (a contact fit's height: airborne strikes only; a floor root stays on the ground) */
    if (!floor) {
        f32 td = terrain_delta(a, t);   /* (terrain keys: heights over the real ground at the keys' spots) */
        pos->y += td;
        if (w > 0.0f) {
            g = ground_below(pos->x, sc.anchor.y - 400.0f, pos->z, &found);
            pos->y += w * ((found ? g : sc.anchor.y + tagPlans[sc.plan].ground * sc.scale) - sc.anchor.y - td);
        }
    }
    g = ground_below(pos->x, floor ? sc.anchor.y - 400.0f : pos->y - 60.0f, pos->z, &found);
    if (floor) pos->y = found ? g : sc.anchor.y + tagPlans[sc.plan].ground * sc.scale;
    else if (found && pos->y > g) pos->y = g;
    {
        f32 top = BtlStage_GetTop();
        if (top < 0 && pos->y < top + 20.0f) pos->y = top + 20.0f;
    }
    *yaw = sc.yaw + rot[0] * DEG;
    *pitch = rot[1] * DEG; *roll = rot[2] * DEG;
}
/* Fixed points (camera eyes and looks, crash and shockwave spots, aims) of a scene whose roles have terrain keys
   follow the terrain shift of the fighters near them, so a grounded ending stays framed where its fighters now
   are; 0 for every other plan. Each role on screen counts by its nearness to the point's (x, z) (weight
   1 / (d^2 + 16)^2: the nearest fighter's ground, eased between two); every role alike when none is on screen.
   A hidden role waits at its parking spot (Trunks at the fusion's start while Gotenks fights 60 units away, on
   ground 15 units lower), and one shift for the whole scene put shots between grounds: Crimson Relay's slam on a
   rock 16 units over the lead's ground (and 30 over the partner's, far off) had its low camera and look point
   inside the rock. A camera key's eye takes its look point's shift (scene_camera), so the shot keeps its angle. */
static f32 scene_terrain_delta(f32 x, f32 z) {
    s32 ri, k, pass;
    f32 s = 0.0f, ws = 0.0f, t = sc.tick < 0 ? 0.0f : (f32)sc.tick;
    for (pass = 0; pass < 2 && ws <= 0.0f; pass++)
        for (ri = 0; ri < TAG_ROLES; ri++) {
            const TagPlanActor *a = &tagPlans[sc.plan].actor[ri];
            f32 w = 1.0f;
            if (pass == 0 && (sc.role[ri].actor < 0 || sc.role[ri].hidden ||
                              (ri == TAG_ROLE_PARTNER && sc.fusionActive && sc.fusionObj >= 0))) continue;
            for (k = 0; k < a->keys && !(a->key[k].flags & TAG_KEY_TERRAIN); k++) {}
            if (k >= a->keys) continue;
            if (pass == 0) {
                Vec4 p = pose_of(sc.role[ri].actor)->pos;
                f32 dx = p.x - x, dz = p.z - z, q = dx * dx + dz * dz + 16.0f * sc.scale * sc.scale;
                w = 1.0f / (q * q);
            }
            s += terrain_delta(a, t) * w; ws += w;
        }
    return ws > 0.0f ? s / ws : 0.0f;
}
/* A tracked or fixed plan point in the world, from the fighters as they stand now; a fixed one follows the
   ground of the fighters near ref (its own spot when ref is 0). */
static void plan_point_ref(const TagPlanPoint *pt, Vec4 *out, const Vec4 *ref) {
    f32 off[3];
    Vec4 o;
    off[0] = pt->x; off[1] = pt->y; off[2] = pt->z;
    if (pt->kind == TAG_POINT_FIXED) {
        to_world(off, out);
        out->y += scene_terrain_delta(ref ? ref->x : out->x, ref ? ref->z : out->z);
        return;
    }
    {
        s32 r, n = 0;
        Vec4 b;
        out->x = out->y = out->z = 0; out->w = 1;
        for (r = 0; r < TAG_ROLES; r++) if (pt->w[r] > 0 && sc.role[r].actor >= 0) {
            Vec4 root = pose_of(sc.role[r].actor)->pos;
            f32 dx, dy, dz;
            BtlCharApi_GetNodePos(role_obj_id(r), pt->bone, &b);
            dx = b.x - root.x; dy = b.y - root.y; dz = b.z - root.z;
            if (dx * dx + dy * dy + dz * dz > 200.0f * 200.0f) { b = root; b.y -= 12.0f; }
            out->x += b.x * pt->w[r]; out->y += b.y * pt->w[r]; out->z += b.z * pt->w[r]; n += pt->w[r];
        }
        if (n) { out->x /= n; out->y /= n; out->z /= n; }
        axes_world(off, &o);
        out->x += o.x; out->y += o.y; out->z += o.z;
    }
}
static void plan_point(const TagPlanPoint *pt, Vec4 *out) { plan_point_ref(pt, out, 0); }

/* ---- clips --------------------------------------------------------------------------------------------- */

static s32 resolve_anim(s32 actor, s32 anim, s32 victim) {
    s32 fire;
    switch (anim) {
    case TAG_ANIM_FLIGHT_IDLE: return has_anim(actor, 395) && has_anim(actor, 396) ? 395 : 38;
    case TAG_ANIM_VICTORY: return 386;
    case TAG_ANIM_CHARGE: return 53;
    case TAG_ANIM_CHARGE_START: return 52;
    case TAG_ANIM_BEAM_START: case TAG_ANIM_BEAM_CHARGE: case TAG_ANIM_BEAM_RELEASE: case TAG_ANIM_BEAM_FIRE:
    case TAG_ANIM_BEAM_END:
        fire = beam_fire_clip(actor);
        if (fire < 0) return 0x16C;
        if (fire == 0x16C) return fire;
        return fire + (anim == TAG_ANIM_BEAM_START ? -3 : anim == TAG_ANIM_BEAM_CHARGE ? -2 :
                       anim == TAG_ANIM_BEAM_RELEASE ? -1 : anim == TAG_ANIM_BEAM_END ? 3 : 0);
    case TAG_ANIM_AIM_START: case TAG_ANIM_AIM_CHARGE: case TAG_ANIM_AIM_RELEASE: case TAG_ANIM_AIM_FIRE: {
        /* the technique block's aim-down layer (+14); the level pose when the fighter has none */
        s32 off = anim == TAG_ANIM_AIM_START ? -3 : anim == TAG_ANIM_AIM_CHARGE ? -2 : anim == TAG_ANIM_AIM_RELEASE ? -1 : 0;
        fire = beam_fire_clip(actor);
        if (fire < 0 || fire == 0x16C) return 0x16C;
        if (has_anim(actor, fire + off + 14) && !(BtlAnim_GetFlags(fire + off + 14) & 0x20000000)) return fire + off + 14;
        return fire + off;
    }
    }
    if (!has_anim(actor, anim)) return victim ? 175 : 38;
    return anim;
}
/* Pins the clip's travel to the root keys: node 0 keeps no translation, node 2 only its height. */
static void lock_root(BobjObj *obj) {
    BobjAnim *data = obj->anim.layer[0].data;
    BobjTrack *trk;
    s32 i;
    if (!data) return;
    BtlObjAnim_ZeroRootAxes(data, 1, 1, 1);
    /* the second motion root (node 1) of a few technique clips carries their flight: kept at rest */
    if (data->track[1]) {
        BobjBone *b = obj->mdl.nodes;
        s32 guard = 0;
        trk = (BobjTrack *)((u16 *)data + data->track[1] * 2);
        while (b && guard++ < 512 && b->id != 1 && !b->last) b = (BobjBone *)((u8 *)b + b->next);
        if (!BOBJ_TRACK_ROT_ONLY(trk))
            for (i = 0; i < trk->count; i++) {
                trk->u.key[i].x = b && b->id == 1 ? b->rest.x : 0;
                trk->u.key[i].y = b && b->id == 1 ? b->rest.y : 0;
                trk->u.key[i].z = b && b->id == 1 ? b->rest.z : 0;
            }
    }
    if (data->track[2]) {
        trk = (BobjTrack *)((u16 *)data + data->track[2] * 2);
        if (!BOBJ_TRACK_ROT_ONLY(trk) && trk->count > 0) {
            f32 x = trk->u.key[0].x, z = trk->u.key[0].z, lo = trk->u.key[0].y, hi = lo;
            for (i = 0; i < trk->count; i++) {
                trk->u.key[i].x = x; trk->u.key[i].z = z;
                if (trk->u.key[i].y < lo) lo = trk->u.key[i].y;
                if (trk->u.key[i].y > hi) hi = trk->u.key[i].y;
            }
            /* Some technique clips (a rush's flight loop) carry the whole flight in the pelvis height:
               hundreds of units. The plan's root keys fly instead; the pelvis keeps its rest height. */
            if (hi - lo > 60.0f || hi > 200.0f || lo < -200.0f) {
                BobjBone *b = obj->mdl.nodes;
                s32 guard = 0;
                while (b && guard++ < 512 && b->id != 2 && !b->last) b = (BobjBone *)((u8 *)b + b->next);
                for (i = 0; i < trk->count; i++) trk->u.key[i].y = b && b->id == 2 ? b->rest.y : lo;
            }
        }
    }
}
static void read_clip(BobjObj *obj, Role *r) {
    BobjAnim *data = obj->anim.layer[0].data;
    s32 i;
    r->clip.length = obj->anim.layer[0].length;
    r->clip.hits = 0;
    r->hitMask = 0;
    if (!data) return;
    /* A strike's contact is its impact event (attr bit 3) inside the hit window, as the animatic and the PCSX2
       player time it; the window opens 1-4 frames earlier, with the limb still drawn back (Vegeta's 55 opens at
       5, lands at 7; his hammer 85 opens at 6 with both fists overhead, lands at 10). A window without an impact
       event keeps its opening frame. */
    for (i = 0; i < data->eventCount && r->clip.hits < 8; i++) if (data->event[i].attrLo & BOBJ_EV_HIT_BEGIN) {
        u32 at = data->event[i].frame, close = 0xFFFF, hit = 0xFFFF;
        s32 j;
        for (j = 0; j < data->eventCount; j++)
            if ((data->event[j].attrLo & BOBJ_EV_HIT_END) && data->event[j].frame > at && data->event[j].frame < close)
                close = data->event[j].frame;
        for (j = 0; j < data->eventCount; j++)
            if ((data->event[j].attrLo & 8) && !(data->event[j].attrLo & BOBJ_EV_HIT_BEGIN) && data->event[j].frame >= at &&
                data->event[j].frame <= close && data->event[j].frame < hit)
                hit = data->event[j].frame;
        if (!r->clip.hits) r->hitMask = data->event[i].arg;
        r->clip.hit[r->clip.hits++] = hit != 0xFFFF ? hit : at;
    }
}
/* The striking limb end of a hit event's node mask (hands 21 / 35, feet 11 / 15). */
static s32 limb_of(u32 mask) {
    if (mask & (0x80 | 0x100)) return 21;
    if (mask & (0x400 | 0x800 | 0x1000)) return 35;
    if (mask & (0x4 | 0x8 | 0x10)) return 11;
    if (mask & (0x2 | 0x20)) return 15;
    return 21;
}
/* The model a role is drawn with (the fusion's while it stands in for the lead: pose_role places it the same way),
   posed unblended at a root, a yaw and a clip frame: what the contact fit measures. */
static void pose_drawn_at(s32 ri, const Vec4 *root, f32 yaw, f32 frame, s32 lockRoot) {
    BobjObj *obj = role_obj(ri);
    if (!obj) return;
    obj->anim.blend = 0.0f;
    if (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0) {
        BobjPart *n0;
        obj->xf.pos = *root; obj->xf.pos.w = 1.0f;
        obj->xf.rot.x = 0.0f; obj->xf.rot.y = wrap_angle(yaw); obj->xf.rot.z = 0.0f; obj->xf.rot.w = 0.0f;
        obj->anim.frame = frame;
        BtlObjAnim_SamplePose(obj);
        if (!lockRoot && (n0 = BtlObj_GetNode(obj, 0))) {
            f32 oy = wrap_angle(yaw) + PI, ca = cosf(oy), sa = sinf(oy);
            obj->xf.pos.x -= n0->pos.x * ca + n0->pos.z * sa;
            obj->xf.pos.y -= n0->pos.y;
            obj->xf.pos.z -= -n0->pos.x * sa + n0->pos.z * ca;
        }
        BtlObjXf_Update(obj);
        BtlObjPose_CalcMatrices(obj);
        return;
    }
    {
        BtlMgrChr *c = BtlChar_Get(sc.role[ri].actor);
        BtlMovePose *p = pose_of(sc.role[ri].actor);
        p->pos = *root; p->rot.x = 0; p->rot.y = wrap_angle(yaw); p->rot.z = 0;
        memset(&p->unk20, 0, sizeof(Vec4)); memset(&p->unk50, 0, sizeof(Vec4));
        BtlChar_PoseToObj(c, 1);
        obj->anim.frame = frame;
        BtlObjAnim_SamplePose(obj);
        BtlObjPose_CalcMatrices(obj);
    }
}
/* contact_fit: pose the attacker on its hit frame where the plan puts it at the contact, and shift it so the
   striking limb ends 3 units from the victim's nearest torso point, keeping the two chests 5.5 apart; one fit
   moves the root at most 14 units (plus the fighters' height difference) from the shift in force, and the whole
   shift stays within twice that from the plan place.
   The limb is measured on the model the role is drawn with: the fusion's while it stands in for the lead (the
   hidden lead's own model, with its own clip, shifted Gotenks 25-55 units off by his last blows and left them up
   to 14 units from the enemy), and the victim on the frame of its clip at the contact when that clip is already
   playing. */
static void solve_fit(s32 ri, const TagPlanSeg *s) {
    Role *r = &sc.role[ri];
    BtlMgrChr *c = BtlChar_Get(r->actor), *vc = BtlChar_Get(sc.victim);
    BtlMovePose *p = pose_of(r->actor), saved = *p, *vp = pose_of(sc.victim), vsaved = *vp;
    BobjObj *obj = role_obj(ri), *vobj = BtlChar_GetObj(vc);
    s32 isFusion = (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0);
    s32 tc = s->t0 + (s32)s->contact[0], i, objId = role_obj_id(ri), vObj = BattleSide_GetObjId(sc.victim), resetFit = 0;
    f32 frame = obj->anim.frame, prev = obj->anim.prevFrame, blend = obj->anim.blend;
    f32 vframe = vobj ? vobj->anim.frame : 0.0f, vblend = vobj ? vobj->anim.blend : 0.0f;
    f32 yaw, pitch, roll, vyaw, fx, fy, fz, best = 1e9f, cap = 14.0f, gapAim = 3.0f, bodyGap = 5.5f, sh[3];
    Vec4 root, limb, chest, vthen, q, target, xpos = obj->xf.pos, xrot = obj->xf.rot;
    static const s32 torso[3] = {3, 17, 47};
    if (r->fit.contact > 0) {
        const TagPlan *pl = &tagPlans[sc.plan];
        s32 ka, kk;
        for (ka = 0; ka < TAG_ROLES && !resetFit; ka++) {
            const TagPlanActor *a = &pl->actor[ka];
            for (kk = 0; kk < a->keys; kk++) {
                if ((a->key[kk].flags & TAG_KEY_CUT) && a->key[kk].t > r->fit.contact && a->key[kk].t <= s->t0) {
                    resetFit = 1; break;
                }
            }
        }
        if (!resetFit) {
            Vec4 pr, cr;
            f32 ddx, ddy, ddz;
            root_world(ri, (f32)r->fit.contact, &pr, &yaw, &pitch, &roll);
            root_world(ri, (f32)s->t0, &cr, &yaw, &pitch, &roll);
            ddx = cr.x - pr.x; ddy = cr.y - pr.y; ddz = cr.z - pr.z;
            if (ddx * ddx + ddy * ddy + ddz * ddz > 45.0f * 45.0f * sc.scale * sc.scale) resetFit = 1;
        }
    }
    if (resetFit) memset(&r->fit, 0, sizeof(r->fit));
    fit_at(&r->fit, s->t0, &fx, &fy, &fz);
    r->fit.fromX = fx; r->fit.fromY = fy; r->fit.fromZ = fz;
    r->fit.toX = fx; r->fit.toY = fy; r->fit.toZ = fz;
    r->fit.start = s->t0; r->fit.contact = tc; r->fit.relStart = r->fit.relEnd = 0;
    if (r->clip.hits <= 0 || !obj) return;
    {
        /* The cap grows by the two fighters' height difference: the plans are staged for fighters of about one
           size, and a body much smaller or larger than the striker's puts its torso that much lower or higher
           (Chiaotzu's chest sits 5-8 units under a normal one's). The two gaps are for normal-sized bodies (about
           19.5 high): a smaller victim's torso nodes sit closer under its skin, so they shrink with it (3 units
           from a small victim's chest node left the blow in the air beside him). */
        f32 hs = BtlCharApi_GetHeight(objId), hv = BtlCharApi_GetHeight(vObj), kv = hv / 19.5f, kb = (hs + hv) / 39.0f;
        cap += fabsf(hs - hv);
        if (kv > 1.0f) kv = 1.0f;
        if (kv < 0.4f) kv = 0.4f;
        if (kb > 1.0f) kb = 1.0f;
        if (kb < 0.4f) kb = 0.4f;
        gapAim = 3.0f * kv; bodyGap = 5.5f * kb;
    }
    root_world(ri, (f32)tc, &root, &yaw, &pitch, &roll);
    if (s->flags & TAG_SEG_FLIP) yaw += PI;
    pose_drawn_at(ri, &root, yaw, r->clip.hit[0], (s->flags & TAG_SEG_LOCK_ROOT) != 0);
    BtlCharApi_GetNodePos(objId, limb_of(r->hitMask), &limb);
    BtlCharApi_GetNodePos(objId, 17, &chest);
    *p = saved;
    obj->anim.frame = frame; obj->anim.prevFrame = prev; obj->anim.blend = blend;
    if (isFusion) { obj->xf.pos = xpos; obj->xf.rot = xrot; BtlObjAnim_SamplePose(obj); BtlObjXf_Update(obj); }
    else { BtlChar_PoseToObj(c, 1); BtlObjAnim_SamplePose(obj); }
    BtlObjPose_CalcMatrices(obj);
    root_world(TAG_ROLE_VICTIM, (f32)tc, &vthen, &vyaw, &pitch, &roll);
    if (vobj) {
        const TagPlanActor *va = &tagPlans[sc.plan].actor[TAG_ROLE_VICTIM];
        f32 vu;
        s32 vk = TagPlan_SegmentAt(va, (f32)tc, &vu);
        if (vk >= 0 && (va->seg[vk].flags & TAG_SEG_FLIP)) vyaw += PI;
        vp->pos = vthen; vp->rot.x = 0; vp->rot.y = wrap_angle(vyaw); vp->rot.z = 0;
        vobj->anim.blend = 0.0f;
        /* the victim's clip frame at the contact, when its segment then is the one playing now or plays the same
           clip again (a flinch repeated on each blow) */
        {
            s32 cur = sc.role[TAG_ROLE_VICTIM].seg;
            if (vk >= 0 && cur >= 0 && cur < va->segs && !sc.role[TAG_ROLE_VICTIM].hold &&
                (vk == cur || (va->seg[vk].anim == va->seg[cur].anim && va->seg[vk].source == va->seg[cur].source &&
                               va->seg[vk].bank == va->seg[cur].bank)))
                vobj->anim.frame = TagPlan_SourceFrame(&va->seg[vk], vu, &sc.role[TAG_ROLE_VICTIM].clip);
        }
        BtlChar_PoseToObj(vc, 1);
        BtlObjAnim_SamplePose(vobj);
        BtlObjPose_CalcMatrices(vobj);
    }
    target = limb;
    for (i = 0; i < 3; i++) {
        f32 dx, dy, dz, d;
        BtlCharApi_GetNodePos(vObj, torso[i], &q);
        dx = q.x - limb.x; dy = q.y - limb.y; dz = q.z - limb.z;
        d = dx * dx + dy * dy + dz * dz;
        if (d < best) { best = d; target = q; }
    }
    /* The shift runs straight from the limb toward that point (as the PCSX2 player solves it): a fit along the
       facing alone left rising kicks and hammer blows 20-30 units under / over the body and side misses at the
       side. */
    {
        f32 vx = target.x - limb.x, vy = target.y - limb.y, vz = target.z - limb.z, d = sqrtf(vx * vx + vy * vy + vz * vz);
        f32 k = d > 0.001f ? (d - gapAim) / d : 0.0f;
        sh[0] = vx * k; sh[1] = vy * k; sh[2] = vz * k;
    }
    {
        /* chests: after the shift, at least the body gap (5.5 for normal sizes) apart (pushed apart horizontally) */
        f32 cx = chest.x + sh[0], cy = chest.y + sh[1], cz = chest.z + sh[2], vx, vy, vz, d, h;
        BtlCharApi_GetNodePos(vObj, 17, &q);
        vx = cx - q.x; vy = cy - q.y; vz = cz - q.z;
        d = sqrtf(vx * vx + vy * vy + vz * vz);
        h = sqrtf(vx * vx + vz * vz);
        if (d < bodyGap && h > 0.01f) { sh[0] += vx * (bodyGap - d + 0.2f) / h; sh[2] += vz * (bodyGap - d + 0.2f) / h; }
    }
    if (vobj) {
        *vp = vsaved; vobj->anim.blend = vblend; vobj->anim.frame = vframe;
        BtlChar_PoseToObj(vc, 1);
        BtlObjAnim_SamplePose(vobj);
        BtlObjPose_CalcMatrices(vobj);
    }
    {   /* this fit at most the cap; the whole shift (the one in force + this one) at most twice the cap, so a run
           of fits cannot carry a fighter away from his staging */
        f32 len = sqrtf(sh[0] * sh[0] + sh[1] * sh[1] + sh[2] * sh[2]), tx, ty, tz;
        if (len > cap) { sh[0] *= cap / len; sh[1] *= cap / len; sh[2] *= cap / len; }
        tx = fx + sh[0]; ty = fy + sh[1]; tz = fz + sh[2];
        len = sqrtf(tx * tx + ty * ty + tz * tz);
        if (len > 2.0f * cap) { tx *= 2.0f * cap / len; ty *= 2.0f * cap / len; tz *= 2.0f * cap / len; }
        sh[0] = tx - fx; sh[1] = ty - fy; sh[2] = tz - fz;
    }
    r->fit.toX = fx + sh[0]; r->fit.toY = fy + sh[1]; r->fit.toZ = fz + sh[2];
    {
        const TagPlanActor *a = &tagPlans[sc.plan].actor[ri];
        s32 k = (s32)(s - a->seg);
        if (k + 1 >= a->segs || !(a->seg[k + 1].flags & TAG_SEG_FIT)) {
            r->fit.relStart = s->t0 + s->duration;
            r->fit.relEnd = r->fit.relStart + (k + 1 < a->segs ? a->seg[k + 1].duration : 1);
        }
    }
    trace(EV_CUE, 100 + ri, (s32)(sqrtf(sh[0] * sh[0] + sh[1] * sh[1] + sh[2] * sh[2]) * 10), tc);
}
/* The donor of a fighter's beam poses when it has none of its own (the reviewed beam profiles: the Galick Gun
   family plays Vegeta (Scouter) 29's block), else -1. */
/* BtlMove_PushOut (btl_char_move.c): no scene participant is pushed out of another body while a plan plays.
   The plan places each body on every tick (holds and attaches put them body to body; a contact fit keeps the
   chests 5.5 apart). The stage-7 push-out held the roots 8.4 apart after the plan had placed them: blows ended
   4-12 units short of the body and the victim was shoved back toward the striker. */
static const TagPlanCue *nelson_cue(void) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i;
    if (sc.phase != PH_PLAY) return 0;
    for (i = 0; i < p->cues; i++)
        if (p->cue[i].type == TAG_CUE_NELSON) return &p->cue[i];
    return 0;
}
/* An attacker whose aura cue is on now (eft_n.c EftAuraTask_Draw): the plan's aura is drawn even while the game
   still counts the fighter in a technique (a technique of the fight before the call, cut off by it: Vegeta (Super
   Saiyan 2)'s volley as the partner in Cooperation Between Rivals, Goku leading, hid his whole charge aura). */
s32 TagAttack_AuraKeep(s32 objId) {
    const TagPlan *p;
    s32 i;
    if (sc.phase != PH_PLAY) return 0;
    p = &tagPlans[sc.plan];
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_AURA && c->t <= sc.tick && sc.tick < c->t1 &&
            (c->role == TAG_ROLE_LEAD || c->role == TAG_ROLE_PARTNER) && sc.role[(s32)c->role].actor >= 0 &&
            BattleSide_GetObjId(sc.role[(s32)c->role].actor) == objId) return 1;
    }
    return 0;
}
s32 gTagDrawLayer = -1;   /* the effect layer of the sprite being tinted (eft_a.c), -1 none */
/* The ki charge cue of the fighter `objId` in force now (from its start to `frames` ticks after its burst), or 0. */
static const TagPlanCue *charge_of(s32 objId) {
    const TagPlan *p;
    s32 i;
    if (sc.phase != PH_PLAY) return 0;
    p = &tagPlans[sc.plan];
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_CHARGE && !(c->flags & 1) && c->role >= 0 && sc.role[(s32)c->role].actor >= 0 &&
            BattleSide_GetObjId(sc.role[(s32)c->role].actor) == objId && c->t <= sc.tick && sc.tick < c->t1 + c->frames)
            return c;
    }
    return 0;
}
/* A scene's ki charge, for the fighter's charge effect (eft_r.c EftCharge_Update). what 0: the effect's size now,
   times its normal size: growing from the cue's size at its start to its size at the burst, then its burst size
   (the size of the burst's particles); 0 = no charge of a scene: the game's own size. what 1: the burst's shock
   wave, times the game's (1 without a charge of a scene). */
f32 TagAttack_ChargeFx(s32 objId, s32 what) {
    const TagPlanCue *c = charge_of(objId);
    if (what == 1) return c ? (f32)c->fire / 100.0f : 1.0f;
    if (!c) return 0.0f;
    if (sc.tick >= c->t1) return c->radius;
    return c->strength + (c->peak - c->strength) * (f32)(sc.tick - c->t) / (f32)(c->t1 - c->t);
}
s32 TagAttack_HoldNoPush(s32 objId) {
    s32 ri;
    if (sc.phase != PH_PLAY) return 0;
    for (ri = 0; ri < TAG_ROLES; ri++)
        if (sc.role[ri].actor >= 0 && BattleSide_GetObjId(sc.role[ri].actor) == objId) return 1;
    return 0;
}
static f32 holdCorr[2];   /* the holder's grip correction (full nelson), reset with each scene */
static s32 hold_exp(s32 n) {   /* (experiment: env BT3_HOLD_EXP=<n>; fixture runs only) */
    extern char *getenv(const char *);
    extern int atoi(const char *);
    const char *e = getenv("BT3_HOLD_EXP");
    return e && atoi(e) == n;
}
static s32 beam_pose_donor(s32 chara) {
    if (PortGame_IsBT4()) return chara == 35 || chara == 113 || chara == 217 ? 29 : -1;
    return chara == 31 || chara == 34 ? 29 : -1;
}
static void enter_segment(s32 ri, s32 k) {
    Role *r = &sc.role[ri];
    const TagPlanSeg *s = &tagPlans[sc.plan].actor[ri].seg[k];
    BtlMgrChr *c = BtlChar_Get(r->actor);
    BobjObj *obj = role_obj(ri);
    s32 isFusion = (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0);
    s32 chara = role_chara(ri), anim, loaded = 0;
    /* Clips from elsewhere: another character's bank (unless it is this fighter's own), a donor model's
       uncompressed motion, a hold clip. They replace a carrier clip on layer 0 after it started. */
    s32 foreign = s->source != TAG_SRC_BANK || (s->bank >= 0 && s->bank != chara);
    f32 blend = s->blend > 0 && r->seg >= 0 ? s->blend / 30.0f : 0.0f;
    s32 paired = 0, ownId = 0;
    s32 donorBank = s->bank, donorClip = s->anim;
    if (!isFusion && !foreign && s->anim <= TAG_ANIM_BEAM_START && s->anim >= TAG_ANIM_BEAM_END && beam_fire_clip(r->actor) == 0x16C &&
        (donorBank = beam_pose_donor(chara)) >= 0) {
        /* no beam block of its own (Vegeta Blue on BT4: the generic clash stance faced off the target): the
           reviewed donor's Galick Gun block, as the animatic plays it */
        static const s8 off[5] = {-3, -2, -1, 0, 3};   /* start, charge, release, fire, end */
        s32 which = s->anim == TAG_ANIM_BEAM_START ? 0 : s->anim == TAG_ANIM_BEAM_CHARGE ? 1 :
                    s->anim == TAG_ANIM_BEAM_RELEASE ? 2 : s->anim == TAG_ANIM_BEAM_FIRE ? 3 : 4;
        donorClip = 196 + 34 * 2 + off[which];
        foreign = 1;
    } else if (s->source == TAG_SRC_NELSON) {
        donorBank = chara_of(sc.victim);
    } else donorBank = s->bank;
    anim = foreign ? 38 : isFusion ? s->anim : resolve_anim(r->actor, s->anim, ri == TAG_ROLE_VICTIM);
    /* Paired clips (two-person techniques) start the native pairing with the opponent when played through the
       fighter; a plan plays them as plain data from the fighter's own file, like a donor clip without retarget. */
    if (!isFusion && !foreign && anim >= 0 && anim < BOBJ_ANIM_MAX && (BtlAnim_GetFlags(anim) & 0x20000000)) {
        paired = 1; ownId = anim; anim = 38;
    }
    if (isFusion) {
        if (blend > 0.0f) BtlObjAnim_StartBlend(obj, blend);
        BtlObjAnim_Play(obj, 0, anim >= 0 ? anim : 0, 1);
    } else {
        BtlAnim_Play(c, anim, blend);
    }
    r->hold = 0;
    r->nelson = 0;
    if (paired) { BtlObjAnim_Play(obj, 0, ownId, 1); anim = ownId; }
    if (foreign) {
        loaded = TagClips_Apply(obj, donorBank, s->source, donorClip, chara);
        trace(EV_CUE, 400 + ri, loaded, donorClip);
        if (loaded) clipLoads++;
        if (loaded && s->source == TAG_SRC_HOLD) {
            r->hold = s->anim;
            if (!hold_exp(4)) BtlObjAnim_ZeroRootAxes(obj->anim.layer[0].data, 1, 1, 1);   /* the pair placement goes to the root */
        }
        if (loaded && s->source == TAG_SRC_NELSON) r->nelson = s->anim;
        if (!loaded) {   /* the data is missing on this disc: the nearest own or common clip */
            clipFails++;
            anim = ri == TAG_ROLE_VICTIM ? 175 : 38;
            if (isFusion) BtlObjAnim_Play(obj, 0, anim, 1);
            else BtlAnim_Play(c, anim, blend);
        }
    }
    if (blend <= 0) obj->anim.blend = 0;
    if (s->flags & TAG_SEG_LOCK_ROOT) lock_root(obj);
    obj->anim.step = 0;
    r->seg = k; r->anim = loaded ? 1000 + s->anim : anim; r->faceSet = -1;   /* a new clip resets the face parts */
    read_clip(obj, r);
    if ((s->flags & TAG_SEG_HITWIN) && s->start.kind == 0 && s->end.kind == 0) {
        /* a derived clip: only the hit records inside the played window count (vbarrage) */
        s32 i, n = 0;
        for (i = 0; i < r->clip.hits; i++)
            if (r->clip.hit[i] >= s->start.v && r->clip.hit[i] <= s->end.v) r->clip.hit[n++] = r->clip.hit[i];
        r->clip.hits = n;
    }
    if (r->hold) { r->clip.length = (f32)TagClips_HoldFrames(r->hold); r->clip.hits = 0; }
    if (s->srcHits > 0) {
        s32 i;
        r->clip.hits = s->srcHits;
        for (i = 0; i < s->srcHits; i++) r->clip.hit[i] = s->srcHit[i];
        r->hitMask = s->srcMask[0];
    }
    if (s->flags & TAG_SEG_FIT) solve_fit(ri, s);
}

/* ---- effects ------------------------------------------------------------------------------------------- */

static void drop_borrowed(Role *r) {
    EftHSlot *s;
    s32 oldPool;
    if (!r->borrowed) return;
    s = EftShot_GetSlot(r->actor, 5);
    oldPool = BtlPool_GetCurrent(); EftShot_SetCharPool(r->actor);
    if (s->task) {
        /* a lent technique ends as the game ends one: the items' reset kills the particles they made
           (EftEmit_KillAll) before the group's term frees their set; left alive, those particles drew from the
           freed set (Gotenks' Big Tree Cannon: a white noisy cloud and a pink square at its end). A plain lent beam
           (1) too: its particles, kept from drawing while the scene plays (TagAttack_SkipDraw), drew after the
           hand-back as a white screen of large shards for about a second (Father-Son Galick, Mirror Duo, Accel
           Dance) */
        extern void BtlTaskList_Reset(void *list, s32 mask);
        if (s->task->children) BtlTaskList_Reset(s->task->children, 0);
        BtlTask_Kill(s->task);
    }
    BtlPool_SetCurrent(oldPool);
    memset(s, 0, sizeof(*s));
    r->borrowed = 0;
}
/* A fighter without its own straight beam lends one from somebody's pack into effect slot 5, as the beam
   assist does. Its animations, techniques and textures are not replaced. */
static const TagPlanCue *beam_cue(s32 ri);
static s32 borrow_beam(s32 ri) {
    Role *r = &sc.role[ri];
    EftHSlot *source = 0, *s;
    EftHStartArg request;
    s32 donor, slot = -1, oldPool, oldSlot, node, i, named = 0;
    /* The other attacker's beam first (a joint beam of one family, e.g. Father-Son Galick: both purple), then the
       fighter's own straight beam pack; only then anybody's (a reviewed beam, then any straight beam). */
    s32 other = sc.role[ri == TAG_ROLE_LEAD ? TAG_ROLE_PARTNER : TAG_ROLE_LEAD].actor, order[2];
    /* Phase 8b: the fighter's OWN straight beam pack first (Vegeta Blue's own blast, not Goku Blue's Kamehameha
       recoloured; PCSX2 fires each fighter's own technique), only then the other attacker's */
    order[0] = r->actor; order[1] = other;
    {   /* the plan names a technique (beam flag 4: core = chara, technique slot): that technique's own pack, from
           whichever fighter of the match carries it (Gotenks' finisher: Kid Trunks 45 slot 4, Big Tree Cannon) */
        const TagPlanCue *bc = beam_cue(ri);
        if (bc && bc->type == TAG_CUE_BEAM && (bc->flags & 4)) {
            for (donor = 0; donor < TagTeam_Count(); donor++) {
                EftHSlot *fx;
                if (chara_of(donor) != bc->core[0]) continue;
                fx = EftShot_GetSlot(donor, bc->core[1]);
                if (fx && fx->pack && fx->param && fx->param->type == 0) { slot = bc->core[1]; source = fx; named = 1; break; }
            }
            trace(EV_CUE, 235 + ri, bc->core[0] * 10 + bc->core[1], slot);
        }
    }
    for (i = 0; i < 2 && slot < 2; i++) {
        s32 k;
        if (order[i] < 0) continue;
        slot = beam_slot(order[i]);
        if (slot >= 2) { source = EftShot_GetSlot(order[i], slot); break; }
        for (k = 2; k <= 4 && slot < 2; k++) {
            EftHSlot *fx = EftShot_GetSlot(order[i], k);
            if (fx && fx->pack && fx->param && fx->param->type == 0 && BtlSuper_GetType(BtlChar_Get(order[i]), k) == 2) {
                slot = k; source = fx;
            }
        }
    }
    for (donor = 0; donor < TagTeam_Count() && slot < 2; donor++) {
        slot = beam_slot(donor);
        if (slot >= 2) source = EftShot_GetSlot(donor, slot);
    }
    /* No reviewed straight beam in the match: any straight beam pack of anybody (BT4 Galick casts). */
    for (donor = 0; donor < TagTeam_Count() && slot < 2; donor++) {
        s32 k;
        for (k = 2; k <= 4 && slot < 2; k++) {
            EftHSlot *fx = EftShot_GetSlot(donor, k);
            if (fx && fx->pack && fx->param && fx->param->type == 0 && BtlSuper_GetType(BtlChar_Get(donor), k) == 2) {
                slot = k; source = fx;
            }
        }
    }
    if (slot < 2 || !source) return 0;
    {   /* (trace: whose pack is lent, 230 + role: a = owner actor, b = its slot) */
        s32 q;
        for (q = 0; q < TagTeam_Count(); q++) if (EftShot_GetSlot(q, slot) == source) { trace(EV_CUE, 230 + ri, q, slot); break; }
    }
    s = EftShot_GetSlot(r->actor, 5);
    borrowedParams[ri] = *source->param;
    borrowedParams[ri].kind = 1;
    borrowedParams[ri].flags |= 4;
    for (node = 0; node < 6; node++) borrowedParams[ri].unkE[node] = 0x2D;
    *s = *source; s->param = &borrowedParams[ri]; s->chr = r->actor; s->task = 0;
    s->arg.chr = r->actor; s->arg.slot = 5;
    oldPool = BtlPool_GetCurrent();
    EftShot_SetCharPool(r->actor); EftShot_CreateSlotTask(r->actor, 5);
    request = s->arg; request.time = 60; request.unk14 = 0; request.unk18 = 0;
    oldSlot = EftShot_GetCurSlot(r->actor);
    EftShot_Start(&request);
    EftShot_SetCurSlot(r->actor, oldSlot); BtlPool_SetCurrent(oldPool);
    r->borrowed = named ? 2 : 1;   /* (2: the plan-named technique, ended by drop_borrowed's reset) */
    return 1;
}
/* A role's beam now; a sphere cue (the Spirit Bomb) is played as a beam effect of its maker whose two ends
   sit in the sphere's centre. */
#define BEAM_TAIL 14   /* updates of a native-ending beam's end flight (plan beam flag 16) */
static const TagPlanCue *beam_cue(s32 ri) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        /* (a sphere is a ball of its own, TagAttack_DrawBalls: it is no beam of its maker, and a glow hanging on
           a fighter must not stand in for that fighter's beam) */
        if (c->type == TAG_CUE_BEAM && c->role == ri && c->charge <= sc.tick &&
            sc.tick < c->stop + ((c->flags & 16) ? BEAM_TAIL : 0)) return c;
    }
    return 0;
}
/* The hand point, as the PCSX2 player places beams and charge glows: the mean of a hand's nine finger bones
   (right 22-30, left 36-44); "tips" is the finger bone farthest from the wrist. With no mode the point between
   the hands when they are together (closer than four hand lengths), else the plan's hand (from_bone 45: the
   left), else the hand nearer the target. A model whose finger bones are not at its hand (further than 3 units
   from the wrist) gives its palm bone. */
static Vec4 bone_pos(s32 actor, s32 bone);
static f32 dist3(const Vec4 *a, const Vec4 *b) {
    f32 dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}
static Vec4 hand_mean(s32 actor, s32 left) {
    Vec4 m, v, w = bone_pos(actor, left ? 35 : 21);
    s32 b, first = left ? 36 : 22;
    m.x = m.y = m.z = 0;
    for (b = first; b < first + 9; b++) { v = bone_pos(actor, b); m.x += v.x; m.y += v.y; m.z += v.z; }
    m.x /= 9.0f; m.y /= 9.0f; m.z /= 9.0f; m.w = 1;
    if (dist3(&m, &w) > 3.0f) { m = bone_pos(actor, left ? 45 : 31); m.w = 1; }
    return m;
}
static Vec4 hand_tip(s32 actor, s32 left) {
    Vec4 w = bone_pos(actor, left ? 35 : 21), best, v;
    f32 far = -1.0f, d;
    s32 b, first = left ? 36 : 22;
    best = bone_pos(actor, left ? 45 : 31);
    for (b = first; b < first + 9; b++) {
        v = bone_pos(actor, b);
        d = dist3(&v, &w);
        if (d > far && d <= 3.0f) { far = d; best = v; }
    }
    best.w = 1;
    return best;
}
static Vec4 hand_point(s32 actor, s32 mode, s32 preferLeft, const Vec4 *aim) {
    Vec4 r, l, w, m;
    if (mode == TAG_MUZZLE_TIPS) return hand_tip(actor, 0);
    if (mode == TAG_MUZZLE_TIPS_LEFT) return hand_tip(actor, 1);
    r = hand_mean(actor, 0); l = hand_mean(actor, 1);
    if (mode == TAG_MUZZLE_RIGHT) return r;
    if (mode == TAG_MUZZLE_LEFT) return l;
    m.x = (r.x + l.x) * 0.5f; m.y = (r.y + l.y) * 0.5f; m.z = (r.z + l.z) * 0.5f; m.w = 1;
    if (mode == TAG_MUZZLE_MID) return m;
    w = bone_pos(actor, 21);
    if (dist3(&r, &l) < 4.0f * dist3(&r, &w)) return m;
    if (preferLeft) return l;
    return !aim || dist3(&r, aim) <= dist3(&l, aim) ? r : l;
}
/* Where a beam cue's beam (and its charge glow) starts on the firing fighter. */
static Vec4 beam_origin(s32 actor, const TagPlanCue *c) {
    Vec4 aim;
    s32 mode = c->mode;
    /* BT4 Teen Gohan SSJ2 fires his Father-Son Kamehameha one-handed from his cocked right hand (31). */
    if (PortGame_IsBT4() && chara_of(actor) == 16 && (u32)sc.plan < (u32)TagPlan_Count() &&
        tagPlans[sc.plan].name[0] == 'f' && tagPlans[sc.plan].name[1] == 'a' && tagPlans[sc.plan].name[11] == 'k') {
        mode = TAG_MUZZLE_RIGHT;
    }
    if (mode == TAG_MUZZLE_AUTO && c->bone >= 0 && c->bone != 31 && c->bone != 45) return bone_pos(actor, c->bone);
    plan_point(&c->at, &aim);
    return hand_point(actor, mode, mode == TAG_MUZZLE_RIGHT ? 0 : c->bone == 45, &aim);
}
/* Centre of a sphere cue now: its keys' points (tracked or fixed), linear between them. */
static void sphere_centre(const TagPlanCue *c, Vec4 *out) {
    s32 k = 0;
    Vec4 a, b;
    f32 u;
    while (k + 1 < c->paths && c->path[k + 1].t <= sc.tick) k++;
    plan_point(&c->path[k].at, &a);
    if (k + 1 >= c->paths || c->path[k + 1].t <= c->path[k].t) { *out = a; return; }
    plan_point(&c->path[k + 1].at, &b);
    u = (f32)(sc.tick - c->path[k].t) / (f32)(c->path[k + 1].t - c->path[k].t);
    if (u < 0) u = 0;
    if (u > 1) u = 1;
    out->x = a.x + (b.x - a.x) * u; out->y = a.y + (b.y - a.y) * u; out->z = a.z + (b.z - a.z) * u; out->w = 1;
}
#define SPHERE_UNITS_BEAM 9.0f   /* the same for a straight-beam pack held as a ball */
#define SPHERE_UNITS 2.0f   /* sphere radius (plan units) per unit of beam width (measured against the animatic) */
/* The beam effect of a sphere starts at its centre (from the beam effect, eft_j.c); 0 for anything else. */
s32 TagAttack_BeamMuzzle(s32 objId, s32 slot, Vec4 *muzzle) {
    s32 ri;
    if (sc.phase != PH_PLAY) return 0;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        if (r->actor < 0 || (BattleSide_GetObjId(r->actor) != objId && r->actor != objId) || !r->beam ||
            r->beamSlot != slot || !(c = beam_cue(ri))) continue;
        if (c->type == TAG_CUE_SPHERE) {
            sphere_centre(c, muzzle);
            muzzle->y -= 0.5f;
            return 1;
        }
        if (c->type == TAG_CUE_BEAM && c->bone >= 0) {
            /* A beam leaves the hands: the pack's own emitter node is the chest for a borrowed or re-posed
               technique (measured: every lent or donor beam started at bone 17, 5-8 units, a forearm, from the
               palms). The plan's bone; for a palm, the midpoint of both palms when they are together (cupped or
               pressed hands, up to 3 units apart), else that palm (one-handed or spread poses). */
            Vec4 m = beam_origin(r->actor, c);   /* (the hand point: fingers, not the palm bone) */
            if ((c->flags & 16) && sc.tick >= c->stop) {
                /* the end flight: the back end leaves the hand and runs out along the beam */
                extern s32 TagAttack_BeamForSlot(s32, s32, Vec4 *, s32 *);
                Vec4 e; s32 age;
                f32 k = (f32)(sc.tick - c->stop + 1) / (f32)BEAM_TAIL;
                if (TagAttack_BeamForSlot(objId, slot, &e, &age)) {
                    if (k > 1.0f) k = 1.0f;
                    m.x += (e.x - m.x) * k; m.y += (e.y - m.y) * k; m.z += (e.z - m.z) * k;
                }
            }
            muzzle->x = m.x; muzzle->y = m.y; muzzle->z = m.z;
            return 1;
        }
    }
    return 0;
}
/* Fixture runs: the point a role's beam is drawn from (the beam item's muzzle, eft_j.c), traced 6940 + role. */
void TagAttack_TraceMuzzle(s32 objId, s32 slot, void *muzzle) {
    const f32 *m = (const f32 *)muzzle;
    s32 ri;
    if (!Port_TagAttackTest() || sc.phase != PH_PLAY) return;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        if (r->actor < 0 || BattleSide_GetObjId(r->actor) != objId || !r->beam || r->beamSlot != slot ||
            !(c = beam_cue(ri)) || c->type != TAG_CUE_BEAM || sc.tick < c->fire) continue;
        Port_TagAttackTrace(6940 + ri, sc.tick, (s32)(m[0] * 100.0f), (s32)(m[1] * 100.0f), (s32)(m[2] * 100.0f));
    }
}
s32 TagAttack_BeamForSlot(s32 objId, s32 slot, Vec4 *end, s32 *age) {
    s32 ri;
    if (sc.phase != PH_PLAY) return 0;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        Vec4 muzzle, aim;
        f32 prog;
        if (r->actor < 0 || (BattleSide_GetObjId(r->actor) != objId && r->actor != objId) || !r->beam ||
            r->beamSlot != slot) continue;
        c = beam_cue(ri);
        if (!c || sc.tick < c->charge) return 0;
        if (c->type == TAG_CUE_SPHERE) {
            if (sc.tick < c->fire) return 0;
            sphere_centre(c, end);
            if (age) *age = -(sc.tick - c->fire + 1);
            return 1;
        }
        muzzle = beam_origin(r->actor, c);
        plan_point(&c->at, &aim);
        if (sc.tick < c->fire) {
            f32 dx = aim.x - muzzle.x, dy = aim.y - muzzle.y, dz = aim.z - muzzle.z;
            f32 dl = sqrtf(dx * dx + dy * dy + dz * dz);
            if (dl > 1e-4f) {
                end->x = muzzle.x + dx / dl; end->y = muzzle.y + dy / dl; end->z = muzzle.z + dz / dl;
            } else *end = muzzle;
            end->w = 1;
            if (age) *age = -(10000 + (sc.tick - c->charge));
            return 1;
        }
        prog = (f32)(sc.tick - c->fire + 1) / (f32)(c->travel > 0 ? c->travel : 1);
        if (prog > 1.0f && !(c->flags & 1)) prog = 1.0f;
        if (prog > 6.0f) prog = 6.0f;
        if (!(c->flags & 1)) {
            f32 dx = aim.x - muzzle.x, dy = aim.y - muzzle.y, dz = aim.z - muzzle.z;
            f32 full_dist = sqrtf(dx * dx + dy * dy + dz * dz);
            f32 inset = full_dist * 0.20f < 3.5f * sc.scale ? full_dist * 0.20f : 3.5f * sc.scale;
            f32 d = prog * full_dist;
            if (d > full_dist - inset) d = full_dist - inset;
            prog = full_dist > 1e-4f ? d / full_dist : prog;
        } else if (prog >= 1.0f) {
            f32 dx = aim.x - muzzle.x, dy = aim.y - muzzle.y, dz = aim.z - muzzle.z;
            f32 full_dist = sqrtf(dx * dx + dy * dy + dz * dz);
            f32 min_thru = full_dist + 220.0f * sc.scale;
            if (full_dist > 1e-4f && prog * full_dist < min_thru) prog = min_thru / full_dist;
        }
        end->x = muzzle.x + (aim.x - muzzle.x) * prog;
        end->y = muzzle.y + (aim.y - muzzle.y) * prog;
        end->z = muzzle.z + (aim.z - muzzle.z) * prog;
        end->w = 1;
        if (age) *age = -(sc.tick - c->fire + 1);   /* negative: the effect makes its own start/fire events */
        return 1;
    }
    return 0;
}
/* Both attackers' beams fire at this moment (their packs add up). */
static s32 both_firing(void) {
    s32 ri, n = 0;
    for (ri = 0; ri < 2; ri++) {
        const TagPlanCue *c = sc.role[ri].actor >= 0 ? beam_cue(ri) : 0;
        n += c && c->type == TAG_CUE_BEAM && sc.tick >= c->fire;
    }
    return n == 2;
}
/* 1 when objId's technique slot is a tag attack's firing beam (not a sphere): eft_j.c draws it at full size. */
s32 TagAttack_IsTagBeam(s32 objId, s32 slot) {
    s32 ri;
    if (sc.phase != PH_PLAY) return 0;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        if (r->actor < 0 || (BattleSide_GetObjId(r->actor) != objId && r->actor != objId) || !r->beam ||
            r->beamSlot != slot || !(c = beam_cue(ri))) continue;
        return c->type == TAG_CUE_BEAM;
    }
    return 0;
}
static s32 father_son_galick(void) {
    const char *name = tagPlans[sc.plan].name;
    return !strcmp(name, "father_son_galick") || !strcmp(name, "bt4_super_galick_pair");
}
/* The Galick entrance and the charge both carry the same six-second
   stream event. Play one bed under the two shots at half input volume.
   Other characters, other moves and the finishing burst stay untouched. */
s32 TagAttack_GalickStream(s32 objId, Vec4 *pos) {
    extern void StreamSe_Play(s32, s32, s32, s32);
    s32 vol, pan, ri;
    if (sc.phase != PH_PLAY || !father_son_galick()) return 0;
    for (ri = 0; ri < TAG_ROLES; ++ri) {
        if (sc.role[ri].actor < 0 || role_obj_id(ri) != objId) continue;
        if (!sc.galickStream) {
            sc.galickStream = 1;
            BtlCharSnd_CalcVolPan(pos, &vol, &pan, 200.0f, 1500.0f);
            StreamSe_Play(0, 0x8D3D, vol / 2, pan);
        }
        return 1;
    }
    return 0;
}
/* Width factor of a tag beam (the plan's scale keys; 1 for every other beam). */
f32 TagAttack_BeamWidth(s32 objId, s32 slot) {
    s32 ri;
    if (sc.phase != PH_PLAY) return 1.0f;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        f32 s;
        if (r->actor < 0 || (BattleSide_GetObjId(r->actor) != objId && r->actor != objId) || !r->beam ||
            r->beamSlot != slot || !(c = beam_cue(ri))) continue;
        s = TagPlan_BeamScale(c, (f32)sc.tick);
        if (c->type == TAG_CUE_SPHERE) {
            s = s * sc.scale / (r->sphereBeam ? SPHERE_UNITS_BEAM : SPHERE_UNITS);
            return s > 0.05f ? (s < 40.0f ? s : 40.0f) : 0.05f;
        }
        /* above 1.0 a tag beam grows by 0.45x (matching PCSX2); dual beams stay slightly slimmer */
        if (s > 1.0f) s = 1.0f + (s - 1.0f) * 0.45f;
        if (both_firing()) s *= r->borrowed ? 0.55f : 0.75f;
        return s > 0.05f ? (s < 4.0f ? s : 4.0f) : 0.05f;
    }
    return 1.0f;
}
/* ---- the game's own Spirit Bomb and Big Bang Attack ----------------------------------------------------- */
/* The Team Spirit Bomb's big sphere is its maker's own ultimate effect: Goku (End)'s Super Spirit Bomb (0x2E8, a
   rush shot, effect type 9). His pack is lent into his effect slot 5 (as a lent beam is) and driven by the plan's
   clock through the technique events the normal move's animation gives (eft_k.c, EftTechEvtTask_UpdateNormal):
   START when the cue starts (the gathering on effect node 54 above his head, the ball growing by the pack's own
   scale keys to its own size), FIRE at the throw (the first path key that no longer follows him), END at the
   impact (the last path key), where the technique's own impact effect is spawned (definition impactFx /
   impactScale, as its hit spawns it). After the throw the ball flies the plan's path (TagAttack_BallPos).
   Cooperation Between Rivals' energy ball (a sphere of 4.5..20 units) is its maker's own Big Bang Attack (Vegeta
   (Super Saiyan 2)'s Blast 2, 0x14E, a blast, type 0) the same way: START at the cue's start on the technique's
   own emitter nodes (his palm), FIRE when the plan lets go of it (its last key on him), END and its own explosion
   (impactFx) where the plan's path ends.
   No hit record (definition flag 1 cleared): the plan's hits keep doing the damage. The stage's dark wash is the
   scene's own (begin_dash), the same StgTint slot the normal move darkens.
   Fallback: build with TAG_REAL_SPIRIT_BOMB 0 (or a maker without such a pack) and the redrawn ball (bb_*,
   BB_SPIRIT / BB_ENERGY) is drawn instead. */
#ifndef TAG_REAL_SPIRIT_BOMB
#define TAG_REAL_SPIRIT_BOMB 1
#endif
#define RB_NODE 54
#define RB_LIFT 60.0f   /* Goku (End)'s gathered body sits this far above the node (its part offset; y grows downwards) */
#define RB_SPIRIT 1     /* rb.kind: the Super Spirit Bomb */
#define RB_ENERGY 2     /* rb.kind: the Big Bang Attack */
static struct {
    s32 tried, on, plan, cue, ri, actor, slot, type, kind, fire, impact, sent, boomed, offSet, swept, met, parted;
    Vec4 off, last;
    EftShotParam param;
} rb;
/* a sphere with a path that is neither a soft glow nor a ring: 20+ units the Spirit Bomb, 4.5+ an energy ball */
static s32 rb_cue_kind(const TagPlanCue *c) {
    s32 k;
    f32 maxr = 0;
    if (c->type != TAG_CUE_SPHERE || (c->flags & 6) || c->scales <= 0 || c->paths < 2 || !c->path) return 0;
    for (k = 0; k < c->scales; k++) if (c->scale[k][1] > maxr) maxr = c->scale[k][1];
    return maxr >= 20.0f ? RB_SPIRIT : maxr > 4.5f ? RB_ENERGY : 0;
}
static s32 rb_is(s32 objId, s32 slot) {
    return rb.on && slot == 5 && sc.phase == PH_PLAY && (objId == rb.actor || objId == BattleSide_GetObjId(rb.actor));
}
static void rb_drop(void) {
    if (rb.on) {
        EftHSlot *s = EftShot_GetSlot(rb.actor, 5);
        s32 oldPool = BtlPool_GetCurrent();
        EftShot_SetCharPool(rb.actor);
        if (s->task) BtlTask_Kill(s->task);
        BtlPool_SetCurrent(oldPool);
        memset(s, 0, sizeof(*s));
        trace(EV_CUE, 262, rb.actor, sc.tick);
    }
    memset(&rb, 0, sizeof(rb));
}
#include "battle/eft_ae.h"   /* (BtlTask, BtlTaskList: rb_sweep) */
/* the maker: whom the gathering follows (role, -1 none); *lastKey = its last path key on him */
static s32 rb_maker(const TagPlanCue *c, s32 *lastKey) {
    s32 k, ri = -1;
    *lastKey = -1;
    for (k = 0; k < c->paths; k++) {
        const TagPlanPoint *pt = &c->path[k].at;
        if (pt->kind == TAG_POINT_TRACKED && pt->w[TAG_ROLE_VICTIM] <= 0 &&
            (pt->w[TAG_ROLE_LEAD] > 0 || pt->w[TAG_ROLE_PARTNER] > 0)) {
            *lastKey = k;
            if (ri < 0) ri = pt->w[TAG_ROLE_LEAD] >= pt->w[TAG_ROLE_PARTNER] ? TAG_ROLE_LEAD : TAG_ROLE_PARTNER;
        }
    }
    return ri;
}
/* At the scene's start: the maker's own technique effects still running from the fight before the call (a
   volley caught in its charge by the call) end. Technique events are per fighter, not per slot: the lent
   ball's START / FIRE / END restarted, fired and ended such a leftover with it (Vegeta (Super Saiyan 2)'s
   Blast 2 volley as the partner: a yellow-white glare and rays over his whole charge, its shots glowing at the
   enemy in the flight). Only instance tasks of slots 0..4 are ended; the slots stay usable. */
static void rb_sweep(void) {
    extern void BtlTask_SetDead(BtlTask *);
    extern EftShotClassRow gEftShotClass[11];
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i, k, last, ri, n = 0, mask = 0;
    for (i = 0; i < p->cues; i++) {
        if (!rb_cue_kind(&p->cue[i]) || (ri = rb_maker(&p->cue[i], &last)) < 0 || sc.role[ri].actor < 0) continue;
        for (k = 0; k < 5; k++) {
            EftHSlot *s = EftShot_GetSlot(sc.role[ri].actor, k);
            BtlTaskList *l = s && s->task && s->param ? (BtlTaskList *)s->task->children : 0;
            BtlTask *t;
            for (t = l ? l->head : 0; t; t = t->next)
                if ((void *)t->cls == (void *)gEftShotClass[s->param->type + 1].inst) { BtlTask_SetDead(t); n++; mask |= 1 << k; }
        }
        trace(EV_CUE, 266, n, mask);   /* (leftover technique effects of the maker ended, their slots) */
        return;
    }
}
static void rb_start(s32 idx, s32 kind) {
    const TagPlanCue *c = &tagPlans[sc.plan].cue[idx];
    EftHSlot *src = 0, *s;
    EftHStartArg request;
    s32 k, last = -1, ri = -1, slot, found = -1, oldPool, oldSlot;
    Role *r;
    ri = rb_maker(c, &last);
    if (ri < 0 || last + 1 >= c->paths) { trace(EV_CUE, 260, -1, sc.tick); return; }
    r = &sc.role[ri];
    if (r->actor < 0 || r->borrowed) { trace(EV_CUE, 260, -2, sc.tick); return; }
    for (slot = 2; slot <= 4 && found < 0; slot++) {
        EftHSlot *fx = EftShot_GetSlot(r->actor, slot);
        if (fx && fx->pack && fx->param &&
            (kind == RB_SPIRIT ? fx->param->type == 9 && fx->param->id == 0x2E8 :
                                 fx->param->type == 0 && fx->param->id == 0x14E)) { src = fx; found = slot; }
    }
    if (!src) { trace(EV_CUE, 260, -3, sc.tick); return; }
    rb.param = *src->param;
    /* emitter nodes from the parameters: the Spirit Bomb gathers above his head, the Big Bang Attack in the hand
       the plan throws it from (the bone of its last key on him; on the technique's own node 3 it glowed at his side, away from that hand) */
    rb.param.flags |= 4;
    for (k = 0; k < 6; k++) rb.param.unkE[k] = kind == RB_SPIRIT ? RB_NODE : c->path[last].at.bone;
    rb.param.flags &= ~1;   /* no hit record */
    s = EftShot_GetSlot(r->actor, 5);
    *s = *src; s->param = &rb.param; s->chr = r->actor; s->task = 0;
    s->arg.chr = r->actor; s->arg.slot = 5;
    oldPool = BtlPool_GetCurrent();
    EftShot_SetCharPool(r->actor); EftShot_CreateSlotTask(r->actor, 5);
    request = s->arg;
    request.time = (f32)(c->path[c->paths - 1].t - sc.tick + 3 * HZ) / (f32)HZ;
    request.unk14 = rb.param.unk34; request.unk18 = 0;   /* its own speed; no homing (the plan steers it) */
    oldSlot = EftShot_GetCurSlot(r->actor);
    EftShot_Start(&request);
    EftShot_SetCurSlot(r->actor, oldSlot); BtlPool_SetCurrent(oldPool);
    rb.on = 1; rb.plan = sc.plan; rb.cue = idx; rb.ri = ri; rb.actor = r->actor; rb.slot = found;
    rb.type = rb.param.type; rb.kind = kind; rb.impact = c->path[c->paths - 1].t;
    /* the throw: the Spirit Bomb on the first key off its maker, the energy ball as the plan lets go of it */
    rb.fire = kind == RB_SPIRIT ? c->path[last + 1].t : c->path[last].t;
    trace(EV_CUE, 260, rb.param.id, rb.type * 1000 + found);
    trace(EV_CUE, 261, rb.param.unk40 * 1000 + rb.param.unk42, (s32)(rb.param.unk50 * 100.0f) * 10000 + (s32)(rb.param.unk54 * 100.0f));
}
/* The technique events of the lent Spirit Bomb on the plan's clock (eft_k.c); 0: not this effect. */
s32 TagAttack_BallEvents(s32 objId, s32 slot, u32 *ev) {
    if (!rb_is(objId, slot)) return 0;
    *ev = 0;
    if (!(rb.sent & 1)) { *ev |= 0x200; rb.sent |= 1; }
    if (rb.type == 0 && !(rb.sent & 2) && sc.tick >= rb.fire - 2) { *ev |= 0x4000; rb.sent |= 2; }
    if (!(rb.sent & 4) && sc.tick >= rb.fire) { *ev |= 0x400; rb.sent |= 4; }
    if (!(rb.sent & 8) && sc.tick >= rb.impact) { *ev |= 0x800; rb.sent |= 8; }
    if (*ev) trace(EV_CUE, 264, (s32)*ev, sc.tick);
    return 1;
}
/* After the throw the ball flies the plan's path: from where the game threw it (node 54) onto the plan's
   impact point (eft_k.c rush shot, eft_j.c blast); 0: not this effect. */
s32 TagAttack_BallPos(s32 objId, s32 slot, void *pos) {
    f32 *p = (f32 *)pos, u;
    Vec4 cc;
    if (!rb_is(objId, slot) || !(rb.sent & 4)) return 0;
    sphere_centre(&tagPlans[rb.plan].cue[rb.cue], &cc);
    if (!rb.offSet) {
        Vec4 n;
        if (rb.kind == RB_ENERGY) {
            /* the Big Bang Attack leaves from where the game let it go (its head at the fire event), else from
               the plan's own hold point */
            if (p[0] != 0 || p[1] != 0 || p[2] != 0) { n.x = p[0]; n.y = p[1]; n.z = p[2]; } else n = cc;
        } else {
            BtlCharApi_GetNodePos(BattleSide_GetObjId(rb.actor), RB_NODE, &n);
            /* the gathered ball's parts sit RB_LIFT above the node (their own offset, direction up): the throw
               leaves from there (from the node itself the thrown ball swallowed its thrower while the plan's path
               is slow) */
            n.y -= RB_LIFT;
        }
        rb.offSet = 1;
        rb.off.x = n.x - cc.x; rb.off.y = n.y - cc.y; rb.off.z = n.z - cc.z;
        trace(EV_CUE, 265, (s32)(rb.off.x * 100.0f), (s32)(rb.off.y * 100.0f));
    }
    u = rb.impact > rb.fire ? (f32)(sc.tick - rb.fire) / (f32)(rb.impact - rb.fire) : 1.0f;
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    p[0] = cc.x + rb.off.x * (1 - u); p[1] = cc.y + rb.off.y * (1 - u); p[2] = cc.z + rb.off.z * (1 - u);
    rb.last.x = p[0]; rb.last.y = p[1]; rb.last.z = p[2]; rb.last.w = 1;
    return 1;
}
/* A sphere cue's radius now (its radius keys, linear between them). */
static f32 cue_radius(const TagPlanCue *c) {
    s32 k = 0;
    f32 u;
    if (c->scales <= 0) return 0.0f;
    while (k + 1 < c->scales && c->scale[k + 1][0] <= (f32)sc.tick) k++;
    if (k + 1 >= c->scales || c->scale[k + 1][0] <= c->scale[k][0] || (f32)sc.tick <= c->scale[k][0]) return c->scale[k][1];
    u = ((f32)sc.tick - c->scale[k][0]) / (c->scale[k + 1][0] - c->scale[k][0]);
    return c->scale[k][1] + (c->scale[k + 1][1] - c->scale[k][1]) * u;
}
/* The Big Bang Attack's charge rests on his hands, never inside his body (eft_j.c EftBlast_Update, after the
   node pass): until the throw, every emitter node of the lent blast is set each update to the ball's centre:
   the midpoint of both hands while he holds it with both (until the hands, having met within 3 units, part
   beyond 5), then the throwing hand (the plan's bone of its last key on him); the centre sits half the plan
   sphere's radius out from the hands, away from his chest. */
void TagAttack_BallHold(s32 objId, s32 slot, void *nodes, f32 drawScale) {
    const TagPlanCue *c;
    Vec4 rh, lh, ch, a, n;
    f32 d, rad, dl;
    s32 k, left, last;
    u8 *nb = (u8 *)nodes;
    if (!rb_is(objId, slot) || rb.kind != RB_ENERGY || (rb.sent & 4)) return;
    c = &tagPlans[rb.plan].cue[rb.cue];
    rb_maker(c, &last);
    left = last >= 0 && c->path[last].at.bone == 45;
    rh = hand_mean(rb.actor, 0); lh = hand_mean(rb.actor, 1); ch = bone_pos(rb.actor, 17);
    d = dist3(&rh, &lh);
    if (d < 3.0f) rb.met = 1;
    if (rb.met && d > 5.0f) rb.parted = 1;
    if (!rb.parted) { a.x = (rh.x + lh.x) * 0.5f; a.y = (rh.y + lh.y) * 0.5f; a.z = (rh.z + lh.z) * 0.5f; }
    else a = left ? lh : rh;
    rad = cue_radius(c);
    n.x = a.x - ch.x; n.y = a.y - ch.y; n.z = a.z - ch.z;
    dl = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
    if (dl > 0.01f) { a.x += n.x / dl * 0.5f * rad; a.y += n.y / dl * 0.5f * rad; a.z += n.z / dl * 0.5f * rad; }
    a.w = 1;
    if (hold_exp(78) || hold_exp(79)) {   /* (measure: the node centre the game chose, the centre now, hands, chest, head) */
        Vec4 hd = bone_pos(rb.actor, 47), cc;
        const f32 *o = (const f32 *)(nb + 0x20);
        sphere_centre(c, &cc);
        Port_TagAttackTrace(7800, sc.tick, (s32)(o[0] * 100.0f), (s32)(o[1] * 100.0f), (s32)(o[2] * 100.0f));
        Port_TagAttackTrace(7801, sc.tick, (s32)(a.x * 100.0f), (s32)(a.y * 100.0f), (s32)(a.z * 100.0f));
        Port_TagAttackTrace(7802, sc.tick, (s32)(rh.x * 100.0f), (s32)(rh.y * 100.0f), (s32)(rh.z * 100.0f));
        Port_TagAttackTrace(7803, sc.tick, (s32)(lh.x * 100.0f), (s32)(lh.y * 100.0f), (s32)(lh.z * 100.0f));
        Port_TagAttackTrace(7804, sc.tick, (s32)(ch.x * 100.0f), (s32)(ch.y * 100.0f), (s32)(ch.z * 100.0f));
        Port_TagAttackTrace(7805, sc.tick, (s32)(hd.x * 100.0f), (s32)(hd.y * 100.0f), (s32)(hd.z * 100.0f));
        Port_TagAttackTrace(7806, sc.tick, (s32)(drawScale * 1000.0f), (s32)(rad * 100.0f), rb.met + 2 * rb.parted);
        Port_TagAttackTrace(7807, sc.tick, (s32)(cc.x * 100.0f), (s32)(cc.y * 100.0f), (s32)(cc.z * 100.0f));
    }
    if (hold_exp(79)) return;   /* (79: the game's own node placement, for the before numbers) */
    for (k = 0; k < 6; k++) {
        *(Vec4 *)(nb + 0x20 + k * 0x40) = a;
        *(Vec4 *)(nb + 0x40 + k * 0x40) = a;
        *(Vec4 *)(nb + 0x1A0 + k * 0x20) = a;
    }
}
/* The technique's own impact effect where the ball lands. */
static void rb_explode(void) {
    const TagPlanCue *c = &tagPlans[rb.plan].cue[rb.cue];
    ImpactArg arg;
    Vec4 b;
    f32 dx, dy, dz, dl;
    memset(&arg, 0, sizeof(arg));
    if (rb.offSet) arg.pos = rb.last; else sphere_centre(c, &arg.pos);
    arg.pos.w = 1;
    plan_point(&c->path[c->paths - 2].at, &b);
    dx = b.x - arg.pos.x; dy = b.y - arg.pos.y; dz = b.z - arg.pos.z;
    dl = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dl > 1e-4f) { arg.dir.x = dx / dl; arg.dir.y = dy / dl; arg.dir.z = dz / dl; } else arg.dir.y = -1;
    arg.objId = BattleSide_GetObjId(rb.actor);
    /* as the hit handler does (eft_a.c EftHit_SpawnTechImpact): on a fighter impactFx / impactScale; a technique
       without one (Goku (End)'s: -1) lands on the stage there (the plan's ball ends on the ground): groundFx /
       groundScale */
    if (rb.param.unk40 >= 0) {
        arg.id = rb.param.unk40;
        EftImpact_SpawnBlast(&arg, rb.param.unk50 > 0 ? rb.param.unk50 : 1.0f, 0.5f);
    } else if (rb.param.unk42 >= 0) {
        arg.id = rb.param.unk42;
        EftImpact_SpawnBlast(&arg, rb.param.unk54 > 0 ? rb.param.unk54 : 1.0f, 1.0f);
    } else arg.id = -1;
    trace(EV_CUE, 263, arg.id, sc.tick);
}
static void rb_update(void) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i;
    if (!TAG_REAL_SPIRIT_BOMB || sc.phase != PH_PLAY) return;
    if (!rb.swept) { rb.swept = 1; rb_sweep(); }
    if (!rb.tried) {
        for (i = 0; i < p->cues; i++) {
            const TagPlanCue *c = &p->cue[i];
            s32 kind = rb_cue_kind(c);
            if (kind && sc.tick >= c->t && sc.tick < c->t1) { rb.tried = 1; rb_start(i, kind); break; }
        }
    }
    if (rb.on && !rb.boomed && sc.tick >= rb.impact) { rb.boomed = 1; rb_explode(); }
}
static void beam_update(s32 ri) {
    Role *r = &sc.role[ri];
    const TagPlanCue *c = beam_cue(ri);
    BtlMgrChr *ch = BtlChar_Get(r->actor);
    if (!c) {
        if (r->beam) { r->beam = 0; drop_borrowed(r); trace(EV_CUE, 200 + ri, 0, sc.tick); }
        r->beamFire = 0; r->beamStarted = 0;
        return;
    }
    /* (a plan-named technique, flag 4, is started on the fire tick: its pack opens with its own charge burst, a
       white-out of the close charge shot when started at the charge tick; the plan's charge glow covers the charge.
       Flag 8: so is a lent pack, for a fighter without a beam of his own: its charge is the lender's sprite
       animations, which keep their own colours under the plan's tint (Goku's blue Kamehameha ball on Vegeta's
       hands in the Final Kamehameha); his own pack still charges from the charge tick) */
    if (!r->beamStarted && c->type == TAG_CUE_BEAM && sc.tick >= c->charge && !(c->flags & 4) &&
        !((c->flags & 8) && beam_slot(r->actor) < 2)) {
        r->beamStarted = 1;
        r->beamSlot = (c->flags & 4) ? -1 : beam_slot(r->actor);   /* (4: the plan's named technique, lent) */
        if (r->beamSlot >= 2) BtlChar_SetFxBit(ch, 0x3C + r->beamSlot);
        else if (borrow_beam(ri)) r->beamSlot = 5;
        else r->beamSlot = -1;
        r->beam = r->beamSlot >= 2;
    }
    if (sc.tick < c->fire) return;
    if (!r->beamFire && c->type == TAG_CUE_SPHERE) {
        r->beamFire = 1; r->beamStarted = 1; r->beamSlot = -1;
        trace(EV_CUE, 210 + ri, -2, sc.tick);
        return;
    }
    if (!r->beamFire) {
        r->beamFire = 1;
        if (!r->beamStarted) {
            r->beamStarted = 1;
            r->beamSlot = (c->type == TAG_CUE_BEAM && (c->flags & 4)) ? -1 : beam_slot(r->actor);
            if (c->type == TAG_CUE_SPHERE) {
                EftHSlot *u = EftShot_GetSlot(r->actor, 4);
                if (u && u->pack && u->param && u->param->type == 0) r->beamSlot = 4;
                r->sphereBeam = r->beamSlot >= 2 && BtlSuper_GetType(ch, r->beamSlot) == 2;
            }
            if (c->type == TAG_CUE_SPHERE && r->beamSlot < 2) { r->beamSlot = -1; r->beam = 0; trace(EV_CUE, 210 + ri, -1, sc.tick); return; }
            if (r->beamSlot >= 2) BtlChar_SetFxBit(ch, 0x3C + r->beamSlot);
            else if (borrow_beam(ri)) r->beamSlot = 5;
            else r->beamSlot = -1;
            r->beam = r->beamSlot >= 2;
        }
        /* The joining Galick Gun already plays its own firing sample. */
        if (c->type != TAG_CUE_SPHERE && !(ri == TAG_ROLE_PARTNER && father_son_galick()))
            BtlCharSnd_PlayCommon(ch, 51);
        trace(EV_CUE, 210 + ri, r->beamSlot, sc.tick);
        if (r->beam) {
            EftHSlot *fx = EftShot_GetSlot(r->actor, r->beamSlot);
            if (fx && fx->param) trace(EV_CUE, 240 + ri, *(s16 *)((u8 *)fx->param + 0x40), (s32)(*(f32 *)((u8 *)fx->param + 0x50) * 100.0f));
        }
    }
}
static Vec4 bone_pos(s32 actor, s32 bone) {
    Vec4 v;
    BtlCharApi_GetNodePos(actor_obj_id(actor), bone, &v);
    return v;
}
static const TagPlanCue *lateHit;   /* a first-tick hit whose burst waits for the placed fighters */
static const TagPlanCue *pendingHit[TAG_ROLES];   /* a hit's spark, put on the striker's limb as posed this tick */
static const TagPlanCue *pendingContact[TAG_ROLES];   /* a blow on the victim this tick: its contact (contact_snap) */
/* A heavy blow (the bigger impact): a hit the plan marks heavy that also holds the picture 5 ticks or more (its
   hitstop at the same tick). Plans mark nearly every blow heavy (ssj4_final: all 8), so the flag alone is not it. */
#define IMPACT_FRAME 0.02f   /* largest impact scale per unit of camera distance (a heavy burst 25 units from
                                    the eye: 0.5 instead of 0.77; wide shots keep the game's size) */
static s32 big_blow(const TagPlanCue *h) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i;
    if (!(h->flags & 1)) return 0;
    for (i = 0; i < p->cues; i++)
        if (p->cue[i].type == TAG_CUE_HITSTOP && p->cue[i].t == h->t && p->cue[i].frames >= 5) return 1;
    return 0;
}
static void spark(s32 actor, s32 bone, const TagPlanCue *h, s32 target) {
    ImpactArg arg;
    s32 flags = h->flags;
    if (probe_bit(256)) return;
    BtlMovePose *p = pose_of(actor);
    memset(&arg, 0, sizeof(arg));
    arg.pos = bone_pos(actor, bone);
    {
        /* A limb far from the body it strikes (another cast's reach) sparks on that body. */
        Vec4 t = bone_pos(target, 17);
        f32 dx = t.x - arg.pos.x, dy = t.y - arg.pos.y, dz = t.z - arg.pos.z;
        if ((flags & 2) || dx * dx + dy * dy + dz * dz > 12.0f * 12.0f) {   /* (2: a blast landing, always on the body) */
            arg.pos.x = t.x - sinf(p->rot.y) * 3.0f; arg.pos.y = t.y; arg.pos.z = t.z - cosf(p->rot.y) * 3.0f;
        }
    }
    arg.pos.w = 1;
    arg.dir.x = sinf(p->rot.y); arg.dir.z = cosf(p->rot.y); arg.dir.w = 0;
    /* The game's own melee impact: what an attack animation's impact event starts (BtlFx_HandleImpactEvents), the
       light flash 15 or the heavy burst 16, sized by the STRIKER's body (scale 0.75 x its height share, at least
       0.525), as the game and the PCSX2 player do. It was 16 on every blow sized by the victim's body: a large
       victim (Omega Shenron, 1.9) got a burst that hid both fighters. */
    arg.id = big_blow(h) ? 16 : 15;
    arg.objId = actor_obj_id(actor);
    if (hold_exp(77))   /* (contact probe: where the spark goes) */
        Port_TagAttackTrace(7760, sc.tick, (s32)(arg.pos.x * 100.0f), (s32)(arg.pos.y * 100.0f), (s32)(arg.pos.z * 100.0f));
    {   /* the game's size (EftImpact_Init), held to IMPACT_FRAME x the camera's distance: the plan's close shots sit
           a few units from the blow, where the game's burst would cover the fighters */
        Vec4 eye, look;
        f32 roll, s = BtlScene_GetCharScale(arg.objId), dist = 0.0f;
        if (s < 0.7f) s = 0.7f;
        s *= 0.75f;
        if (scene_camera(&eye, &look, &roll)) {
            f32 ex = eye.x - arg.pos.x, ey = eye.y - arg.pos.y, ez = eye.z - arg.pos.z;
            dist = sqrtf(ex * ex + ey * ey + ez * ez);
            if (s > IMPACT_FRAME * dist) s = IMPACT_FRAME * dist;
        }
        trace(EV_CUE, 700 + arg.id, (s32)(s * 1000.0f), (s32)(dist * 10.0f));
        EftImpact_SpawnHitScaled(&arg, s);
    }
}
static s32 sacrifice_actor(void) {
    const TagPlanCue *nc = nelson_cue();
    if (nc && (u32)nc->role < TAG_ROLES && sc.role[(s32)nc->role].actor >= 0)
        return sc.role[(s32)nc->role].actor;
    return sc.role[sc.swapColours ? TAG_ROLE_PARTNER : TAG_ROLE_LEAD].actor;
}
static void pay(s32 source, s32 flags, s32 weight) {
    s32 due;
    sc.weight += weight;
    if (sc.weight > 10000) sc.weight = 10000;
    due = (s32)((f32)(sc.budget > 0 ? sc.budget - 1 : 0) * sc.weight / 10000.0f) - sc.paid;
    if (due <= 0) return;
    sc.paid += due;
    TagBalance_Damage(BtlChar_Get(sc.victim), due, flags, source);
    trace(EV_DAMAGE, due, sc.paid, BtlMember_GetActiveGauge(BtlChar_Get(sc.victim))->health);
}
static s32 fire_sphere_blast(const TagPlanCue *c, s32 k0) {
    s32 r0 = -1, r1 = -1, k, shooter, target, objId, type, life;
    BtlMgrChr *ch;
    BobjObj *obj;
    Vec4 from, to, p0, p1;
    f32 dx, dy, dz, dist, y, p, rl;
    TagKiBlastArg arg;
    if ((c->flags & 2) || !c->path || k0 < 0 || k0 + 1 >= c->paths || c->paths > 3) return 0;
    if (c->path[k0].at.kind != TAG_POINT_TRACKED || c->path[k0 + 1].at.kind != TAG_POINT_TRACKED) return 0;
    if (c->path[k0].t != sc.tick || c->path[k0].t >= c->path[k0 + 1].t) return 0;
    if (c->scales <= 0) return 0;
    for (k = 0; k < c->scales; k++) if (c->scale[k][1] > 3.5f) return 0;
    for (k = 0; k < TAG_ROLES; k++) {
        if (c->path[k0].at.w[k] > 0 && r0 < 0) r0 = k;
        if (c->path[k0 + 1].at.w[k] > 0 && r1 < 0) r1 = k;
    }
    if ((r0 != TAG_ROLE_LEAD && r0 != TAG_ROLE_PARTNER) || r1 < 0 || r1 == r0) return 0;
    shooter = sc.role[r0].actor; target = sc.role[r1].actor;
    if (shooter < 0 || target < 0) return 0;
    ch = BtlChar_Get(shooter); obj = BtlChar_GetObj(ch);
    if (!obj) return 0;
    type = BtlKiBlast_GetTypeOf(ch, 0);
    if (type >= 2) return 0;
    objId = BattleSide_GetObjId(shooter);
    if (!EftChar_GetList(objId, type == 0 ? 1 : 2)) return 0;
    plan_point(&c->path[k0].at, &from);
    plan_point(&c->path[k0 + 1].at, &to);
    root_world(r1, (f32)c->path[k0].t, &p0, &y, &p, &rl);
    root_world(r1, (f32)c->path[k0 + 1].t, &p1, &y, &p, &rl);
    to.x += p1.x - p0.x; to.y += p1.y - p0.y; to.z += p1.z - p0.z;
    dx = to.x - from.x; dy = to.y - from.y; dz = to.z - from.z;
    dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist < 1.0f || dist > 4000.0f) return 0;
    {
        s32 dt = c->path[k0 + 1].t - c->path[k0].t;
        s32 steps = dt > 1 ? dt - 1 : 1;
        /* EftKiBlast_Update skips position step on frame 0 (!STARTED), then steps `life - 1` times before ENDING. */
        life = steps + 1;
        if (life > 255) life = 255;
        memset(&arg, 0, sizeof(arg));
        arg.dir.x = dx / dist; arg.dir.y = dy / dist; arg.dir.z = dz / dist; arg.dir.w = 1.0f;
        arg.srcId = (s16)objId; arg.objId = (s16)objId; arg.node = c->path[k0].at.bone;
        arg.unk16 = *(s16 *)obj->xf.unkD4;
        arg.type = (u8)type; arg.unk1B = (u8)BtlKiBlast_GetUnk3Of(ch, 0);
        arg.life = (s16)life; arg.speed = (dist * 0.94f) / (f32)steps;
        arg.radius = BtlKiBlast_GetUnk28Of(ch, 0); arg.unk2C = BtlKiBlast_GetUnk2COf(ch, 0);
        arg.unk34 = 1;
        tagKiBlastFiring = 1;
        EftKiBlast_Fire(arg);
        tagKiBlastFiring = 0;
    }
    return 1;
}
/* A voice line of the plan: the technique call the plan names for the speaker's character on this disc (c->voice),
   else the cue's own line (c->id, a character voice line; 0 none). One line at a time in the cast: while any of the
   three still speaks, the cue is dropped (a line is never cut short or played over another). During a fusion the
   lead's lines are the fusion's own voice, from the fusion. */
static void play_line(const TagPlanCue *c) {
    s32 ri = c->role >= 0 ? (s32)c->role : TAG_ROLE_LEAD;
    s32 chara = role_chara(ri), line = c->id, disc = PortGame_IsBT4() ? 2 : 1, named = 0, i;
    const u8 *v;
    BobjObj *vobj;
    for (v = c->voice; v && v[0]; v += 3)
        if (v[0] == disc && v[1] == chara) { line = v[2]; named = 1; break; }
    if (line <= 0 || sc.role[ri].actor < 0) return;
    for (i = 0; i < TAG_ROLES; i++)
        if (sc.role[i].actor >= 0 && !Voice_IsStopped(sc.role[i].actor)) return;
    if (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0) {
        Vec4 pos;
        s32 vol, pan;
        BtlCharApi_GetNodePos(sc.fusionObj, 0x30, &pos);
        BtlCharSnd_CalcVolPan(&pos, &vol, &pan, 200.0f, 1500.0f);
        Voice_PlayCharaEx(sc.role[ri].actor, chara, line, vol, pan);
    } else {
        BtlCharSnd_PlayVoice(BtlChar_Get(sc.role[ri].actor), line);
    }
    vobj = role_obj(ri);
    BtlObj_SetSubState(vobj, 0, 0);
    if (named && (c->flags & 1)) BtlObj_SetSubState(vobj, 2, line);   /* the call's own lip track */
    else BtlObj_SetSubState(vobj, 4, 0);
    sc.role[ri].talkUntil = sc.tick + 40;
    sc.role[ri].faceSet = -1;
}
static void fire_cue(const TagPlanCue *c) {
    s32 actor = c->role >= 0 ? sc.role[(s32)c->role].actor : sc.role[TAG_ROLE_LEAD].actor;
    BtlMgrChr *ch = BtlChar_Get(actor);
    s32 i;
    switch (c->type) {
    case TAG_CUE_HIT: {
        s32 on = c->role2 >= 0 ? sc.role[(s32)c->role2].actor : sc.victim;
        if (!(c->flags & 4)) {
            if (sc.wall <= 1) {
                /* a hit on the scene's first tick (the dash's blow): the fighters still stand where the dash ended
                   and are placed on the plan's stage by this update, so its burst was left behind off camera; it
                   is shown on the next update, on the placed fighters */
                lateHit = c;
            } else {
                /* the cues run before this tick's poses: the spark waits for the striker's pose of this tick
                   (its limb is on the body at the contact tick, still 4-8 units short of it on the one before) */
                pendingHit[(s32)c->role] = c;
            }
        }
        if (sc.wall > 1 && on == sc.victim) pendingContact[(s32)c->role] = c;   /* (with or without a spark) */
        if (on == sc.victim) pay(actor, HIT_FLAGS, (s32)(c->share * 100.0f + 0.5f));
        break;
    }
    case TAG_CUE_SFX: BtlCharSnd_PlayCommon(ch, c->id); break;
    case TAG_CUE_VOICE: play_line(c); break;
    case TAG_CUE_SHAKE:
        for (i = 0; i < 4; i++) if (sc.wall >= sc.shakeAt[i] + sc.shakeLen[i]) break;
        if (i < 4) { sc.shakeAt[i] = sc.wall; sc.shakeLen[i] = c->frames; sc.shakeAmp[i] = c->strength; }
        break;
    case TAG_CUE_HITSTOP: sc.hold += c->frames; break;
    case TAG_CUE_CHARGE: {
        /* a ki charge's start (the game's charge start sound) and, at t1, its full-charge burst as the game's max
           power does it (btl_act_c.c action 0x37): request 8 (the aura's peak, the charge particles' burst), light
           rays from the body (request 0x18, the transformation's), the max power sound */
        extern s32 BtlParam_GetChargeStartSound(BtlMgrChr *), BtlParam_GetMaxPowerSound(BtlMgrChr *);
        if (c->role < 0 || sc.role[(s32)c->role].hidden) break;
        if (!(c->flags & 1)) {
            if (c->flags & 4) BtlCharSnd_PlayCommon(ch, BtlParam_GetChargeStartSound(ch));
            break;
        }
        BtlChar_SetFxBit(ch, 8);
        if (c->flags & 2) BtlChar_SetFxBit(ch, 0x18);
        if (c->flags & 4) BtlCharSnd_PlayCommon(ch, BtlParam_GetMaxPowerSound(ch));
        break;
    }
    case TAG_CUE_FLASH:
        sc.flashAt = sc.wall; sc.flashLen = c->frames; sc.flashPeak = c->peak;
        sc.flashRgb[0] = c->rgb[0]; sc.flashRgb[1] = c->rgb[1]; sc.flashRgb[2] = c->rgb[2];
        if (c->flags & 1) sc.flashRgb[0] = sc.flashRgb[1] = sc.flashRgb[2] = 255;
        break;
    case TAG_CUE_VANISH: {
        Role *r = &sc.role[(s32)c->role];
        s32 isFus = (c->role == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0);
        if (!(c->flags & 1)) {
            if (!r->hidden) { r->hadHidden = BtlChar_TestFlag(ch, 0xB) != 0; r->hidden = 1; }
            if (isFus) set_obj_active(role_obj(TAG_ROLE_LEAD), 0);
            BtlChar_SetHeldFlag(ch, 0xB);
            BtlChar_SetFxBit(ch, 0xC);
            BtlCharSnd_PlayCommon(ch, 0x20);
        } else {
            if (isFus) set_obj_active(role_obj(TAG_ROLE_LEAD), 1);
            else if (r->hidden && !r->hadHidden) BtlChar_ClearFlag(ch, 0xB);
            r->hidden = 0;
            BtlChar_SetFxBit(ch, 0xD);
        }
        break;
    }
    case TAG_CUE_SWAP: {
        BtlMgrChr *lc = BtlChar_Get(sc.role[TAG_ROLE_LEAD].actor);
        BtlMgrChr *pc = BtlChar_Get(sc.role[TAG_ROLE_PARTNER].actor);
        step_fusion_preload();
        if (c->flags & 1) {
            if (sc.fusionObj >= 0) {
                BobjObj *fobj = BtlObj_Get(sc.fusionObj);
                sc.fusionLeadHadHid = BtlChar_TestFlag(lc, 0xB) != 0;
                sc.fusionPartHadHid = BtlChar_TestFlag(pc, 0xB) != 0;
                BtlChar_SetHeldFlag(lc, 0xB);
                BtlChar_SetHeldFlag(pc, 0xB);
                sc.fusionActive = 1;
                set_obj_active(fobj, 1);
                sc.role[TAG_ROLE_LEAD].seg = -1;
                sc.role[TAG_ROLE_LEAD].faceSet = -1;
            }
        } else if (sc.fusionActive) {
            BobjObj *fobj = sc.fusionObj >= 0 ? BtlObj_Get(sc.fusionObj) : 0;
            set_obj_active(fobj, 0);
            sc.fusionActive = 0;
            if (!sc.fusionLeadHadHid) BtlChar_ClearFlag(lc, 0xB);
            if (!sc.fusionPartHadHid) BtlChar_ClearFlag(pc, 0xB);
            sc.role[TAG_ROLE_LEAD].seg = -1;
            sc.role[TAG_ROLE_LEAD].faceSet = -1;
            sc.role[TAG_ROLE_PARTNER].seg = -1;
            sc.role[TAG_ROLE_PARTNER].faceSet = -1;
        }
        break;
    }
    case TAG_CUE_SPHERE: {
        s32 idx = (s32)(c - tagPlans[sc.plan].cue);
        if (c->paths == 2 && fire_sphere_blast(c, 0) && (u32)idx < 256) sc.sphereBlast[idx >> 5] |= 1u << (idx & 31);
        break;
    }
    case TAG_CUE_BURST: {
        ImpactArg arg;
        if (c->flags & 1) {
            f32 s = c->radius > 0 ? c->radius / 9.0f : 0.65f;
            if (s < 0.55f) s = 0.55f;
            if (s > 1.1f) s = 1.1f;
            memset(&arg, 0, sizeof(arg));
            plan_point(&c->at, &arg.pos);
            arg.dir.y = -1; arg.objId = BattleSide_GetObjId(sc.victim);
            arg.id = 1; EftImpact_SpawnBlast(&arg, s, 0.2f);
        } else {
            /* The PCSX2 player's burst: an energy blast (kind 2) at radius / 25 (0.8 to 2.4; 1.6 without a radius) and
               a fire cloud (kind 1) at three quarters of it, rising; a radius under 15 is a pierce (a small fire cloud
               only). No limit by the camera's distance: the explosion fills the picture as it does there. */
            f32 s = c->radius > 0 ? c->radius / 25.0f : 1.6f;
            s32 pierce = c->radius > 0 && c->radius < 15.0f;
            if (s < 0.8f) s = 0.8f;
            if (s > 2.4f) s = 2.4f;
            memset(&arg, 0, sizeof(arg));
            plan_point(&c->at, &arg.pos);
            arg.dir.y = -1; arg.objId = BattleSide_GetObjId(sc.victim);
            burstAt = sc.tick; burstPos = arg.pos; burstPos.w = 1.0f;
            {   /* (fixture probe 10: bit 1 leaves out the energy blast, bit 2 the fire cloud, bit 4: the old kinds) */
                s32 probe = Port_TagAttackTest() ? Port_TagAttackTestValue(10) : 0;
                if (probe < 0) probe = 0;
                if (pierce) {
                    arg.id = 1; if (!(probe & 2)) EftImpact_SpawnBlast(&arg, 0.8f, 0.0f);
                } else {
                    arg.id = (probe & 4) ? 0 : 2; if (!(probe & 1)) EftImpact_SpawnBlast(&arg, s, 0.0f);
                    arg.id = 1; if (!(probe & 2)) EftImpact_SpawnBlast(&arg, 0.75f * s, 0.5f);
                }
            }
            /* (no screen shock ring: the port draws the screen warp as a large rotated square of the frame) */
            BtlCharSnd_PlayCommon(BtlChar_Get(sc.victim), 71);
        }
        if (c->share > 0.0f) {
            pay(sc.role[TAG_ROLE_LEAD].actor, HIT_FLAGS, (s32)(c->share * 100.0f + 0.5f));
        }
        if (sc.sacrifice) {
            s32 dueSac = (sc.budget > 0 ? sc.budget - 1 : 0) - sc.sacPaid;
            if (dueSac > 0) {
                s32 sac = sacrifice_actor();
                sc.sacPaid += dueSac;
                TagBalance_Damage(BtlChar_Get(sac), dueSac, HIT_FLAGS, sc.victim);
                trace(EV_DAMAGE, dueSac, sc.sacPaid, BtlMember_GetActiveGauge(BtlChar_Get(sac))->health);
            }
        }
        break;
    }
    case TAG_CUE_CRASH: {
        /* The crash dust is the fighter's own effect (at the fighter): it waits until the fighter really meets
           the ground (crash_update), at most the cue's frames; still in the air then, no dust. (A cue at the
           plan's landing frame showed the dust with the enemy 13-35 units, two to four body heights, up.) */
        s32 who = c->role >= 0 ? sc.role[(s32)c->role].actor : sc.victim;
        crashActor = who; crashFrom = sc.tick; crashUntil = sc.tick + (c->frames > 0 ? c->frames : 45);
        crashDust = c->strength;   /* (the plan's "dust": the ring's size, 0 = the fighter's own landing dust) */
        crash_update();
        break;
    }
    default: break;
    }
    trace(EV_CUE, c->type, c->role, sc.tick);
}
/* The plan's aura colour on a participant's aura flames (from the aura draw): the flame keeps its brightness
   and takes the colour. A plan whose roles swapped when the other fighter dashed in keeps each colour with its
   character. */
s32 TagAttack_AuraTint(s32 objId, u8 *rgb) {
    const TagPlan *p;
    s32 ri = role_of_obj(objId), i, l;
    if (ri < 0 || ri == TAG_ROLE_VICTIM) return 0;
    p = &tagPlans[sc.plan];
    if (sc.swapColours) ri = ri == TAG_ROLE_LEAD ? TAG_ROLE_PARTNER : TAG_ROLE_LEAD;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_AURA && (c->flags & 1) && c->role == ri && c->t <= sc.tick && sc.tick < c->t1) {
            l = rgb[0] > rgb[1] ? rgb[0] : rgb[1];
            if (rgb[2] > l) l = rgb[2];
            l = l * 5 / 4 > 255 ? 255 : l * 5 / 4;
            rgb[0] = (u8)(c->rgb[0] * l / 255); rgb[1] = (u8)(c->rgb[1] * l / 255); rgb[2] = (u8)(c->rgb[2] * l / 255);
            return 1;
        }
    }
    return 0;
}
/* The plan's beam colour on everything a beam's owner draws through the effect primitives from its charge to
   its stop (the beam and its charge glow): the primitive keeps its brightness and takes the colour, with a
   little of its white core. `color` is the primitive's colour; the tinted copy goes to `store`. */
static f32 clamp_f(f32 x, f32 lo, f32 hi) { return x < lo ? lo : x > hi ? hi : x; }
static s32 tintSprite;   /* set while a camera-facing sprite is tinted (TagAttack_TintSprite) */
static s32 spriteOwnNext;/* firing tag beam sprite marker for TagAttack_SpriteCap */
static s32 tintLent;     /* how many of the last colours were a lent pack's while both beams fire */
static s32 tintOwn;      /* how many of the last colours were a firing tag beam's (any pack) */
void *TagAttack_Tint(void *color, void *store) {
    extern u32 gTagDrawTag;
    extern s32 BtlScene_CharOwnerTag(s32);
    Vec4 *in = color, *out = store;
    s32 ri, dim, both;
    if (sc.phase != PH_PLAY || !color) return color;
    /* Polygon-area caps off by default so beam glows don't show hard polygon edges (probe 1024 restores them);
       camera-facing glow sprites stay capped via TagAttack_SpriteCap, and dual beams gently lower brightness. */
    dim = probe_bit(1024); both = both_firing();
    if (Port_TagAttackTest() && Port_TagAttackTestValue(9) >= 1) {
        /* fixture probe 1: every primitive green; 2: by the owner tag in force (none green, the lead's red, the
           partner's blue, the victim's white, any other yellow) */
        f32 m = in->x > in->y ? in->x : in->y;
        u32 lt = BtlScene_CharOwnerTag(BattleSide_GetObjId(sc.role[0].actor)), pt = BtlScene_CharOwnerTag(BattleSide_GetObjId(sc.role[1].actor));
        u32 vt = BtlScene_CharOwnerTag(BattleSide_GetObjId(sc.role[2].actor));
        if (in->z > m) m = in->z;
        out->w = in->w;
        out->x = out->y = out->z = 0;
        if (Port_TagAttackTestValue(9) == 1 || !gTagDrawTag) out->y = m;
        else if (gTagDrawTag & lt) out->x = m;
        else if (gTagDrawTag & pt) out->z = m;
        else if (gTagDrawTag & vt) out->x = out->y = out->z = m;
        else out->x = out->y = m;
        return out;
    }
    if (!gTagDrawTag) return color;
    for (ri = 0; ri < TAG_ROLES; ri++) {   /* a coloured ki charge: the charging fighter's own effects take its colour */
        const TagPlanCue *c;
        s32 obj = sc.role[ri].actor >= 0 ? BattleSide_GetObjId(sc.role[ri].actor) : -1;
        f32 lo, hi, cw;
        if (ri == TAG_ROLE_VICTIM || obj < 0 || !(gTagDrawTag & (u32)BtlScene_CharOwnerTag(obj)) ||
            !(c = charge_of(obj)) || !(c->flags & 8)) continue;
        lo = in->x < in->y ? in->x : in->y; if (in->z < lo) lo = in->z;
        hi = in->x > in->y ? in->x : in->y; if (in->z > hi) hi = in->z;
        out->w = in->w;
        if (gTagDrawLayer == 2) {   /* a subtracting shade: the colour's complement (the pack shades gold with blue) */
            f32 r = 255.0f - c->rgb[0], g = 255.0f - c->rgb[1], b = 255.0f - c->rgb[2], m = r > g ? r : g;
            if (b > m) m = b;
            m = m > 1.0f ? (hi - lo) / m : 0.0f;
            out->x = lo + r * m; out->y = lo + g * m; out->z = lo + b * m;
            return out;
        }
        cw = hi > 1e-3f ? (lo / hi) * 0.45f * clamp_f(lo / 220.0f, 0.0f, 1.0f) : 0.0f;   /* white cores stay whitish */
        out->x = hi * (c->rgb[0] / 255.0f + (1.0f - c->rgb[0] / 255.0f) * cw);
        out->y = hi * (c->rgb[1] / 255.0f + (1.0f - c->rgb[1] / 255.0f) * cw);
        out->z = hi * (c->rgb[2] / 255.0f + (1.0f - c->rgb[2] / 255.0f) * cw);
        return out;
    }
    for (ri = 0; ri < TAG_ROLES; ri++) {
        const TagPlanCue *c;
        f32 lo, hi, span;
        s32 lent, firing, charging;
        u32 rgb = 0;
        if (ri == TAG_ROLE_VICTIM || sc.role[ri].actor < 0 || !(c = beam_cue(ri)) ||
            !(gTagDrawTag & (u32)BtlScene_CharOwnerTag(BattleSide_GetObjId(sc.role[ri].actor))))
            continue;
        firing = c->type == TAG_CUE_BEAM && sc.tick >= c->fire;
        charging = c->type == TAG_CUE_BEAM && sc.tick < c->fire;
        lent = sc.role[ri].borrowed || beam_pose_donor(chara_of(sc.role[ri].actor)) >= 0;
        /* "look": "own" (beam flag 32): the technique draws itself as in a normal match, its own colours and its
           own strength (not counted for the screen-area caps of TagAttack_TintArea / SpriteCap either) */
        if (c->type == TAG_CUE_BEAM && (c->flags & 32)) return color;
        if (firing || charging) {
            if (tintSprite) spriteOwnNext = charging ? 2 : 1;
            tintOwn++;
        }
        /* Own real technique firing: preserve normal-game fiery multi-tone colors unless the plan
           explicitly specifies a substantially different color (e.g. Purple Galick on yellow Final Flash). */
        {
            s32 chara = chara_of(sc.role[ri].actor);
            u32 ownRgb = (u32)chara < 256 ? tagBeamRgb[PortGame_IsBT4() ? 1 : 0][chara] : 0;
            u32 planRgb = (c->type == TAG_CUE_BEAM && (c->flags & 2))
                ? (((u32)c->rgb[0] << 16) | ((u32)c->rgb[1] << 8) | c->rgb[2]) : 0;
            s32 rgbDiff = 0;
            if (planRgb) {
                s32 dr = (s32)((planRgb >> 16) & 255) - (s32)((ownRgb >> 16) & 255);
                s32 dg = (s32)((planRgb >> 8) & 255) - (s32)((ownRgb >> 8) & 255);
                s32 db = (s32)(planRgb & 255) - (s32)(ownRgb & 255);
                rgbDiff = !ownRgb || (dr * dr + dg * dg + db * db > 12000);
            }
            /* (a plan-named technique, beam flag 4, fires in its own colours: never recoloured) */
            if (firing && ((c->flags & 4) || (!lent && !rgbDiff))) {
                f32 k = tintSprite ? (both ? 0.50f : 0.85f) : 1.0f;
                out->x = in->x * k; out->y = in->y * k; out->z = in->z * k;
                out->w = in->w * (tintSprite ? (both ? 0.45f : 0.80f) : 1.0f);
                return out;
            }
            if (planRgb) rgb = planRgb;
            else if ((lent || charging) && c->type == TAG_CUE_BEAM && !(c->flags & 4)) rgb = ownRgb;
        }
        if (!rgb) {
            f32 k = charging ? (tintSprite ? 0.42f : 0.72f) : (both ? (tintSprite ? 0.50f : 0.90f) : 1.0f);
            out->x = in->x * k; out->y = in->y * k; out->z = in->z * k;
            out->w = in->w * (charging ? (tintSprite ? 0.40f : 0.72f) : (both && tintSprite ? 0.45f : 1.0f));
            return out;
        }
        lo = in->x < in->y ? in->x : in->y;
        if (in->z < lo) lo = in->z;
        hi = in->x > in->y ? in->x : in->y;
        if (in->z > hi) hi = in->z;
        span = hi - lo;
        {
            f32 sk = tintSprite ? (dim ? (both ? 0.25f : charging ? 0.42f : 1.0f) : (both && !charging ? 0.45f : charging ? 0.45f : 0.72f)) : 1.0f;
            f32 k = (dim ? (both ? 0.55f : charging ? 0.48f : 0.85f) : (both && !charging ? 0.78f : charging ? 0.78f : 1.0f)) * sk;
            f32 sat = hi > 1e-3f ? span / hi : 0.0f;
            f32 cw = tintSprite ? 0.0f : (1.0f - sat) * 0.45f * clamp_f(lo / 220.0f, 0.0f, 1.0f);
            f32 tr = ((rgb >> 16) & 255) / 255.0f, tg = ((rgb >> 8) & 255) / 255.0f, tb = (rgb & 255) / 255.0f;
            out->x = hi * (tr + (1.0f - tr) * cw) * k;
            out->y = hi * (tg + (1.0f - tg) * cw) * k;
            out->z = hi * (tb + (1.0f - tb) * cw) * k;
            out->w = in->w * (dim ? (both ? (tintSprite ? 0.12f : 0.35f) : charging ? 0.42f : 1.0f)
                                  : (both && !charging ? (tintSprite ? 0.35f : 0.75f) : (tintSprite ? 0.65f : 1.0f)));
            if (dim && both && lent) tintLent++;
            return out;
        }
    }
    return color;
}
/* A triangle of a lent beam pack while both beams fire (eft_b.c, after its three colours were tinted): its
   additive strength is limited by its area on screen. With the camera near the beam axis the beam body's
   triangles cover most of the picture and summed to a flat pink wash (Blue Galick-Kamehameha, 8.5-10 s); a
   triangle over 2 % of the screen keeps 2 % / its share. Other beams (own packs) are not touched. */
void *TagAttack_TintArea(void *v0, void *v1, void *v2, void *c0, void *c1, void *c2) {
    const s32 *a = (const s32 *)v0, *b = (const s32 *)v1, *c = (const s32 *)v2;
    f32 area, k;
    s32 lent = tintLent, own = tintOwn;
    f32 cap;
    tintLent = 0; tintOwn = 0;
    if (!lent && !own) return 0;
    /* Phase 8: tag beams are drawn at their technique's full width, so any firing tag beam seen along its axis
       can fill the picture: every firing tag beam triangle is held to 6 % of the screen's worth of additive light
       (a beam seen from the side stays as it is: its triangles are long and thin); a lent pack keeps the 2 % */
    cap = probe_bit(1024) ? (lent ? 0.02f : 0.06f) : 0.075f;
    area = ((f32)(b[0] - a[0]) * (f32)(c[1] - a[1]) - (f32)(c[0] - a[0]) * (f32)(b[1] - a[1])) * 0.5f / 256.0f;
    if (area < 0) area = -area;
    if (area <= 640.0f * 448.0f * cap) return 0;
    k = 640.0f * 448.0f * cap / area;
    ((Vec4 *)c0)->w *= k; ((Vec4 *)c1)->w *= k; ((Vec4 *)c2)->w *= k;
    return c0;
}
/* A camera-facing sprite of a firing tag beam (eft_b.c, after its colour was tinted into `tinted`): its additive
   strength is held to 3.5 % of the screen's worth, by its projected size (half sizes w, h in world units at pos). */
static s32 spriteOwn;
void *TagAttack_SpriteCap(void *tinted, void *pos, f32 w, f32 h) {
    typedef struct { s32 x, y, z, w; } __attribute__((aligned(16))) Scr;
    extern s32 Vu0Cur_ProjectPoint(void *, Vec4 *);
    Scr c, e;
    Vec4 p, q;
    f32 hw, area, cap = 640.0f * 448.0f * (spriteOwn == 2 ? 0.016f : 0.022f);
    s32 own = spriteOwn;
    spriteOwn = 0;
    if (!own || !tinted || sc.phase != PH_PLAY) return 0;
    p = *(Vec4 *)pos; p.w = 1.0f;
    q = p; q.y -= (w > h ? w : h);
    Vu0Cur_ProjectPoint(&c, &p);
    Vu0Cur_ProjectPoint(&e, &q);
    if (c.z <= 0 || e.z <= 0) return 0;
    hw = sqrtf((f32)(e.x - c.x) * (e.x - c.x) + (f32)(e.y - c.y) * (e.y - c.y)) / 16.0f;   /* (12.4 fixed point) */
    area = 4.0f * hw * hw;
    if (area <= cap) return 0;
    ((Vec4 *)tinted)->w *= cap / area;
    return tinted;
}
void *TagAttack_TintSprite(void *color, void *store) {
    void *r;
    tintSprite = 1; spriteOwnNext = 0;
    r = TagAttack_Tint(color, store);
    tintSprite = 0; gTagDrawLayer = -1;
    spriteOwn = spriteOwnNext;
    tintLent = 0; tintOwn = 0;
    return r;
}
/* Pending crash dust (TAG_CUE_CRASH): shown the first tick its fighter is within 2 units of the ground under it. */
static void crash_update(void) {
    Vec4 at;
    s32 found;
    f32 g, h;
    if (crashActor < 0) return;
    if (sc.tick > crashUntil) {
        if (Port_TagAttackTest()) Port_TagAttackTrace(6986, sc.tick, -1, crashFrom, 0);
        crashActor = -1;
        return;
    }
    at = pose_of(crashActor)->pos;
    g = ground_below(at.x, at.y - 60.0f, at.z, &found);
    h = found ? g - at.y : 0.0f;   /* (y grows downwards: height of the root above the ground) */
    if (h > 2.0f * sc.scale) return;
    if (Port_TagAttackTest()) Port_TagAttackTrace(6986, sc.tick, (s32)(h * 100.0f), crashFrom, found);
    {   /* (ground under water: the fighter's own request makes the water burst instead) */
        extern s32 BtlStage_GetWaterLevel(f32 *);
        f32 water = 0.0f;
        if (found && BtlStage_GetWaterLevel(&water) && g > water) found = 0;
    }
    if (crashDust > 0.0f && found) {
        /* the same landing dust (the game's ring of request 0x35) at the ground under the fighter, at the plan's
           size: from the plan's low close camera the full ring stood in front of the fighters as a wall */
        extern void EftGndDust_SpawnLandingScaled(s32, Vec4 *, Vec4 *, f32, f32);
        Vec4 gp, up = {0.0f, -1.0f, 0.0f, 1.0f};
        gp.x = at.x; gp.y = g; gp.z = at.z; gp.w = 1.0f;
        EftGndDust_SpawnLandingScaled(BattleSide_GetObjId(crashActor), &gp, &up, 1.0f, crashDust);
        if (Port_TagAttackTest()) Port_TagAttackTrace(6987, sc.tick, (s32)(crashDust * 1000.0f), 0, 0);
    } else
    BtlChar_SetFxBit(BtlChar_Get(crashActor), 0x35);
    BtlCharSnd_PlayCommon(BtlChar_Get(crashActor), 0x25);
    crashActor = -1;
}
/* A comet (Purple Comet's ram): both attackers' trail cues active with the same plan colour. The player draws a glow
   of that colour round the pair and a streak behind it (the native afterimage trail has no colour of its own), and
   a burst in it or just after it gets a glow of the colour too. History of the pair's centre: one point a tick. */
#define COMET_HIST 10
static Vec4 cometHist[COMET_HIST];
static s32 cometN, cometRgbLast, burstAt = -1000;
static f32 cometSpan;
static Vec4 burstPos;
static s32 comet_rgb(u32 *rgb) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i, found[2] = {0, 0};
    u32 col[2] = {0, 0};
    /* a plan that carries its own glows (soft spheres written for the scene, as PCSX2 plays them) gets no comet */
    for (i = 0; i < p->cues; i++) if (p->cue[i].type == TAG_CUE_SPHERE && (p->cue[i].flags & 2)) return 0;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_TRAIL && (c->flags & 1) && (c->role == TAG_ROLE_LEAD || c->role == TAG_ROLE_PARTNER) &&
            c->t <= sc.tick && sc.tick < c->t1) {
            found[(s32)c->role] = 1;
            col[(s32)c->role] = ((u32)c->rgb[0] << 16) | ((u32)c->rgb[1] << 8) | c->rgb[2];
        }
    }
    if (!found[0] || !found[1] || col[0] != col[1]) return 0;
    /* a comet ends in a ram: a burst inside the trails' window (the Blue pair's same-coloured dash trails have
       none and stay plain) */
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i], *tr;
        s32 k;
        if (c->type != TAG_CUE_BURST) continue;
        for (k = 0; k < p->cues; k++) {
            tr = &p->cue[k];
            if (tr->type == TAG_CUE_TRAIL && (tr->flags & 1) && tr->t <= sc.tick && sc.tick < tr->t1 &&
                tr->t <= c->t && c->t <= tr->t1) { *rgb = col[0]; return 1; }
        }
    }
    return 0;
}
static void comet_update(void) {
    u32 rgb;
    Role *a = &sc.role[TAG_ROLE_LEAD], *b = &sc.role[TAG_ROLE_PARTNER];
    if (a->actor < 0 || b->actor < 0 || !comet_rgb(&rgb)) { cometN = 0; return; }
    {
        Vec4 pa = bone_pos(a->actor, 17), pb = bone_pos(b->actor, 17), c;
        f32 dx = pa.x - pb.x, dy = pa.y - pb.y, dz = pa.z - pb.z;
        s32 k;
        c.x = (pa.x + pb.x) * 0.5f; c.y = (pa.y + pb.y) * 0.5f; c.z = (pa.z + pb.z) * 0.5f; c.w = 1.0f;
        cometSpan = sqrtf(dx * dx + dy * dy + dz * dz) * 0.5f;
        for (k = COMET_HIST - 1; k > 0; k--) cometHist[k] = cometHist[k - 1];
        cometHist[0] = c;
        if (cometN < COMET_HIST) cometN++;
        cometRgbLast = (s32)rgb;
    }
}
/* Cues that hold for a while: aura, trails, speed lines. */
/* ---- beam sounds ----
   In a fight the technique's animation raises them (btl_char_flag_snd.c BtlCharSnd_PlayTechSounds): from the fighter's
   own sound bank, for technique slot s (2..4) sound 0x2D + 4 * (s - 2) as the charge starts and the next one as it
   fires (left out where the game leaves it out: opponent parameter bit 0x80 with technique flag 0x20). A scene starts
   its beams itself, so nothing raised them and every beam of a tag attack was silent. Here each beam cue plays them on
   the plan's clock: the sounds of the pack it draws (the fighter's own technique; for a lent pack the technique it was
   lent from, heard from that fighter), or, before a pack is chosen, of the beam the fighter or the other attacker has. */
static s32 beam_sound_source(s32 ri, s32 *slot) {
    Role *r = &sc.role[ri];
    s32 q, k;
    if (r->beamSlot >= 2 && r->beamSlot <= 4) { *slot = r->beamSlot; return r->actor; }
    if (r->beamSlot == 5) {
        EftHSlot *s = EftShot_GetSlot(r->actor, 5);
        for (q = 0; s && s->pack && q < TagTeam_Count(); q++)
            for (k = 2; k <= 4; k++) {
                EftHSlot *fx = EftShot_GetSlot(q, k);
                if (fx && fx->pack == s->pack) { *slot = k; return q; }
            }
    }
    if ((k = beam_slot(r->actor)) >= 2) { *slot = k; return r->actor; }
    q = sc.role[ri == TAG_ROLE_LEAD ? TAG_ROLE_PARTNER : TAG_ROLE_LEAD].actor;
    if (q >= 0 && (k = beam_slot(q)) >= 2) { *slot = k; return q; }
    return -1;
}
static void beam_sounds(void) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 ri;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        BtlMgrChr *ch;
        s32 idx, src, slot = -1, part;
        if (r->actor < 0 || r->hidden || !(c = beam_cue(ri)) || c->type != TAG_CUE_BEAM) continue;
        idx = (s32)(c - p->cue) + 1;
        if (r->sndCue != idx) { r->sndCue = idx; r->sndSent = 0; }
        part = sc.tick >= c->fire ? 2 : 1;
        if (r->sndSent & part) continue;
        r->sndSent |= part;
        if (part == 2) r->sndSent |= 1;   /* (a charge not heard by the fire is not played late) */
        if ((src = beam_sound_source(ri, &slot)) < 0) { trace(EV_CUE, 270 + ri, -1, part); continue; }
        ch = BtlChar_Get(src);
        if (part == 2 && (BtlOpp_GetParamWord0(ch) & 0x80) && (BtlSuper_GetFlags(ch, slot) & 0x20)) continue;
        BtlCharSnd_PlayOwn(ch, 0x2D + 4 * (slot - 2) + part - 1);
        trace(EV_CUE, 270 + ri, src * 100 + slot, 0x2D + 4 * (slot - 2) + part - 1);
    }
}
static void hold_cues(void) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i;
    if (lateHit && sc.wall >= 2) {
        const TagPlanCue *c = lateHit;
        Role *r = &sc.role[(s32)c->role];
        s32 on = c->role2 >= 0 ? sc.role[(s32)c->role2].actor : sc.victim;
        lateHit = 0;
        spark(r->actor, r->clip.hits > 0 ? limb_of(r->hitMask) : c->bone, c, on);
        BtlCharSnd_PlayCommon(BtlChar_Get(on), 73);
    }
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_AURA && c->t <= sc.tick && sc.tick < c->t1 && c->role >= 0 &&
            !sc.role[(s32)c->role].hidden) {
            const TagPlanCue *bc = beam_cue((s32)c->role);
            /* suppress the aura while this fighter's beam is actively firing so dual beams don't wash white */
            if (!probe_bit(64) && !(bc && bc->type == TAG_CUE_BEAM && sc.tick >= bc->fire))
                BtlChar_SetFxBit(BtlChar_Get(sc.role[(s32)c->role].actor), 0x13);
        }
        if (c->type == TAG_CUE_TRAIL && c->t <= sc.tick && sc.tick < c->t1 && c->role >= 0 &&
            !sc.role[(s32)c->role].hidden)
            BtlChar_SetFxBit(BtlChar_Get(sc.role[(s32)c->role].actor), 0xB);
        if (c->type == TAG_CUE_CHARGE && !(c->flags & 1) && c->t <= sc.tick && sc.tick < c->t1 && c->role >= 0 &&
            !sc.role[(s32)c->role].hidden) {
            /* charging (the game's action 0x37 loop): request 7 every frame (the aura's charge flare, the fighter's
               charge particles) and the charge loop sound */
            extern s32 BtlParam_GetChargeLoopSound(BtlMgrChr *);
            BtlMgrChr *ch = BtlChar_Get(sc.role[(s32)c->role].actor);
            BtlChar_SetFxBit(ch, 7);
            if ((c->flags & 4) && sc.tick > c->t) BtlCharSnd_PlayCommon(ch, BtlParam_GetChargeLoopSound(ch));
        }
        if (c->type == TAG_CUE_SPEEDLINES && c->t <= sc.tick && sc.tick < c->t1 && probe_bit(512)) {
            /* A speedlines cue is not drawn: the PCSX2 player does not draw it either (full-frame speed lines
               over the scene were an extra of this version). Fixture probe 512 shows them as before: through the
               lead's effects; Android 18's (BT3 102) crash the native ray module, so hers go through the partner. */
            s32 ri = TAG_ROLE_LEAD;
            if (!PortGame_IsBT4() && chara_of(sc.role[ri].actor) == 102) ri = TAG_ROLE_PARTNER;
            if (!sc.role[ri].hidden) BtlChar_SetFxBit(BtlChar_Get(sc.role[ri].actor), 0x15);
        }
        if (c->type == TAG_CUE_SPHERE && c->paths == 3 && c->path && sc.tick == c->path[1].t) {
            u32 idx = (u32)(c - p->cue);
            if (idx < 256 && !(sc.sphereTried[idx >> 5] & (1u << (idx & 31)))) {
                sc.sphereTried[idx >> 5] |= 1u << (idx & 31);
                if (fire_sphere_blast(c, 1)) sc.sphereBlast[idx >> 5] |= 1u << (idx & 31);
            }
        }
    }
    for (i = 0; i < TAG_ROLES; i++) if (i != TAG_ROLE_VICTIM) beam_update(i);
    rb_update();
    comet_update();
    crash_update();
    /* The Spirit Bomb swallows the victim: hidden while its chest is inside the sphere. */
    {
        Role *v = &sc.role[TAG_ROLE_VICTIM];
        BtlMgrChr *vc = BtlChar_Get(v->actor);
        s32 inside = 0;
        for (i = 0; i < p->cues; i++) {
            const TagPlanCue *c = &p->cue[i];
            if (c->type == TAG_CUE_SPHERE && c->t <= sc.tick && sc.tick < c->t1) {
                Vec4 at, chest = bone_pos(v->actor, 17);
                f32 rad = TagPlan_BeamScale(c, (f32)sc.tick) * sc.scale, dx, dy, dz;
                sphere_centre(c, &at);
                dx = chest.x - at.x; dy = chest.y - at.y; dz = chest.z - at.z;
                /* swallowed by a big ball (the Spirit Bomb); a small blast passing or a glow does not hide it */
                inside |= !(c->flags & 2) && rad > 6.0f * sc.scale && dx * dx + dy * dy + dz * dz < rad * rad;
            }
        }
        if (inside && !v->hidden) { v->hadHidden = BtlChar_TestFlag(vc, 0xB) != 0; v->hidden = 2; }
        if (v->hidden == 2) {
            if (inside) BtlChar_SetHeldFlag(vc, 0xB);
            else { if (!v->hadHidden) BtlChar_ClearFlag(vc, 0xB); v->hidden = 0; }
        }
    }
}

/* ---- balls: sphere cues and charge glows, drawn by the player itself ------------------------------------- */

/* A sphere cue (Spirit Bomb, Vegeta's ball, the androids' volley) and the charge glow of every beam are balls of
   their own: a camera-facing disc with a bright core, the colour round it and a soft halo fading to nothing, drawn
   in world space after the effect tasks of each view (BtlScene_Draw), untextured gouraud triangles on the effect
   layer, at the depth of the ball's centre. Effect packs are not used for them (a held beam pack drew a full-frame
   glare; Goku's Spirit Bomb pack does not grow). The size comes from the plan (sphere radius keys, the beam's
   charge_size), the colour from the plan, else from the fighter's own beam colour (tag_beam_colors.inc). */
typedef struct BallScr { s32 x, y, z, w; } __attribute__((aligned(16))) BallScr;
extern s32 Vu0Cur_ProjectPoint(void *, Vec4 *);
extern void EftPrim_DrawFlatTriangle(void *, void *, void *, Vec4 *, Vec4 *, Vec4 *, s32, s32);
extern void EftPrim_SetAlpha(s32, u64);
#define BALL_N 48
enum { BALL_SPHERE = 1, BALL_GLOW, BALL_SOFT, BALL_RING };
extern void EftPrim_SetTest(s32, u64);
static s32 ballsDrawn;   /* test counter */
static void ball_vertex(BallScr *v, const BallScr *c, f32 rx, f32 ry, f32 a) {
    f32 x = c->x + cosf(a) * rx, y = c->y + sinf(a) * ry;
    v->x = x < 0 ? 0 : x > 0xFFFF ? 0xFFFF : (s32)x;
    v->y = y < 0 ? 0 : y > 0xFFFF ? 0xFFFF : (s32)y;
    v->z = c->z; v->w = c->w;
}
static u32 half_white(u32 rgb) {
    return ((((rgb >> 16) & 255) + 255) / 2) << 16 | ((((rgb >> 8) & 255) + 255) / 2) << 8 | (((rgb & 255) + 255) + 0) / 2;
}
/* A ball, as the PCSX2 player draws it: a camera-facing disc of additive light, drawn over the scene (no depth
   test, after the frame's other effects): from the core colour in the middle (full strength) to the core colour
   at 0.45 radius, the ball's colour at 0.9 radius, and a halo of the colour fading to nothing at `glow` radii.
   `opaque` (0..1, big spheres only: the Spirit Bomb) lays a translucent glowing sky-blue body plus a blazing core,
   swirling internal plasma wave, electric cyan limb, and multi-harmonic outer corona. */
static void draw_ball(const Vec4 *at, f32 r, u32 rgb, u32 core, f32 glow, f32 strength, s32 kind, f32 opaque) {
    BallScr c, cscr, q, v[4][BALL_N];
    Vec4 p = *at, cc[2], cm, cb, ce, co[3];
    f32 rx = 0, ry = 0, a, op, ring[4];
    s32 k, i, z = 0xFFF;
    u32 r0 = (rgb >> 16) & 255, g0 = (rgb >> 8) & 255, b0 = rgb & 255;
    p.w = 1.0f;
    if (r < 0.05f || strength < 0.02f) return;
    a = strength > 1.0f ? 1.0f : strength;
    if (glow < 1.0f) glow = 1.0f;
    Vu0Cur_ProjectPoint(&c, &p);
    if (c.z <= 0) return;
    for (k = 0; k < 6; k++) {   /* the projected extent of the radius, per screen axis (round on any aspect) */
        Vec4 e = p;
        f32 dx, dy, d = k < 3 ? r : -r;
        if (k % 3 == 0) e.x += d; else if (k % 3 == 1) e.y += d; else e.z += d;
        Vu0Cur_ProjectPoint(&q, &e);
        if (q.z <= 0) continue;
        dx = (f32)(q.x - c.x); dy = (f32)(q.y - c.y);
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx > rx) rx = dx;
        if (dy > ry) ry = dy;
    }
    if (rx < ry * 0.5f) rx = ry * 0.5f;
    if (ry < rx * 0.5f) ry = rx * 0.5f;
    if (rx < 8 && ry < 8) return;
    if ((f32)c.x + rx * glow < 0.0f || (f32)c.x - rx * glow > (f32)0xFFEF ||
        (f32)c.y + ry * glow < 0.0f || (f32)c.y - ry * glow > (f32)0xFFEF) return;
    if (rx * glow > 0x4800) { ry *= 0x4800 / (rx * glow); rx = 0x4800 / glow; }
    if (ry * glow > 0x4800) { rx *= 0x4800 / (ry * glow); ry = 0x4800 / glow; }
    if ((f32)c.x + rx * glow < 0.0f || (f32)c.x - rx * glow > (f32)0xFFEF ||
        (f32)c.y + ry * glow < 0.0f || (f32)c.y - ry * glow > (f32)0xFFEF) return;
    cscr = c;
    if (cscr.x < 0) cscr.x = 0; else if (cscr.x > 0xFFFF) cscr.x = 0xFFFF;
    if (cscr.y < 0) cscr.y = 0; else if (cscr.y > 0xFFFF) cscr.y = 0xFFFF;
    op = kind == BALL_SPHERE ? (opaque > 1.0f ? 1.0f : (opaque < 0.0f ? 0.0f : opaque)) : 0.0f;
    cc[0].x = (f32)((core >> 16) & 255); cc[0].y = (f32)((core >> 8) & 255); cc[0].z = (f32)(core & 255);
    cc[0].w = 128.0f * a;
    cc[1] = cc[0]; cc[1].w = 100.0f * a;
    cm.x = (f32)r0; cm.y = (f32)g0; cm.z = (f32)b0; cm.w = 76.0f * a;
    cb = cm;
    ce = cm; ce.w = 0;
    EftPrim_SetTest(z, 0x30000);
    if (kind == BALL_RING) {
        Vec4 cp = cm; cp.w = 72.0f * a;
        ring[0] = 0.74f; ring[1] = 0.85f; ring[2] = 0.93f; ring[3] = 1.0f * glow;
        for (k = 0; k < 4; k++)
            for (i = 0; i < BALL_N; i++) ball_vertex(&v[k][i], &c, rx * ring[k], ry * ring[k], i * (2 * PI / BALL_N));
        EftPrim_SetAlpha(z, 0x48);
        for (i = 0; i < BALL_N; i++) {
            s32 j = (i + 1) % BALL_N;
            EftPrim_DrawFlatTriangle(&v[0][i], &v[1][i], &v[0][j], &ce, &cp, &ce, 0, z);
            EftPrim_DrawFlatTriangle(&v[0][j], &v[1][i], &v[1][j], &ce, &cp, &cp, 0, z);
            EftPrim_DrawFlatTriangle(&v[1][i], &v[2][i], &v[1][j], &cp, &cp, &cp, 0, z);
            EftPrim_DrawFlatTriangle(&v[1][j], &v[2][i], &v[2][j], &cp, &cp, &cp, 0, z);
            EftPrim_DrawFlatTriangle(&v[2][i], &v[3][i], &v[2][j], &cp, &ce, &cp, 0, z);
            EftPrim_DrawFlatTriangle(&v[2][j], &v[3][i], &v[3][j], &cp, &ce, &ce, 0, z);
        }
        EftPrim_SetAlpha(z, 0x44);
        EftPrim_SetTest(z, 0x50000);
        ballsDrawn++;
        return;
    }
    if (op >= 0.02f) {
        BallScr sr[6][BALL_N];
        Vec4 cCore0, cCore1, cBody[BALL_N], cPreRim[BALL_N], cFresnel[BALL_N], cDrop;
        f32 ph = (f32)sc.tick * 0.16f;
        f32 gcor = glow > 1.28f ? 1.28f : (glow < 1.06f ? 1.06f : glow);
        /* Source-over (0x44): rich cerulean body (0 -> 0.92r -> 1.00r) matching BT3 Spirit Bomb opacity */
        EftPrim_SetAlpha(z, 0x44);
        for (i = 0; i < BALL_N; i++) {
            f32 th = i * (2 * PI / BALL_N);
            ball_vertex(&sr[0][i], &c, rx * 0.92f, ry * 0.92f, th);
            ball_vertex(&sr[1][i], &c, rx * 1.00f, ry * 1.00f, th);
        }
        co[0] = cm; co[0].w = clamp_f(92.0f * a * op, 0.0f, 128.0f);
        co[1] = co[0];
        co[2] = co[1]; co[2].w = 0.0f;
        for (i = 0; i < BALL_N; i++) {
            s32 j = (i + 1) % BALL_N;
            EftPrim_DrawFlatTriangle(&cscr, &sr[0][i], &sr[0][j], &co[0], &co[1], &co[1], 0, z);
            EftPrim_DrawFlatTriangle(&sr[0][i], &sr[1][i], &sr[0][j], &co[1], &co[2], &co[1], 0, z);
            EftPrim_DrawFlatTriangle(&sr[0][j], &sr[1][i], &sr[1][j], &co[1], &co[2], &co[2], 0, z);
        }
        /* Additive (0x48): tight white core -> internal cerulean swirl -> crisp Fresnel shell rim -> tight cobalt glow */
        cCore0 = cc[0]; cCore0.w = clamp_f(120.0f * a, 0.0f, 128.0f);
        cCore1 = cc[0]; cCore1.w = clamp_f(74.0f * a, 0.0f, 128.0f);
        cDrop = cm; cDrop.w = clamp_f(38.0f * a, 0.0f, 128.0f);
        for (i = 0; i < BALL_N; i++) {
            f32 th = i * (2 * PI / BALL_N);
            f32 h1 = sinf(3.0f * th + ph), h2 = cosf(5.0f * th - ph * 1.3f);
            f32 swirl = 0.5f + 0.5f * (0.60f * h1 + 0.40f * h2);
            f32 midSwirlR = 0.68f + 0.042f * (swirl - 0.5f) * 2.0f;
            ball_vertex(&sr[0][i], &c, rx * 0.35f, ry * 0.35f, th);
            ball_vertex(&sr[1][i], &c, rx * midSwirlR, ry * midSwirlR, th);
            ball_vertex(&sr[2][i], &c, rx * 0.90f, ry * 0.90f, th);
            ball_vertex(&sr[3][i], &c, rx * 0.97f, ry * 0.97f, th);
            ball_vertex(&sr[4][i], &c, rx * 1.02f, ry * 1.02f, th);
            ball_vertex(&sr[5][i], &c, rx * gcor, ry * gcor, th);
            cBody[i].x = clamp_f((f32)r0 + 18.0f * swirl, 0.0f, 255.0f);
            cBody[i].y = clamp_f((f32)g0 + 18.0f * swirl, 0.0f, 255.0f);
            cBody[i].z = 255.0f;
            cBody[i].w = clamp_f((38.0f + 12.0f * swirl) * a, 0.0f, 128.0f);
            cPreRim[i] = cm;
            cPreRim[i].w = clamp_f((24.0f + 8.0f * swirl) * a, 0.0f, 128.0f);
            cFresnel[i].x = (f32)((r0 + 255) >> 1);
            cFresnel[i].y = (f32)((g0 + 255) >> 1);
            cFresnel[i].z = (f32)((b0 + 255) >> 1);
            cFresnel[i].w = clamp_f((92.0f + 8.0f * swirl) * a, 0.0f, 128.0f);
        }
        EftPrim_SetAlpha(z, 0x48);
        for (i = 0; i < BALL_N; i++) {
            s32 j = (i + 1) % BALL_N;
            EftPrim_DrawFlatTriangle(&cscr, &sr[0][i], &sr[0][j], &cCore0, &cCore1, &cCore1, 0, z);
            EftPrim_DrawFlatTriangle(&sr[0][i], &sr[1][i], &sr[0][j], &cCore1, &cBody[i], &cCore1, 0, z);
            EftPrim_DrawFlatTriangle(&sr[0][j], &sr[1][i], &sr[1][j], &cCore1, &cBody[i], &cBody[j], 0, z);
            EftPrim_DrawFlatTriangle(&sr[1][i], &sr[2][i], &sr[1][j], &cBody[i], &cPreRim[i], &cBody[j], 0, z);
            EftPrim_DrawFlatTriangle(&sr[1][j], &sr[2][i], &sr[2][j], &cBody[j], &cPreRim[i], &cPreRim[j], 0, z);
            EftPrim_DrawFlatTriangle(&sr[2][i], &sr[3][i], &sr[2][j], &cPreRim[i], &cFresnel[i], &cPreRim[j], 0, z);
            EftPrim_DrawFlatTriangle(&sr[2][j], &sr[3][i], &sr[3][j], &cPreRim[j], &cFresnel[i], &cFresnel[j], 0, z);
            EftPrim_DrawFlatTriangle(&sr[3][i], &sr[4][i], &sr[3][j], &cFresnel[i], &cDrop, &cFresnel[j], 0, z);
            EftPrim_DrawFlatTriangle(&sr[3][j], &sr[4][i], &sr[4][j], &cFresnel[j], &cDrop, &cDrop, 0, z);
            EftPrim_DrawFlatTriangle(&sr[4][i], &sr[5][i], &sr[4][j], &cDrop, &ce, &cDrop, 0, z);
            EftPrim_DrawFlatTriangle(&sr[4][j], &sr[5][i], &sr[5][j], &cDrop, &ce, &ce, 0, z);
        }
        EftPrim_SetAlpha(z, 0x44);
        EftPrim_SetTest(z, 0x50000);
        ballsDrawn++;
        return;
    }
    if (kind == BALL_GLOW) {
        BallScr bl, br, tip, ir0[17], ir1[17];
        Vec4 cRing, cZero = ce;
        f32 rot = (f32)(sc.tick >> 1) * (2 * PI / BALL_N);
        ring[0] = 0.34f; ring[1] = 0.64f; ring[2] = 0.64f; ring[3] = 1.30f;
        for (k = 0; k < 4; k++)
            for (i = 0; i < BALL_N; i++) ball_vertex(&v[k][i], &c, rx * ring[k], ry * ring[k], i * (2 * PI / BALL_N));
        EftPrim_SetAlpha(z, 0x48);
        for (i = 0; i < BALL_N; i++) {
            s32 j = (i + 1) % BALL_N;
            EftPrim_DrawFlatTriangle(&cscr, &v[0][i], &v[0][j], &cc[0], &cc[1], &cc[1], 0, z);
            EftPrim_DrawFlatTriangle(&v[0][i], &v[2][i], &v[0][j], &cc[1], &cb, &cc[1], 0, z);
            EftPrim_DrawFlatTriangle(&v[0][j], &v[2][i], &v[2][j], &cc[1], &cb, &cb, 0, z);
            EftPrim_DrawFlatTriangle(&v[2][i], &v[3][i], &v[2][j], &cm, &ce, &cm, 0, z);
            EftPrim_DrawFlatTriangle(&v[2][j], &v[3][i], &v[3][j], &cm, &ce, &ce, 0, z);
        }
        /* 8 counter-rotating starburst flare needles */
        cZero = cc[0]; cZero.w = 0.0f;
        for (k = 0; k < 8; k++) {
            f32 th = rot + k * (2 * PI / 8.0f);
            f32 nl = (k & 1) ? 1.42f : 2.15f;
            ball_vertex(&bl, &c, rx * 0.14f, ry * 0.14f, th - (2 * PI / BALL_N));
            ball_vertex(&br, &c, rx * 0.14f, ry * 0.14f, th + (2 * PI / BALL_N));
            ball_vertex(&tip, &c, rx * nl, ry * nl, th);
            EftPrim_DrawFlatTriangle(&bl, &br, &tip, &cc[0], &cc[0], &ce, 0, z);
        }
        /* 2 inward-converging energy rings */
        cRing = cm;
        for (k = 0; k < 2; k++) {
            s32 ph = (sc.tick + 12 * k) % 24;
            f32 u = 1.0f - (f32)ph / 24.0f;
            f32 rm = 0.35f + 1.50f * u;
            cRing.w = 4.0f * u * (1.0f - u) * 76.0f * a;
            for (i = 0; i <= 16; i++) {
                f32 th = i * (2 * PI / 16.0f);
                ball_vertex(&ir0[i], &c, rx * rm * 0.80f, ry * rm * 0.80f, th);
                ball_vertex(&ir1[i], &c, rx * rm * 1.18f, ry * rm * 1.18f, th);
            }
            for (i = 0; i < 16; i++) {
                EftPrim_DrawFlatTriangle(&ir0[i], &ir1[i], &ir0[i + 1], &cRing, &cZero, &cRing, 0, z);
                EftPrim_DrawFlatTriangle(&ir0[i + 1], &ir1[i], &ir1[i + 1], &cRing, &cZero, &cZero, 0, z);
            }
        }
        EftPrim_SetAlpha(z, 0x44);
        EftPrim_SetTest(z, 0x50000);
        ballsDrawn++;
        return;
    }
    ring[0] = 0.45f; ring[1] = 0.8f; ring[2] = 0.9f; ring[3] = glow;
    for (k = 0; k < 4; k++)
        for (i = 0; i < BALL_N; i++) ball_vertex(&v[k][i], &c, rx * ring[k], ry * ring[k], i * (2 * PI / BALL_N));
    EftPrim_SetAlpha(z, 0x48);   /* additive: Cs * As + Cd */
    for (i = 0; i < BALL_N; i++) {
        s32 j = (i + 1) % BALL_N;
        EftPrim_DrawFlatTriangle(&cscr, &v[0][i], &v[0][j], &cc[0], &cc[1], &cc[1], 0, z);
        EftPrim_DrawFlatTriangle(&v[0][i], &v[2][i], &v[0][j], &cc[1], &cb, &cc[1], 0, z);
        EftPrim_DrawFlatTriangle(&v[0][j], &v[2][i], &v[2][j], &cc[1], &cb, &cb, 0, z);
        EftPrim_DrawFlatTriangle(&v[2][i], &v[3][i], &v[2][j], &cm, &ce, &cm, 0, z);
        EftPrim_DrawFlatTriangle(&v[2][j], &v[3][i], &v[3][j], &cm, &ce, &ce, 0, z);
    }
    EftPrim_SetAlpha(z, 0x44);   /* the effects' normal blending and depth test again */
    EftPrim_SetTest(z, 0x50000);
    ballsDrawn++;
}
/* The colour of a fighter's beam and of its charge glow: the plan's, else the fighter's own beam colour (the
   reviewed profiles, tag_beam_colors.inc), else gold. */
static u32 beam_rgb(const TagPlanCue *c, s32 ri) {
    u32 rgb;
    s32 chara;
    if (c->type == TAG_CUE_BEAM ? (c->flags & 2) : 1)
        return ((u32)c->rgb[0] << 16) | ((u32)c->rgb[1] << 8) | c->rgb[2];
    chara = chara_of(sc.role[ri].actor);
    rgb = (u32)chara < 256 ? tagBeamRgb[PortGame_IsBT4() ? 1 : 0][chara] : 0;
    return rgb ? rgb : 0xFFB420;
}
/* The comet: a fading streak behind the pair (its centre's last ticks, a band as wide as the pair) and a glow of
   the colour round it. Additive, on the effect layer at the depth of each point. */
static void draw_comet(void) {
    BallScr scr[COMET_HIST], up;
    f32 hw[COMET_HIST];
    s32 k, n = 0, z;
    u32 rgb = (u32)cometRgbLast;
    f32 cr = (f32)((rgb >> 16) & 255), cg = (f32)((rgb >> 8) & 255), cb = (f32)(rgb & 255);
    f32 w = cometSpan + 4.0f * sc.scale;
    for (k = 0; k < cometN; k++) {
        Vec4 q = cometHist[k];
        q.y -= w;
        Vu0Cur_ProjectPoint(&scr[k], &cometHist[k]);
        Vu0Cur_ProjectPoint(&up, &q);
        if (scr[k].z <= 0 || up.z <= 0) break;
        hw[k] = sqrtf((f32)(up.x - scr[k].x) * (up.x - scr[k].x) + (f32)(up.y - scr[k].y) * (up.y - scr[k].y));
        if (hw[k] > 0x2000) hw[k] = 0x2000;
        n++;
    }
    if (n >= 2) {
        z = scr[0].z >> 8;
        EftPrim_SetAlpha(z, 0x48);
        for (k = 0; k + 1 < n; k++) {
            f32 dx = (f32)(scr[k + 1].x - scr[k].x), dy = (f32)(scr[k + 1].y - scr[k].y), l = sqrtf(dx * dx + dy * dy);
            BallScr a0, a1, b0, b1;
            Vec4 ca, cb2;
            f32 na = 1.0f - (f32)k / n, nb = 1.0f - (f32)(k + 1) / n;
            if (l < 1.0f) continue;
            dx /= l; dy /= l;
            a0 = scr[k]; a1 = scr[k]; b0 = scr[k + 1]; b1 = scr[k + 1];
            a0.x += (s32)(-dy * hw[k] * na); a0.y += (s32)(dx * hw[k] * na);
            a1.x -= (s32)(-dy * hw[k] * na); a1.y -= (s32)(dx * hw[k] * na);
            b0.x += (s32)(-dy * hw[k + 1] * nb); b0.y += (s32)(dx * hw[k + 1] * nb);
            b1.x -= (s32)(-dy * hw[k + 1] * nb); b1.y -= (s32)(dx * hw[k + 1] * nb);
            ca.x = cr; ca.y = cg; ca.z = cb; ca.w = 90.0f * na;
            cb2 = ca; cb2.w = 90.0f * nb;
            EftPrim_DrawFlatTriangle(&a0, &a1, &b0, &ca, &ca, &cb2, 0, z);
            EftPrim_DrawFlatTriangle(&a1, &b1, &b0, &ca, &cb2, &cb2, 0, z);
        }
        EftPrim_SetAlpha(z, 0x44);
    }
    draw_ball(&cometHist[0], w * 1.1f, rgb, half_white(rgb), 1.5f, 0.6f, BALL_SOFT, 0.0f);
}
/* ---- the big energy balls: the Team Spirit Bomb and Vegeta's ball in Cooperation between Rivals ------------
   A sphere cue that is neither soft nor a ring and whose radius keys pass 4.5 is drawn as a lit volume instead of
   a flat disc. Two looks, chosen by the cue's largest radius: 20 or more = the Spirit Bomb (a pale blue-white
   sphere, near white at the centre and sky blue at the edge, no dark outline, a thin bright halo, a wide soft
   glow, cloud-like streaks crawling over its surface, thin streaks of light rising from the ground into it while
   it is gathered); else an energy ball (a blinding white core in an electric blue plasma body opaque enough to
   hide what is behind its centre, a wide blue glow, crackling arcs, energy converging while it grows, a streak
   behind it when thrown and a blue-white blast where it lands). Drawn by the player in the last depth slot over
   the scene, as the other balls. Only drawing: the cue's timing, path, size and the victim's hiding are as
   before. */
enum { BB_SPIRIT = 1, BB_ENERGY = 2 };
#define BB_SEG 64
#define BB_HIST 12
#define BB_IMPACT_ENERGY 20
#define BB_IMPACT_SPIRIT 22
static struct {
    s32 plan, cue, style, lastTick, n, chargeEnd, t1;
    Vec4 hist[BB_HIST];   /* the ball's centre on its last ticks, newest first */
    f32 histR[BB_HIST];
    Vec4 lastAt;
    f32 lastR;
} bb = { -1, -1 };
static f32 bb_rand(u32 a, u32 b) {
    u32 h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return (f32)(h & 0xFFFFFF) / 16777216.0f;
}
static void bb_vtx(BallScr *v, const BallScr *c, f32 x, f32 y) {
    v->x = x < 0 ? 0 : x > 0xFFFF ? 0xFFFF : (s32)x;
    v->y = y < 0 ? 0 : y > 0xFFFF ? 0xFFFF : (s32)y;
    v->z = c->z; v->w = c->w;
}
static void bb_col(Vec4 *o, f32 r, f32 g, f32 b, f32 a) {
    o->x = r; o->y = g; o->z = b; o->w = clamp_f(a, 0.0f, 128.0f);
}
/* The ball's centre and radius on screen; 0 when it is behind the camera, too small or wholly off screen. The
   radius is held so that `reach` radii stay inside the drawing area's safe range. */
static s32 bb_screen(const Vec4 *at, f32 r, f32 reach, BallScr *c, f32 *rxo, f32 *ryo) {
    Vec4 p = *at;
    BallScr q;
    f32 rx = 0, ry = 0;
    s32 k;
    p.w = 1.0f;
    Vu0Cur_ProjectPoint(c, &p);
    if (c->z <= 0) return 0;
    /* the radius along the camera's own right and up axes (the view matrix's first two columns): a sphere is
       round on screen whatever the camera's pitch (the world axes foreshortened it into an ellipse) */
    for (k = 0; k < 2; k++) {
        const Mtx44 *v = &gBtlCamView->world2view2;
        Vec4 e = p;
        f32 dx, dy;
        e.x += v->m[0][k] * r; e.y += v->m[1][k] * r; e.z += v->m[2][k] * r;
        Vu0Cur_ProjectPoint(&q, &e);
        if (q.z <= 0) continue;
        dx = (f32)(q.x - c->x); dy = (f32)(q.y - c->y);
        if (k == 0) rx = sqrtf(dx * dx + dy * dy); else ry = sqrtf(dx * dx + dy * dy);
    }
    if (rx < ry * 0.5f) rx = ry * 0.5f;
    if (ry < rx * 0.5f) ry = rx * 0.5f;
    if (rx < 6 && ry < 6) return 0;
    if (rx * reach > 0x6000) { ry *= 0x6000 / (rx * reach); rx = 0x6000 / reach; }
    if (ry * reach > 0x6000) { rx *= 0x6000 / (ry * reach); ry = 0x6000 / reach; }
    if ((f32)c->x + rx * reach < 0.0f || (f32)c->x - rx * reach > (f32)0xFFEF ||
        (f32)c->y + ry * reach < 0.0f || (f32)c->y - ry * reach > (f32)0xFFEF) return 0;
    *rxo = rx; *ryo = ry;
    return 1;
}
/* Concentric bands: ring k at rad[k] radii in colour col[k] (rad[0] == 0: a fan from the centre). */
static void bb_bands(const BallScr *c, f32 rx, f32 ry, s32 n, const f32 *rad, const Vec4 *col, s32 z) {
    BallScr a[BB_SEG], b[BB_SEG];
    s32 k, i;
    for (k = 0; k + 1 < n; k++) {
        for (i = 0; i < BB_SEG; i++) {
            f32 th = i * (2 * PI / BB_SEG), cs = cosf(th), sn = sinf(th);
            bb_vtx(&a[i], c, c->x + cs * rx * rad[k], c->y + sn * ry * rad[k]);
            bb_vtx(&b[i], c, c->x + cs * rx * rad[k + 1], c->y + sn * ry * rad[k + 1]);
        }
        for (i = 0; i < BB_SEG; i++) {
            s32 j = (i + 1) % BB_SEG;
            if (rad[k] <= 0.0f) {
                EftPrim_DrawFlatTriangle(c, &b[i], &b[j], (Vec4 *)&col[k], (Vec4 *)&col[k + 1], (Vec4 *)&col[k + 1], 0, z);
                continue;
            }
            EftPrim_DrawFlatTriangle(&a[i], &b[i], &a[j], (Vec4 *)&col[k], (Vec4 *)&col[k + 1], (Vec4 *)&col[k], 0, z);
            EftPrim_DrawFlatTriangle(&a[j], &b[i], &b[j], (Vec4 *)&col[k], (Vec4 *)&col[k + 1], (Vec4 *)&col[k + 1], 0, z);
        }
    }
}
/* A soft line through n screen points: full colour on its middle, nothing at its two edges; width w[k] (half),
   strength al[k] (alpha) per point. */
static void bb_line(const BallScr *c, const f32 *x, const f32 *y, const f32 *w, const f32 *al, s32 n, f32 cr, f32 cg,
                    f32 cb, s32 z) {
    BallScr l0, m0, r0, l1, m1, r1;
    Vec4 e0, e1, k0, k1;
    s32 k;
    for (k = 0; k + 1 < n; k++) {
        f32 dx = x[k + 1] - x[k], dy = y[k + 1] - y[k], d = sqrtf(dx * dx + dy * dy), nx, ny;
        if (d < 0.5f || (al[k] <= 0.5f && al[k + 1] <= 0.5f)) continue;
        nx = -dy / d; ny = dx / d;
        bb_vtx(&l0, c, x[k] + nx * w[k], y[k] + ny * w[k]);
        bb_vtx(&m0, c, x[k], y[k]);
        bb_vtx(&r0, c, x[k] - nx * w[k], y[k] - ny * w[k]);
        bb_vtx(&l1, c, x[k + 1] + nx * w[k + 1], y[k + 1] + ny * w[k + 1]);
        bb_vtx(&m1, c, x[k + 1], y[k + 1]);
        bb_vtx(&r1, c, x[k + 1] - nx * w[k + 1], y[k + 1] - ny * w[k + 1]);
        bb_col(&k0, cr, cg, cb, al[k]); bb_col(&k1, cr, cg, cb, al[k + 1]);
        e0 = k0; e0.w = 0; e1 = k1; e1.w = 0;
        EftPrim_DrawFlatTriangle(&l0, &m0, &l1, &e0, &k0, &e1, 0, z);
        EftPrim_DrawFlatTriangle(&l1, &m0, &m1, &e1, &k0, &k1, 0, z);
        EftPrim_DrawFlatTriangle(&m0, &r0, &m1, &k0, &e0, &k1, 0, z);
        EftPrim_DrawFlatTriangle(&m1, &r0, &r1, &k1, &e0, &e1, 0, z);
    }
}
static s32 bb_proj(const Vec4 *wp, f32 *x, f32 *y) {
    BallScr q;
    Vec4 p = *wp;
    p.w = 1.0f;
    Vu0Cur_ProjectPoint(&q, &p);
    if (q.z <= 0) return 0;
    *x = (f32)q.x; *y = (f32)q.y;
    return 1;
}
/* Streaks crawling over the visible half of the sphere: arcs along tilted latitude lines that turn with time. */
static void bb_wisps(const BallScr *c, f32 rx, f32 ry, s32 count, f32 speed, f32 tilt, f32 width, f32 alpha, f32 cr,
                     f32 cg, f32 cb, s32 z, u32 seed) {
    f32 x[14], y[14], w[14], al[14], ct = cosf(tilt), st = sinf(tilt), t = (f32)sc.tick;
    s32 s, k;
    for (s = 0; s < count; s++) {
        f32 lat0 = (bb_rand(seed + s, 1) * 2.0f - 1.0f) * 1.15f;
        f32 len = 0.9f + 1.3f * bb_rand(seed + s, 2);
        f32 lon0 = bb_rand(seed + s, 3) * 2 * PI + t * speed * (0.6f + 0.8f * bb_rand(seed + s, 4));
        f32 ww = width * (0.6f + 0.8f * bb_rand(seed + s, 5));
        f32 pulse = 0.65f + 0.35f * sinf(t * 0.07f + s * 1.7f);
        for (k = 0; k < 14; k++) {
            f32 lon = lon0 + len * k / 13.0f;
            f32 lat = lat0 + 0.16f * sinf(2.0f * lon + s + t * 0.04f);
            f32 X = cosf(lat) * sinf(lon), Y = sinf(lat), Zf = cosf(lat) * cosf(lon);
            f32 sx = X * ct - Y * st, sy = X * st + Y * ct;
            x[k] = c->x + sx * rx * 0.97f; y[k] = c->y + sy * ry * 0.97f;
            w[k] = ww * rx * (0.35f + 0.65f * (Zf > 0 ? Zf : 0));
            al[k] = alpha * pulse * sinf(PI * k / 13.0f) * clamp_f(Zf * 2.5f, 0.0f, 1.0f);
        }
        bb_line(c, x, y, w, al, 14, cr, cg, cb, z);
    }
}
/* Light gathering into the ball: thin streaks travelling from `from` (per streak) to the ball's surface. */
static void bb_gather(const BallScr *c, const Vec4 *at, f32 r, f32 rx, s32 style, f32 strength, s32 z) {
    s32 m, count = style == BB_SPIRIT ? 18 : 14, period = style == BB_SPIRIT ? 34 : 14;
    f32 gy = 0;
    s32 found = 0;
    if (style == BB_SPIRIT) gy = ground_below(at->x, at->y, at->z, &found);
    if (!found || gy < at->y + 2.0f * r) gy = at->y + 7.0f * r;
    for (m = 0; m < count; m++) {
        s32 ph = sc.tick + (m * period) / count + (s32)(bb_rand(m, 9) * 5.0f);
        u32 cyc = (u32)(ph / period);
        f32 u = (f32)(ph % period) / (f32)period, a = bb_rand(m, cyc) * 2 * PI;
        Vec4 from, to, head, tail;
        f32 dx, dy, dz, d, x[3], y[3], w[3], al[3], hu, tu;
        if (style == BB_SPIRIT) {
            f32 rh = r * (0.4f + 3.2f * bb_rand(m, cyc + 101));
            from.x = at->x + cosf(a) * rh; from.y = gy; from.z = at->z + sinf(a) * rh;
        } else {
            f32 el = (bb_rand(m, cyc + 55) * 2.0f - 1.0f) * 1.3f, rr = r * (2.3f + 1.6f * bb_rand(m, cyc + 77));
            from.x = at->x + cosf(el) * cosf(a) * rr; from.y = at->y + sinf(el) * rr; from.z = at->z + cosf(el) * sinf(a) * rr;
        }
        dx = from.x - at->x; dy = from.y - at->y; dz = from.z - at->z;
        d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d < r * 1.05f) continue;
        to.x = at->x + dx / d * r * 0.92f; to.y = at->y + dy / d * r * 0.92f; to.z = at->z + dz / d * r * 0.92f;
        hu = u * u * (3.0f - 2.0f * u);
        tu = hu - (style == BB_SPIRIT ? 0.45f : 0.35f);
        if (tu < 0) tu = 0;
        head.x = from.x + (to.x - from.x) * hu; head.y = from.y + (to.y - from.y) * hu; head.z = from.z + (to.z - from.z) * hu;
        tail.x = from.x + (to.x - from.x) * tu; tail.y = from.y + (to.y - from.y) * tu; tail.z = from.z + (to.z - from.z) * tu;
        if (!bb_proj(&tail, &x[0], &y[0]) || !bb_proj(&head, &x[2], &y[2])) continue;
        x[1] = (x[0] + x[2]) * 0.5f; y[1] = (y[0] + y[2]) * 0.5f;
        w[0] = w[1] = w[2] = clamp_f(rx * (style == BB_SPIRIT ? 0.022f : 0.05f), 10.0f, 40.0f);
        al[0] = 0;
        al[2] = (style == BB_SPIRIT ? 110.0f : 100.0f) * strength * clamp_f(u * 6.0f, 0.0f, 1.0f);
        al[1] = al[2] * 0.55f;
        if (style == BB_SPIRIT) bb_line(c, x, y, w, al, 3, 205, 235, 255, z);
        else bb_line(c, x, y, w, al, 3, 175, 225, 255, z);
        if (style == BB_SPIRIT) {   /* a soft wide sheen round each streak */
            w[0] = w[1] = w[2] = w[0] * 3.5f;
            al[1] *= 0.30f; al[2] *= 0.30f;
            bb_line(c, x, y, w, al, 3, 120, 195, 255, z);
        }
    }
}
/* Crackling arcs round the energy ball: jagged bolts leaving its surface, a new set every other tick. */
static void bb_arcs(const BallScr *c, f32 rx, f32 ry, f32 strength, s32 z) {
    f32 x[7], y[7], w[7], al[7];
    u32 frame = (u32)(sc.tick >> 1);
    s32 a, k;
    for (a = 0; a < 5; a++) {
        f32 th = bb_rand(a, frame) * 2 * PI, out = 1.35f + 0.55f * bb_rand(a, frame + 900), ang = th;
        if (bb_rand(a, frame + 300) < 0.25f) continue;
        for (k = 0; k < 7; k++) {
            f32 rr = 0.82f + (out - 0.82f) * k / 6.0f;
            ang += (bb_rand(a * 7 + k, frame + 500) - 0.5f) * 0.42f;
            x[k] = c->x + cosf(ang) * rx * rr; y[k] = c->y + sinf(ang) * ry * rr;
            al[k] = 130.0f * strength * (1.0f - 0.8f * k / 6.0f);
            w[k] = clamp_f(rx * 0.035f, 8.0f, 30.0f);
        }
        bb_line(c, x, y, w, al, 7, 235, 245, 255, z);
        for (k = 0; k < 7; k++) { w[k] *= 3.2f; al[k] *= 0.35f; }
        bb_line(c, x, y, w, al, 7, 90, 170, 255, z);
    }
}
static void bb_draw(const TagPlanCue *c, const Vec4 *at, f32 r, s32 style, f32 fadeIn) {
    BallScr cs;
    f32 rx, ry, a = fadeIn, t = (f32)sc.tick;
    s32 z = 0xFFF, charging = sc.tick <= bb.chargeEnd;
    f32 rad[10];
    Vec4 col[10];
    if (!bb_screen(at, r, style == BB_SPIRIT ? 2.2f : 2.6f, &cs, &rx, &ry)) return;
    EftPrim_SetTest(z, 0x30000);
    EftPrim_SetAlpha(z, 0x48);   /* additive: the wide glow that lights the sky and the fighters round it */
    if (style == BB_SPIRIT) {
        rad[0] = 0.90f; rad[1] = 1.00f; rad[2] = 1.25f; rad[3] = 1.6f; rad[4] = 2.2f;
        bb_col(&col[0], 140, 210, 255, 60 * a); bb_col(&col[1], 150, 215, 255, 58 * a);
        bb_col(&col[2], 110, 195, 255, 30 * a); bb_col(&col[3], 90, 180, 255, 12 * a); bb_col(&col[4], 80, 170, 255, 0);
    } else {
        rad[0] = 0.85f; rad[1] = 1.00f; rad[2] = 1.35f; rad[3] = 1.9f; rad[4] = 2.6f;
        bb_col(&col[0], 90, 180, 255, 80 * a); bb_col(&col[1], 90, 180, 255, 76 * a);
        bb_col(&col[2], 70, 160, 255, 38 * a); bb_col(&col[3], 60, 150, 255, 14 * a); bb_col(&col[4], 60, 150, 255, 0);
    }
    bb_bands(&cs, rx, ry, 5, rad, col, z);
    if (charging) bb_gather(&cs, at, r, rx, style, a, z);
    /* the body: source-over, opaque, light colours only (no dark edge), its edge softened over the last 4 % */
    EftPrim_SetAlpha(z, 0x44);
    if (style == BB_SPIRIT) {
        rad[0] = 0; rad[1] = 0.30f; rad[2] = 0.55f; rad[3] = 0.76f; rad[4] = 0.88f; rad[5] = 0.95f; rad[6] = 0.985f;
        rad[7] = 1.0f;
        bb_col(&col[0], 252, 254, 255, 128 * a); bb_col(&col[1], 232, 246, 255, 128 * a);
        bb_col(&col[2], 196, 232, 255, 128 * a); bb_col(&col[3], 158, 214, 255, 128 * a);
        bb_col(&col[4], 134, 204, 255, 126 * a); bb_col(&col[5], 150, 214, 255, 118 * a);
        bb_col(&col[6], 172, 224, 255, 72 * a); bb_col(&col[7], 190, 232, 255, 0);
        bb_bands(&cs, rx, ry, 8, rad, col, z);
        /* cloud-like blue streaks laid on the light body (source-over: they may be darker than it) */
        bb_wisps(&cs, rx, ry, 12, 0.014f, 0.3f, 0.16f, 52 * a, 112, 190, 255, z, 97);
    } else {
        f32 fl = 0.92f + 0.08f * sinf(t * 1.7f);
        rad[0] = 0; rad[1] = 0.26f; rad[2] = 0.48f; rad[3] = 0.70f; rad[4] = 0.86f; rad[5] = 0.95f; rad[6] = 1.0f;
        bb_col(&col[0], 255, 255, 255, 128 * a); bb_col(&col[1], 240, 250, 255, 128 * a);
        bb_col(&col[2], 180, 228, 255, 128 * a); bb_col(&col[3], 122, 198, 255, 124 * a * fl);
        bb_col(&col[4], 92, 180, 255, 112 * a * fl); bb_col(&col[5], 110, 190, 255, 72 * a);
        bb_col(&col[6], 150, 210, 255, 0);
        bb_bands(&cs, rx, ry, 7, rad, col, z);
    }
    EftPrim_SetAlpha(z, 0x48);
    /* surface motion, the hot core and the thin bright halo at the edge */
    if (style == BB_SPIRIT) {
        bb_wisps(&cs, rx, ry, 11, 0.018f, 0.35f, 0.08f, 34 * a, 235, 246, 255, z, 11);
        bb_wisps(&cs, rx, ry, 7, -0.011f, -0.5f, 0.08f, 22 * a, 120, 200, 255, z, 47);
        rad[0] = 0; rad[1] = 0.35f; rad[2] = 0.7f;
        bb_col(&col[0], 255, 255, 255, 40 * a); bb_col(&col[1], 230, 245, 255, 18 * a); bb_col(&col[2], 200, 235, 255, 0);
        bb_bands(&cs, rx, ry, 3, rad, col, z);
        rad[0] = 0.92f; rad[1] = 0.99f; rad[2] = 1.06f;
        bb_col(&col[0], 200, 235, 255, 0); bb_col(&col[1], 225, 245, 255, 44 * a); bb_col(&col[2], 180, 225, 255, 0);
        bb_bands(&cs, rx, ry, 3, rad, col, z);
    } else {
        f32 fl = 0.85f + 0.15f * sinf(t * 2.3f);
        bb_wisps(&cs, rx, ry, 9, 0.085f, 0.6f, 0.07f, 60 * a, 200, 235, 255, z, 23);
        bb_wisps(&cs, rx, ry, 6, -0.06f, -0.3f, 0.10f, 34 * a, 90, 180, 255, z, 71);
        rad[0] = 0; rad[1] = 0.22f; rad[2] = 0.5f;
        bb_col(&col[0], 255, 255, 255, 110 * a * fl); bb_col(&col[1], 240, 250, 255, 70 * a * fl); bb_col(&col[2], 200, 235, 255, 0);
        bb_bands(&cs, rx, ry, 3, rad, col, z);
        rad[0] = 0.86f; rad[1] = 0.97f; rad[2] = 1.08f;
        bb_col(&col[0], 120, 200, 255, 0); bb_col(&col[1], 160, 215, 255, 46 * a); bb_col(&col[2], 120, 200, 255, 0);
        bb_bands(&cs, rx, ry, 3, rad, col, z);
        bb_arcs(&cs, rx, ry, a, z);
    }
    EftPrim_SetAlpha(z, 0x44);
    EftPrim_SetTest(z, 0x50000);
    ballsDrawn++;
}
/* The thrown energy ball's streak: a tapering band through its last centres. */
static void bb_trail(f32 rNow) {
    BallScr cs;
    f32 x[BB_HIST], y[BB_HIST], w[BB_HIST], al[BB_HIST], rx, ry;
    s32 k, n = 0, z = 0xFFF;
    if (bb.n < 3 || !bb_screen(&bb.hist[0], rNow, 1.0f, &cs, &rx, &ry)) return;
    for (k = 0; k < bb.n && k < 6; k++) {
        f32 u = (f32)k / 5.0f;
        if (!bb_proj(&bb.hist[k], &x[n], &y[n])) break;
        w[n] = rx * 0.95f * (1.0f - u);
        al[n] = 90.0f * (1.0f - u);
        n++;
    }
    if (n < 2) return;
    {
        f32 dx = x[n - 1] - x[0], dy = y[n - 1] - y[0];
        if (dx * dx + dy * dy < rx * rx * 0.25f) return;   /* not moving: no streak */
    }
    EftPrim_SetTest(z, 0x30000);
    EftPrim_SetAlpha(z, 0x48);
    bb_line(&cs, x, y, w, al, n, 80, 170, 255, z);
    for (k = 0; k < n; k++) { w[k] *= 0.4f; al[k] *= 1.2f; }
    bb_line(&cs, x, y, w, al, n, 230, 245, 255, z);
    EftPrim_SetAlpha(z, 0x44);
    EftPrim_SetTest(z, 0x50000);
}
/* Where the ball lands: a blue-white blast of light, a shock ring and rays, over `len` ticks. */
static void bb_impact(s32 style, s32 age, s32 len) {
    BallScr cs;
    f32 u = (f32)age / (f32)len, R, rx, ry, rad[5], x[2], y[2], w[2], al[2], k1 = 1.0f - u;
    Vec4 col[5];
    s32 k, z = 0xFFF;
    R = bb.lastR * (style == BB_SPIRIT ? 0.9f + 0.9f * sqrtf(u) : 1.3f + 3.0f * sqrtf(u));
    if (!bb_screen(&bb.lastAt, R, 1.6f, &cs, &rx, &ry)) return;
    EftPrim_SetTest(z, 0x30000);
    EftPrim_SetAlpha(z, 0x48);
    rad[0] = 0; rad[1] = 0.4f; rad[2] = 0.75f; rad[3] = 1.0f;
    bb_col(&col[0], 255, 255, 255, 128 * k1 * k1 + 20 * k1); bb_col(&col[1], 215, 240, 255, 110 * k1);
    bb_col(&col[2], 110, 195, 255, 60 * k1); bb_col(&col[3], 80, 170, 255, 0);
    bb_bands(&cs, rx, ry, 4, rad, col, z);
    if (style == BB_ENERGY) {
        rad[0] = 1.05f; rad[1] = 1.22f + 0.3f * u; rad[2] = 1.4f + 0.6f * u;
        bb_col(&col[0], 110, 190, 255, 0); bb_col(&col[1], 130, 200, 255, 60 * k1); bb_col(&col[2], 110, 190, 255, 0);
        bb_bands(&cs, rx, ry, 3, rad, col, z);
        for (k = 0; k < 12; k++) {
            f32 th = bb_rand(k, 4242) * 2 * PI, l = 1.3f + 0.9f * bb_rand(k, 4343);
            x[0] = cs.x + cosf(th) * rx * 0.2f; y[0] = cs.y + sinf(th) * ry * 0.2f;
            x[1] = cs.x + cosf(th) * rx * l; y[1] = cs.y + sinf(th) * ry * l;
            w[0] = clamp_f(rx * 0.05f, 8.0f, 60.0f); w[1] = w[0] * 0.2f;
            al[0] = 110.0f * k1; al[1] = 0;
            bb_line(&cs, x, y, w, al, 2, 235, 245, 255, z);
        }
    }
    EftPrim_SetAlpha(z, 0x44);
    EftPrim_SetTest(z, 0x50000);
    ballsDrawn++;
}
/* The big balls of the plan now: their look, their streak when thrown and their blast at the end. */
static void bb_frame(const TagPlan *p) {
    s32 i, k;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        f32 maxr = 0, pr, fade;
        s32 style, len, idx = i;
        Vec4 at;
        if (c->type != TAG_CUE_SPHERE || (c->flags & 6) || c->scales <= 0) continue;
        for (k = 0; k < c->scales; k++) if (c->scale[k][1] > maxr) maxr = c->scale[k][1];
        if (maxr <= 4.5f) continue;
        if ((u32)idx < 256 && (sc.sphereBlast[idx >> 5] & (1u << (idx & 31)))) continue;
        style = maxr >= 20.0f ? BB_SPIRIT : BB_ENERGY;
        /* the game's own Spirit Bomb / Big Bang Attack plays this cue (rb_*): the redrawn one is only its fallback */
        if (rb.on && rb.plan == sc.plan && rb.cue == idx) continue;
        len =style == BB_SPIRIT ? BB_IMPACT_SPIRIT : BB_IMPACT_ENERGY;
        if (sc.tick < c->t || sc.tick >= c->t1 + len) continue;
        if (bb.plan != sc.plan || bb.cue != idx || sc.tick < bb.lastTick) {
            bb.plan = sc.plan; bb.cue = idx; bb.n = 0; bb.lastTick = -1; bb.lastR = 0;
            /* the ball is gathered while its centre still follows its maker (the last key on the lead or the
               partner); after that it is thrown */
            bb.chargeEnd = c->t;
            for (k = 0; k < c->paths; k++) {
                const TagPlanPoint *pt = &c->path[k].at;
                if (pt->kind == TAG_POINT_TRACKED && (pt->w[TAG_ROLE_LEAD] > 0 || pt->w[TAG_ROLE_PARTNER] > 0) &&
                    pt->w[TAG_ROLE_VICTIM] <= 0) bb.chargeEnd = c->path[k].t;
            }
        }
        bb.style = style; bb.t1 = c->t1;
        if (sc.tick >= c->t1) {
            if (bb.lastR > 0) bb_impact(style, sc.tick - c->t1, len);
            continue;
        }
        pr = TagPlan_BeamScale(c, (f32)sc.tick) * sc.scale;
        /* the Spirit Bomb is drawn a fifth larger than the plan's radius: as large as the plan's shots allow
           while its lower edge stays clear of the thrower's head */
        if (style == BB_SPIRIT) pr *= 1.2f;
        sphere_centre(c, &at);
        if (style == BB_ENERGY) {
            /* held up in a hand, the ball rests on the hand instead of round it (it hid the thrower's head):
               its centre goes up by its radius less the plan's own lift, back to the plan's path over the throw */
            s32 pk = 0;
            while (pk + 1 < c->paths && c->path[pk + 1].t <= sc.tick) pk++;
            if (c->path[pk].at.kind == TAG_POINT_TRACKED && (c->path[pk].at.bone == 31 || c->path[pk].at.bone == 45) &&
                c->path[pk].at.w[TAG_ROLE_VICTIM] <= 0) {
                f32 lift = TagPlan_BeamScale(c, (f32)sc.tick) * sc.scale * 0.85f + c->path[pk].at.y * sc.scale, w = 1.0f;
                if (pk + 1 < c->paths && c->path[pk + 1].at.w[TAG_ROLE_VICTIM] > 0 && c->path[pk + 1].t > c->path[pk].t)
                    w = 1.0f - clamp_f((f32)(sc.tick - c->path[pk].t) / (f32)(c->path[pk + 1].t - c->path[pk].t), 0.0f, 1.0f);
                if (lift > 0) at.y -= lift * w;
            }
        }
        /* no pop-in: the ball swells from a point and fades in over its first ticks */
        fade = clamp_f((f32)(sc.tick - c->t + 1) / (style == BB_SPIRIT ? 10.0f : 5.0f), 0.0f, 1.0f);
        pr *= 0.3f + 0.7f * fade;
        /* the Spirit Bomb keeps its full size to the blast (its last radius key shrinks it the tick before) */
        if (style == BB_SPIRIT && sc.tick > bb.chargeEnd && bb.n > 0 && pr < bb.histR[0]) pr = bb.histR[0];
        if (sc.tick != bb.lastTick) {
            for (k = BB_HIST - 1; k > 0; k--) { bb.hist[k] = bb.hist[k - 1]; bb.histR[k] = bb.histR[k - 1]; }
            bb.hist[0] = at; bb.histR[0] = pr;
            if (bb.n < BB_HIST) bb.n++;
            bb.lastTick = sc.tick;
        }
        bb.lastAt = at; bb.lastR = pr;
        if (style == BB_ENERGY && sc.tick > bb.chargeEnd) bb_trail(pr);
        bb_draw(c, &at, pr, style, fade);
    }
}
static s32 TagAttack_BigBall(const TagPlanCue *c) {   /* 1 when bb_frame draws this sphere cue */
    s32 k;
    f32 maxr = 0;
    if (c->type != TAG_CUE_SPHERE || (c->flags & 6) || c->scales <= 0) return 0;
    for (k = 0; k < c->scales; k++) if (c->scale[k][1] > maxr) maxr = c->scale[k][1];
    return maxr > 4.5f;
}
void TagAttack_DrawBalls(void) {
    const TagPlan *p;
    s32 i;
    extern void Vu0Cur_LoadMtx(Mtx44 *);
    if (!gBtlCamView || probe_bit(128)) return;
    Vu0Cur_LoadMtx(&gBtlCamView->world2screen);   /* this view's projection, as the effect tasks load it */
    if (sc.phase != PH_PLAY || sc.tick < 0) return;
    if (Port_TagAttackTest()) {   /* fixture: where each fighter's head is on screen (face close-ups) */
        s32 k;
        for (k = 0; k < TAG_ROLES; k++) if (sc.role[k].actor >= 0) {
            BallScr h;
            Vec4 hp = bone_pos(sc.role[k].actor, 47);
            hp.w = 1;
            Vu0Cur_ProjectPoint(&h, &hp);
            Port_TagAttackTrace(6975 + k, sc.tick, h.x, h.y, h.z);
        }
    }
    p = &tagPlans[sc.plan];
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_SPHERE && c->t <= sc.tick && sc.tick < c->t1) {
            /* a sphere: the plan's radius, colour, core colour and halo size; a big one (radius over 6: the
               Spirit Bomb) gets a solid core, fully solid from radius 12; a soft one (a glow) never */
            s32 idx = (s32)(c - p->cue);
            Vec4 at;
            f32 pr, solid;
            if ((u32)idx < 256 && (sc.sphereBlast[idx >> 5] & (1u << (idx & 31)))) continue;
            if (TagAttack_BigBall(c)) continue;   /* the Spirit Bomb, Vegeta's ball: bb_frame below */
            pr = TagPlan_BeamScale(c, (f32)sc.tick);
            solid = (pr - 4.5f) / 5.5f;
            sphere_centre(c, &at);
            draw_ball(&at, pr * sc.scale, ((u32)c->rgb[0] << 16) | ((u32)c->rgb[1] << 8) | c->rgb[2],
                      ((u32)c->core[0] << 16) | ((u32)c->core[1] << 8) | c->core[2], c->strength, 1.0f,
                      (c->flags & 4) ? BALL_RING : ((c->flags & 2) ? BALL_SOFT : BALL_SPHERE), solid < 0 ? 0.0f : solid);
        } else if (c->type == TAG_CUE_BEAM && c->charge <= sc.tick && sc.tick < c->fire + 6 && c->role >= 0 &&
                   !(c->flags & 32)) {   /* (an own look: the technique's own charge only) */
            /* the charge glow, in the beam's colour at the hand point (the plan's charge bones: a palm each, or
               between the palms): a third of its size at the charge's start, full at the fire, then fading over
               six frames; core half way to white, halo 2.5 radii */
            Role *r = &sc.role[(s32)c->role];
            s32 bones[2], n = 0, k;
            f32 size = c->radius > 0 ? c->radius : 3.0f, grow, fade = 1.0f;
            u32 rgb = beam_rgb(c, c->role);
            if (r->hidden || r->actor < 0) continue;
            grow = (f32)(sc.tick - c->charge) / (f32)(c->fire - c->charge > 1 ? c->fire - c->charge : 1);
            grow = 1.0f / 3.0f + 2.0f / 3.0f * (grow > 1 ? 1.0f : grow);
            if (sc.tick >= c->fire) fade = 1.0f - (sc.tick - c->fire + 1) / 6.0f;
            if (c->id & 0xFF) {
                bones[n++] = c->id & 0xFF;
                if ((c->id >> 8) & 0xFF) bones[n++] = (c->id >> 8) & 0xFF;
            } else bones[n++] = 0;
            if (PortGame_IsBT4() && chara_of(r->actor) == 16 && (u32)sc.plan < (u32)TagPlan_Count() &&
                tagPlans[sc.plan].name[0] == 'f' && tagPlans[sc.plan].name[1] == 'a' && tagPlans[sc.plan].name[11] == 'k') {
                n = 1; bones[0] = 31;
            }
            for (k = 0; k < n; k++) {
                Vec4 at;
                if (bones[k] == 0) at = beam_origin(r->actor, c);
                else if (bones[k] == 127) at = hand_point(r->actor, TAG_MUZZLE_MID, 0, 0);
                else if (bones[k] == 31 || bones[k] == 45) at = hand_mean(r->actor, bones[k] == 45);
                else at = bone_pos(r->actor, bones[k]);
                draw_ball(&at, size * grow, rgb, half_white(rgb), 2.5f, fade, BALL_GLOW, 0.0f);
            }
        }
    }
    bb_frame(p);
    if (cometN > 0) draw_comet();
    {
        s32 ri;
        for (ri = 0; ri < 2; ri++) {
            Role *r = &sc.role[ri];
            const TagPlanCue *c;
            Vec4 end, capPos;
            s32 age = 0;
            f32 width, tipR, prog;
            u32 rgb;
            if (r->actor < 0 || r->hidden || !r->beam || r->beamSlot < 0) continue;
            c = beam_cue(ri);
            if (!c || c->type != TAG_CUE_BEAM || sc.tick < c->fire || sc.tick >= c->stop || (c->flags & (1 | 32))) continue;
            if (!TagAttack_BeamForSlot(BattleSide_GetObjId(r->actor), r->beamSlot, &end, &age)) continue;
            prog = (f32)(sc.tick - c->fire + 1) / (f32)(c->travel > 0 ? c->travel : 1);
            capPos = end;
            width = TagAttack_BeamWidth(BattleSide_GetObjId(r->actor), r->beamSlot);
            tipR = 12.5f * (0.55f + 0.45f * width);
            if (tipR < 9.0f) tipR = 9.0f;
            if (tipR > 22.0f) tipR = 22.0f;
            /* Cover the flat end of the Galick Gun ribbon even in the
               side-on view. Its bright outer band grows with the shaft. */
            if (father_son_galick()) tipR = 12.0f + 16.0f * width;
            rgb = beam_rgb(c, ri);
            if (!rgb) rgb = 0x88CCFF;
            if (prog >= 0.15f)
                draw_ball(&capPos, tipR * 0.72f * sc.scale, rgb, half_white(rgb), 1.65f,
                          both_firing() ? 0.85f : 0.96f, BALL_GLOW, 0.0f);
            draw_ball(&capPos, tipR * sc.scale, rgb, half_white(rgb), both_firing() ? 1.38f : 1.52f,
                      both_firing() ? 0.88f : 0.96f, BALL_SOFT, 0.0f);
        }
    }
    /* a burst in a comet or just after it: a glow of the comet's colour over the blast, fading in 14 ticks */
    if (cometRgbLast && sc.tick - burstAt >= 0 && sc.tick - burstAt < 14) {
        f32 u = (sc.tick - burstAt) / 14.0f;
        draw_ball(&burstPos, (6.0f + 10.0f * u) * sc.scale, (u32)cometRgbLast, half_white((u32)cometRgbLast), 1.5f,
                  (1.0f - u) * 0.8f, BALL_SOFT, 0.0f);
    }
}
s32 TagAttack_TestBalls(void) { return ballsDrawn; }

/* From the effect task draw: 1 for an effect task of a fighter whose plan beam has stopped (2 frames on, until the
   plan ends): the beam's leftover particles drew large distorted squares round the shooter for seconds (Mirror Duo,
   Father-Son Galick). Only drawing is skipped; the effect itself runs on untouched. */
s32 TagAttack_SkipDraw(u32 tag) {
    extern s32 BtlScene_CharOwnerTag(s32);
    const TagPlan *p;
    s32 ri, i;
    if (sc.phase != PH_PLAY || (Port_TagAttackTest() && (Port_TagAttackTestValue(10) & 8))) return 0;
    p = &tagPlans[sc.plan];
    for (ri = 0; ri < TAG_ROLES; ri++) {
        s32 last = -1;
        if (ri == TAG_ROLE_VICTIM || sc.role[ri].actor < 0 ||
            !(tag & (u32)BtlScene_CharOwnerTag(BattleSide_GetObjId(sc.role[ri].actor)))) continue;
        if (probe_bit(16)) return 1;   /* fixture probe: no effect of the attackers at all */
        for (i = 0; i < p->cues; i++)
            if (p->cue[i].type == TAG_CUE_BEAM && p->cue[i].role == ri &&
                p->cue[i].stop + ((p->cue[i].flags & 16) ? BEAM_TAIL : 0) > last)
                last = p->cue[i].stop + ((p->cue[i].flags & 16) ? BEAM_TAIL : 0);
        if (last >= 0 && sc.tick >= last + 2) return 1;
    }
    return 0;
}

/* ---- scene life cycle ---------------------------------------------------------------------------------- */

/* The hand-back places. At the hand-back the picture cuts from the scene camera to each fighter's own battle camera,
   which stands behind the fighter, looking at the fighter's target (the lock-on camera: 2.4 to 3.3 x its camera
   distance max(10, height / 2 + 1) back, from about the chest's height to a little above, swung up to 45 degrees
   aside). A cast member the plan left in that space, or close beside the fighter, filled the picture from inside its
   body in the first seconds of play (Fusion Rush: Kid Trunks a few units beside Goten, in Goten's view; Accel Dance on
   BT4: Android 18 beside 17 in the camera of his first super attack). PCSX2 pushes hand-back places closer than 50
   units apart; here a fighter within HB_NEAR x the camera distance of another, or in its camera space (behind it, or
   ahead toward its target), is put beside that one: level with it (never behind it), HB_SIDE x its camera distance
   aside on the side it was on (else the other side, then farther), at the same height over the ground, where the way
   between them is free of the stage, inside the stage's limit, not close to another cast member nor in its camera
   space, and with none in its own camera space. The cut from the scene camera hides the move. Every cast member is
   checked as a viewer in role order (any of them may be a player's view, also online: the same on every machine); a
   fighter is moved at most once, and the lead never.
   Fixture trace 6997: (viewer role * 10 + moved role, how far it moved * 100, the place taken: 0-5, -1 none). */
#define HB_BACK 3.6f       /* camera space behind the viewer, x its camera distance (the farthest preset is 3.3) */
#define HB_SIDE 3.6f       /* the first place aside, x the viewer's camera distance (36 units for most fighters) */
#define HB_MARGIN 0.4f     /* body gap kept from the camera space, x the viewer's camera distance */
#define HB_NEAR 2.5f       /* nearer than this to another fighter, x that one's camera distance: moved aside */
static f32 snap_body_gap(s32 vObj, f32 hv, const Vec4 *pt, Vec4 *at);
static f32 hb_cam_dist(s32 obj) { f32 d = BtlCharApi_GetHeight(obj) * 0.5f + 1.0f; return d < 10.0f ? 10.0f : d; }
static s32 hb_target(s32 ri) {   /* the fighter a cast member's battle camera looks at */
    s32 x = sc.role[ri].actor, t = TagTeam_Target(x);
    if (t >= 0 && t != x && t < TagTeam_Count()) return t;
    return sc.role[ri == TAG_ROLE_VICTIM ? TAG_ROLE_LEAD : TAG_ROLE_VICTIM].actor;
}
static void hb_forward(s32 x, s32 t, f32 *fx, f32 *fz) {   /* horizontal, from x toward t (else x's facing) */
    BtlMovePose *a = pose_of(x);
    if (t >= 0 && t != x) {
        BtlMovePose *b = pose_of(t);
        f32 dx = b->pos.x - a->pos.x, dz = b->pos.z - a->pos.z, l = sqrtf(dx * dx + dz * dz);
        if (l > 1.0f) { *fx = dx / l; *fz = dz / l; return; }
    }
    *fx = sinf(a->rot.y); *fz = cosf(a->rot.y);
}
/* 1 when fighter y, moved by m, has its body within the margin of the space of x's battle camera (looking along f):
   behind x up to the camera's farthest place, and ahead of x as far (the camera trails x through there when x
   dashes at its target: Team Spirit Bomb's Goku ran past Vegeta and the camera went through his hair) */
static s32 hb_blocks(s32 x, f32 fx, f32 fz, s32 y, const Vec4 *m, const Vec4 *xm) {   /* (xm: x moved by xm) */
    s32 xo = BattleSide_GetObjId(x), yo = BattleSide_GetObjId(y), k, h, s;
    f32 dist, hy, margin;
    Vec4 chest, pt, at;
    if (xo < 0 || yo < 0) return 0;
    dist = hb_cam_dist(xo); hy = BtlCharApi_GetHeight(yo); margin = HB_MARGIN * dist;
    BtlCharApi_GetNodePos(xo, 17, &chest);
    for (k = -2; k <= 2; k++) {
        f32 a = k * 22.5f * DEG, ca = cosf(a), sa = sinf(a);
        f32 bx = -(fx * ca - fz * sa) * HB_BACK * dist, bz = -(fx * sa + fz * ca) * HB_BACK * dist;
        for (h = 0; h < 2; h++) {
            f32 by = h ? -1.2f * dist : 0.3f * dist;   /* y down: from just under the chest's height to above it */
            for (s = -10; s <= 10; s++) {
                f32 u = s / 10.0f;   /* (< 0: ahead of x, at the camera's height over x) */
                if (s == 0) continue;
                pt.x = chest.x + xm->x + bx * u - m->x; pt.y = chest.y + xm->y + by * fabsf(u) - m->y;
                pt.z = chest.z + xm->z + bz * u - m->z; pt.w = 1;
                if (snap_body_gap(yo, hy, &pt, &at) < margin) return 1;
            }
        }
    }
    return 0;
}
static s32 hb_near(s32 x, s32 y, const Vec4 *m) {   /* 1 when y, moved by m, is within HB_NEAR x x's camera distance */
    BtlMovePose *a = pose_of(x), *b = pose_of(y);
    f32 dx = b->pos.x + m->x - a->pos.x, dy = b->pos.y + m->y - a->pos.y, dz = b->pos.z + m->z - a->pos.z;
    return sqrtf(dx * dx + dy * dy + dz * dz) < HB_NEAR * hb_cam_dist(BattleSide_GetObjId(x));
}
static s32 hb_place(s32 xi, s32 yi, f32 fx, f32 fz) {
    extern f32 BtlStage_GetRadius(void);
    extern s32 BtlCam_TraceStage(Vec4 *, Vec4 *, Vec4 *, f32 *, s32 *);
    s32 x = sc.role[xi].actor, y = sc.role[yi].actor, xo = BattleSide_GetObjId(x), yo = BattleSide_GetObjId(y);
    BtlMovePose *px = pose_of(x), *py = pose_of(y);
    f32 dist = hb_cam_dist(xo), rx = fz, rz = -fx, limit = BtlStage_GetRadius();
    f32 ax = py->pos.x - px->pos.x, az = py->pos.z - px->pos.z, along = ax * fx + az * fz, lat = ax * rx + az * rz;
    f32 g0, clear;
    s32 found, c, side0 = lat < 0 ? -1 : 1;
    Vec4 from, ychest;
    g0 = ground_below(py->pos.x, py->pos.y - 400.0f, py->pos.z, &found);
    clear = py->pos.y - g0;   /* y down: its height over the ground, negative */
    if (along < 0) along = 0;   /* never behind the viewer */
    BtlCharApi_GetNodePos(xo, 17, &from);
    BtlCharApi_GetNodePos(yo, 17, &ychest);
    for (c = 0; c < 6; c++) {
        s32 side = (c & 1) ? -side0 : side0, zi, ok = 1, f2;
        f32 aside = HB_SIDE * dist * (1.0f + 0.4f * (c >> 1));
        Vec4 m, want, out;
        f32 nx = px->pos.x + fx * along + rx * side * aside, nz = px->pos.z + fz * along + rz * side * aside, ny = py->pos.y;
        if (limit > 0 && sqrtf(nx * nx + nz * nz) > limit - 10.0f) continue;
        if (found) {
            f32 g = ground_below(nx, ny - 400.0f, nz, &f2);
            if (!f2) continue;
            ny = g + clear;
        }
        m.x = nx - py->pos.x; m.y = ny - py->pos.y; m.z = nz - py->pos.z; m.w = 0;
        want.x = ychest.x + m.x; want.y = ychest.y + m.y; want.z = ychest.z + m.z; want.w = 1;
        if (BtlCam_TraceStage(&out, &want, &from, 0, 0)) continue;   /* a wall or rock between them */
        for (zi = 0; zi < TAG_ROLES && ok; zi++) {
            s32 z = sc.role[zi].actor;
            if (zi == yi || z < 0) continue;
            {   /* not close to another cast member, not in its camera space, and that one not in its own */
                f32 gx, gz;
                Vec4 none = {0, 0, 0, 0};
                if (hb_near(z, y, &m)) ok = 0;
                hb_forward(z, hb_target(zi), &gx, &gz);
                if (ok && hb_target(zi) != y && hb_blocks(z, gx, gz, y, &m, &none)) ok = 0;
                hb_forward(y, hb_target(yi), &gx, &gz);
                if (ok && hb_target(yi) != z && hb_blocks(y, gx, gz, z, &none, &m)) ok = 0;
            }
        }
        if (!ok) continue;
        py->pos.x = nx; py->pos.y = ny; py->pos.z = nz;
        if (Port_TagAttackTest()) Port_TagAttackTrace(6997, xi * 10 + yi, (s32)(sqrtf(m.x * m.x + m.y * m.y + m.z * m.z) * 100.0f), c, 0);
        return 1;
    }
    if (Port_TagAttackTest()) Port_TagAttackTrace(6997, xi * 10 + yi, 0, -1, 0);
    return 0;
}
static void hb_clear(void) {
    s32 xi, yi, moved = 0;
    for (xi = 0; xi < TAG_ROLES; xi++) {
        s32 x = sc.role[xi].actor, t;
        f32 fx, fz;
        Vec4 none = {0, 0, 0, 0};
        if (x < 0 || !TagTeam_IsAlive(x)) continue;
        t = hb_target(xi);
        hb_forward(x, t, &fx, &fz);
        for (yi = 0; yi < TAG_ROLES; yi++) {
            s32 y = sc.role[yi].actor;
            /* (the lead, whose player called the attack, keeps the place the plan gave it) */
            if (yi == xi || yi == TAG_ROLE_LEAD || y < 0 || y == t || (moved & 1 << yi) || !TagTeam_IsAlive(y)) continue;
            if ((hb_near(x, y, &none) || hb_blocks(x, fx, fz, y, &none, &none)) && hb_place(xi, yi, fx, fz)) moved |= 1 << yi;
        }
    }
}
static s32 releaseOwn = -1;   /* a starter whose own rush ran out: its recovery plays on (PCSX2 CANCEL) */
static void release(s32 success) {
    s32 ri;
    s32 completed = success && sc.phase == PH_PLAY;
    /* The hold ends the same way with or without the self-damage option. */
    s32 holder = completed && tagPlans[sc.plan].sacrifice ? sacrifice_actor() : -1;
    cleanup_fusion();
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        BtlMgrChr *c;
        BtlMovePose *p;
        if (r->actor < 0) continue;
        if (r->actor == releaseOwn && sc.phase == PH_DASH) continue;
        c = BtlChar_Get(r->actor);
        p = pose_of(r->actor);
        if (r->hidden && !r->hadHidden) BtlChar_ClearFlag(c, 0xB);
        r->hidden = 0;
        r->beam = 0;
        if (sc.phase == PH_PLAY) weapon_update(ri, 1);
        if (sc.phase == PH_PLAY) reset_face(ri);
        drop_borrowed(r);
        p->speed = 0; p->fallSpeed = ri == TAG_ROLE_VICTIM ? 1.0f : 0.0f;
        p->unkA0 = p->unkA4 = 0; p->rot.x = p->rot.z = 0;
        memset(&p->unk70, 0, sizeof(Vec4));
        BtlAct_ClearQueue(c);
        if (ri == TAG_ROLE_VICTIM || r->actor == holder) {
            s32 lying = ri == TAG_ROLE_VICTIM && sc.phase == PH_PLAY && r->seg >= 0 &&
                        (tagPlans[sc.plan].actor[ri].seg[r->seg].flags & TAG_SEG_STAY_DOWN);
            s32 action = lying ? 0xD8 : (success || sc.phase == PH_PLAY) ? 0xD9 : 0xB;
            s32 hp = BtlMember_GetActiveGauge(c)->health;
            if (lying) p->fallSpeed = 0.0f;
            if (completed && hp > 0 && alive(r->actor)) {
                TagDown *d = &down[r->actor];
                d->ticks = 300;
                d->pending = action;
                d->hp = hp;
                d->chara = chara_of(r->actor);
                d->member = c->curMember;
                if (!lying) p->fallSpeed = 4.0f;
            }
            BtlAct_Request(c, action);
        } else BtlAct_Request(c, 0xB);
    }
    if (sc.phase == PH_PLAY) hb_clear();   /* nobody left in a battle camera's space */
    rb_drop();   /* the lent Spirit Bomb (and the next scene may try again) */
    releaseOwn = -1;
    (void)success;
}
static void refund(s32 actor) { if ((u32)actor < (u32)CAP) meter[actor] = full_ticks(); }
s32 TagAttack_RushEnd(void);
static void finish(s32 success, s32 reason) {
    TagAttack_RushEnd();
    if (sc.phase == PH_PLAY && success) {
        s32 ri, due = sc.budget - sc.paid;
        /* scene_step runs on the first participant's turn. Give the others the same hand-back
           frame, otherwise a victim later in the actor list runs recovery immediately and
           clears the final damage total before the combo display reads it. */
        for (ri = 0; ri < TAG_ROLES; ++ri)
            if ((u32)sc.role[ri].actor < (u32)CAP) sc.handbackMask |= 1u << sc.role[ri].actor;
        if (due > 0) {
            sc.paid += due;
            TagBalance_Damage(BtlChar_Get(sc.victim), due, FINAL_FLAGS, sc.role[TAG_ROLE_LEAD].actor);
        }
        if (sc.sacrifice) {
            s32 dueSac = sc.budget - sc.sacPaid;
            if (dueSac > 0) {
                s32 sac = sacrifice_actor();
                sc.sacPaid += dueSac;
                TagBalance_Damage(BtlChar_Get(sac), dueSac, FINAL_FLAGS, sc.victim);
            }
        }
    }
    if (sc.phase >= PH_DASH) {
        extern void StgTint_Start(u32, s32, f32);
        StgTint_Start(0, 1, 0.3f);   /* the stage lights up again with the hand-back */
        release(success);
        if (Port_TagAttackTest()) {   /* (fixture: where the fighters are handed back, and the view check after it) */
            s32 ri;
            for (ri = 0; ri < TAG_ROLES; ri++) if (sc.role[ri].actor >= 0) {
                BtlMovePose *q = pose_of(sc.role[ri].actor);
                Port_TagAttackTrace(6993, ri * 100 + sc.role[ri].actor, (s32)(q->pos.x * 100.0f), (s32)(q->pos.y * 100.0f), (s32)(q->pos.z * 100.0f));
            }
            handbackLeft = HANDBACK_VIEWS * TagTeam_VisibleViews(); handbackViews = 0;
            handbackEye = handbackSight = 1e9f;
        }
    }
    trace(success ? EV_DONE : EV_CANCEL, reason, sc.paid, sc.victim >= 0 ? BtlMember_GetActiveGauge(BtlChar_Get(sc.victim))->health : 0);
    sc.phase = PH_NONE;
    sc.role[0].actor = sc.role[1].actor = sc.role[2].actor = -1;
}
static void clear_actor_fx(s32 actor) {
    extern void EftTechEvt_RequestExpire(s32 objId);
    extern void BtlScene_ResetCharacter(s32 objId);
    s32 objId;
    if (actor < 0) return;
    objId = BattleSide_GetObjId(actor);
    if (objId >= 0) {
        EftTechEvt_RequestExpire(objId);
        BtlScene_ResetCharacter(objId);
    }
    BtlAct_ClearQueue(BtlChar_Get(actor));
}
static void start_play(void) {
    s32 lead, other, ri, plan = choose_plan(sc.initiator, sc.acceptor, &lead, &other);
    if (plan < 0 || plan >= TagPlan_Count()) {
        trace(EV_REFUSE, sc.initiator, sc.acceptor, 0);
        refund(sc.initiator);
        sc.role[0].actor = sc.initiator; sc.role[1].actor = sc.acceptor; sc.role[2].actor = sc.victim;
        release(0);
        sc.phase = PH_NONE;
        return;
    }
    sc.plan = plan;
    sc.swapColours = chosenSwap;
    sc.role[TAG_ROLE_LEAD].actor = lead;
    sc.role[TAG_ROLE_PARTNER].actor = other;
    sc.role[TAG_ROLE_VICTIM].actor = sc.victim;
    for (ri = 0; ri < TAG_ROLES; ri++) clear_actor_fx(sc.role[ri].actor);
    if (sc.fusionChara != tagPlans[plan].fusionChara) cleanup_fusion();
    ensure_fusion_preload(plan);
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        s32 actor = r->actor;
        memset(r, 0, sizeof(*r));
        if ((u32)actor < (u32)CAP) down[actor].ticks = 0;
        r->actor = actor; r->seg = -1; r->beamSlot = -1; r->faceSet = -1;
        r->limbsFrame = -1; r->hasAttach = 0;
        r->snapT = -1000; r->posedFrame = r->earlyFrame = r->snapFrame = -1;
    }
    meter[sc.initiator] = meter[sc.acceptor] = 0;   /* both have paid once the dash connects (the starter's deferred
                                                       cost too, PCSX2 TICK on contact) */
    pay_cost(sc.initiator); pay_cost(sc.acceptor);   /* and both pay the cost setting's extra then */
    place_anchor();
    sc.budget = TagAttackDamage_Budget(tagPlans[plan].name);   /* the attack's own amount, else the general one */
    sc.sacrifice = tagPlans[plan].sacrifice && option(TAG_OPT_TAG_ATTACK_SACRIFICE);
    if (sc.sacrifice) sc.budget = sc.budget * option(TAG_OPT_TAG_ATTACK_SACRIFICE_POWER) / 100;
    sc.paid = sc.sacPaid = sc.weight = 0;
    memset(sc.sphereBlast, 0, sizeof(sc.sphereBlast));
    memset(sc.sphereTried, 0, sizeof(sc.sphereTried));
    sc.tick = -1; sc.hold = 0; sc.frozen = 0; sc.cue = 0; sc.wall = 0; sc.flashLen = 0;
    memset(sc.shakeLen, 0, sizeof(sc.shakeLen));
    sc.galickStream = 0;
    sc.phase = PH_PLAY;
    cometN = 0; cometRgbLast = 0; burstAt = -1000; crashActor = -1; holdCorr[0] = holdCorr[1] = 0;   /* (a new scene: no comet, no dust yet) */
    lateHit = 0;
    memset(pendingHit, 0, sizeof(pendingHit));
    memset(pendingContact, 0, sizeof(pendingContact));
    trace(EV_START, lead, other, sc.victim);
    if (Port_TagAttackTest()) for (ri = 0; ri < 2; ri++) {
        s32 slot;
        for (slot = 2; slot <= 4; slot++) {
            EftHSlot *fx = EftShot_GetSlot(sc.role[ri].actor, slot);
            trace(EV_CUE, 500 + ri * 10 + slot, BtlSuper_GetType(BtlChar_Get(sc.role[ri].actor), slot),
                  fx && fx->param ? fx->param->type * 1000 + fx->param->kind : -1);
        }
    }
    trace(EV_CUE, 300, (s32)(sc.scale * 100), (s32)sc.lift);
    if (Port_TagAttackTest()) {   /* the staging, for the parity comparison */
        Port_TagAttackTrace(6990, plan, (s32)(sc.anchor.x * 100.0f), (s32)(sc.anchor.y * 100.0f), (s32)(sc.anchor.z * 100.0f));
        Port_TagAttackTrace(6991, plan, (s32)(sc.yaw * 10000.0f), (s32)(sc.scale * 10000.0f), PortGame_IsBT4());
        Port_TagAttackTrace(6992, plan, chara_of(lead), chara_of(other), chara_of(sc.victim));
    }
}
static s32 scene_valid(void) {
    s32 ri;
    if (!BtlSeq_IsFighting()) return 0;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        s32 a = sc.role[ri].actor;
        if (a < 0 || !TagTeam_IsAlive(a) || BtlChar_TestFlag(BtlChar_Get(a), 7) || TagFusion_Hidden(a)) return 0;
    }
    return 1;
}
/* Facing parity (fixture runs): the posed bodies of the frame just shown, in world units, for comparison with
   the animatic (a developer check): per role its hidden state and yaw, pelvis, chest, shoulders, palms and
   head; per firing beam its muzzle and its end. */
static void parity_dump(void) {
    static const s8 bones[7] = {3, 17, 18, 32, 31, 45, 47};
    s32 ri, i;
    for (ri = 0; ri < TAG_ROLES; ri++) {
        Role *r = &sc.role[ri];
        const TagPlanCue *c;
        if (r->actor < 0) continue;
        Port_TagAttackTrace(6900 + ri, sc.tick, r->hidden ? 1 : 0, (s32)(pose_of(r->actor)->rot.y * 10000.0f), sc.hold);
        for (i = 0; i < 7; i++) {
            Vec4 b = bone_pos(r->actor, bones[i]);
            Port_TagAttackTrace(7000 + ri * 100 + bones[i], sc.tick, (s32)(b.x * 100.0f), (s32)(b.y * 100.0f), (s32)(b.z * 100.0f));
        }
        if (hold_exp(77) || hold_exp(76)) {   /* (contact probe: limb ends, root, clip and frame, clearance; 76: no guard) */
            static const s8 limbs[4] = {21, 35, 11, 15};
            Vec4 w = pose_of(r->actor)->pos;
            BobjObj *o = role_obj(ri);
            for (i = 0; i < 4; i++) {
                Vec4 b = bone_pos(r->actor, limbs[i]);
                Port_TagAttackTrace(7710 + ri * 10 + i, sc.tick, (s32)(b.x * 100.0f), (s32)(b.y * 100.0f), (s32)(b.z * 100.0f));
            }
            Port_TagAttackTrace(7750 + ri, sc.tick, (s32)(w.x * 100.0f), (s32)(w.y * 100.0f), (s32)(w.z * 100.0f));
            Port_TagAttackTrace(7700 + ri, sc.tick, r->anim, o ? (s32)(o->anim.frame * 10.0f) : -1, r->seg);
            {
                s32 lb = -1;
                f32 cl = body_clearance(r->actor, &lb);
                Port_TagAttackTrace(7790 + ri, sc.tick, (s32)(cl * 100.0f), lb, (s32)(r->groundLift * 100.0f));
            }
        }
        if (r->beam && (c = beam_cue(ri)) && c->type == TAG_CUE_BEAM && sc.tick >= c->fire) {
            Vec4 m = bone_pos(r->actor, c->bone), e;
            if (TagAttack_BeamForSlot(BattleSide_GetObjId(r->actor), r->beamSlot, &e, 0)) {
                Port_TagAttackTrace(6950 + ri, sc.tick, (s32)(m.x * 100.0f), (s32)(m.y * 100.0f), (s32)(m.z * 100.0f));
                Port_TagAttackTrace(6960 + ri, sc.tick, (s32)(e.x * 100.0f), (s32)(e.y * 100.0f), (s32)(e.z * 100.0f));
            }
        }
    }
}
/* Once per update, from the first participant that updates: the clock, the cues, the end. */
static void scene_step(void) {
    const TagPlan *p = &tagPlans[sc.plan];
    if (sc.ranFrame == frameNo) return;
    sc.ranFrame = frameNo;
    if (Port_TagAttackTest() && sc.tick >= 0) parity_dump();
    if (!scene_valid()) { refund(sc.initiator); refund(sc.acceptor); finish(0, 1); return; }
    step_fusion_preload();
    sc.wall++;
    sc.frozen = sc.hold > 0;
    if (sc.hold > 0) sc.hold--;
    else {
        if (sc.fusionRes >= 0 && sc.fusionObj < 0 && sc.fusionWait < 180) {
            s32 nextT = sc.tick + 1, k;
            for (k = sc.cue; k < p->cues && p->cue[k].t <= nextT; k++) {
                if (p->cue[k].type == TAG_CUE_SWAP && (p->cue[k].flags & 1)) { sc.fusionWait++; return; }
            }
        }
        sc.tick++;
        memset(pendingContact, 0, sizeof(pendingContact));   /* (one that was not posed is not carried on) */
        if (sc.tick > p->frames) { finish(1, 0); return; }
        while (sc.cue < p->cues && p->cue[sc.cue].t <= sc.tick) fire_cue(&p->cue[sc.cue++]);
    }
    hold_cues();
    beam_sounds();
}
/* ---- faces: the game's own eye and mouth parts by the default rules of PLAN-SCHEMA, "Facial expressions" ---- */

static s32 face_rule(s32 ri, s32 k) {
    const TagPlan *p = &tagPlans[sc.plan];
    const TagPlanSeg *s = &p->actor[ri].seg[k];
    s32 i, t = sc.tick;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_FACE && c->role == ri && c->t <= t && t < c->t1) return c->id;
    }
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_HOLD && c->t <= t && t < c->t1 && (c->role == ri || c->role2 == ri)) return TAG_FACE_STRAIN;
        if (c->type == TAG_CUE_BEAM && c->role == ri && c->charge <= t && t < c->stop)
            return t < c->fire ? TAG_FACE_STRAIN : TAG_FACE_SHOUT;
    }
    if (ri == TAG_ROLE_VICTIM) {
        s32 lastHit = -1000, heavy = 0, burst = 0;
        for (i = 0; i < p->cues; i++) {
            const TagPlanCue *c = &p->cue[i];
            if (c->t > t) break;
            if (c->type == TAG_CUE_HIT && c->role2 == TAG_ROLE_VICTIM) { lastHit = c->t; heavy = c->flags & 1; }
            if (c->type == TAG_CUE_BURST) burst = 1;
        }
        if (burst) return TAG_FACE_DEFEATED;
        if (t - lastHit < (heavy ? 14 : 8)) return TAG_FACE_PAIN;
        return lastHit >= 0 ? TAG_FACE_DAZED : TAG_FACE_PAIN;
    }
    if (s->contacts > 0 && t < s->t0 + (s32)s->contact[s->contacts - 1] + 5) return TAG_FACE_SHOUT;
    return TAG_FACE_NEUTRAL;
}
static void apply_face(s32 ri, s32 face) {
    Role *r = &sc.role[ri];
    BobjObj *obj = role_obj(ri);
    /* mouth mode per face: rest, jaw open, shape 2, shape 3, shape 1, rest, shape 4, jaw open */
    static const s8 mouth[8] = {0, 10, 6, 7, 5, 0, 8, 10};
    /* eyes: 9 the model's own, 1 shut */
    static const s8 eyes[8] = {9, 9, 9, 1, 1, 1, 9, 9};
    if (sc.tick < r->talkUntil) return;   /* a voice line's lip track plays */
    if (r->faceSet == face) return;
    r->faceSet = face;
    BtlObj_SetSubState(obj, 0, 0);
    if (mouth[face]) BtlObj_SetSubState(obj, mouth[face], 0);
    BtlObj_SetEyeFrame(obj, eyes[face]);
}
static void reset_face(s32 ri) {
    BobjObj *obj = role_obj(ri);
    BtlObj_SetSubState(obj, 0, 0);
    BtlObj_SetEyeFrame(obj, 9);
}
/* The pose's own facing, measured on the posed body (the matrices of the frame just built, posed at the root
   yaw p->rot.y): the chest front (perpendicular to the spine 3->17 and the shoulder line 32->18) and the face
   (the head node turned by the face direction calibrated in its frame), as azimuths relative to the root's
   facing, kept for the last 7 frames. The face is calibrated on the first frame the role is measured: head and
   chest front the same way there. */
static f32 vec_az(const f32 *v) { return atan2f(v[0], v[2]); }
static s32 chest_front(s32 actor, f32 *out) {
    Vec4 a = bone_pos(actor, 3), b = bone_pos(actor, 17), l = bone_pos(actor, 32), r = bone_pos(actor, 18);
    f32 up[3], rt[3], n;
    up[0] = b.x - a.x; up[1] = b.y - a.y; up[2] = b.z - a.z;
    rt[0] = r.x - l.x; rt[1] = r.y - l.y; rt[2] = r.z - l.z;
    out[0] = up[1] * rt[2] - up[2] * rt[1]; out[1] = up[2] * rt[0] - up[0] * rt[2]; out[2] = up[0] * rt[1] - up[1] * rt[0];
    n = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    if (n < 1e-4f) return 0;
    out[0] /= n; out[1] /= n; out[2] /= n;
    return 1;
}
static void measure_pose(s32 ri) {
    extern void BtlCharApi_GetNodeMtx(s32, s32, Mtx44 *);
    Role *r = &sc.role[ri];
    Mtx44 m;
    f32 fr[3], face[3], n, rows[3][3], yaw = pose_of(r->actor)->rot.y;
    s32 i, j;
    if (!chest_front(r->actor, fr)) return;
    BtlCharApi_GetNodeMtx(BattleSide_GetObjId(r->actor), 47, &m);
    for (i = 0; i < 3; i++) {
        n = sqrtf(m.m[i][0] * m.m[i][0] + m.m[i][1] * m.m[i][1] + m.m[i][2] * m.m[i][2]);
        for (j = 0; j < 3; j++) rows[i][j] = n > 1e-6f ? m.m[i][j] / n : (f32)(i == j);
    }
    if (!r->faceCal) {   /* world = local * M, so local = M * world */
        for (i = 0; i < 3; i++) r->faceLocal[i] = rows[i][0] * fr[0] + rows[i][1] * fr[1] + rows[i][2] * fr[2];
        r->faceCal = 1;
    }
    for (j = 0; j < 3; j++) face[j] = r->faceLocal[0] * rows[0][j] + r->faceLocal[1] * rows[1][j] + r->faceLocal[2] * rows[2][j];
    for (i = 6; i > 0; i--) { r->hist[i][0] = r->hist[i - 1][0]; r->hist[i][1] = r->hist[i - 1][1]; }
    r->hist[0][0] = fr[0] * fr[0] + fr[2] * fr[2] > 0.09f ? wrap_angle(vec_az(fr) - yaw) : r->hist[1][0];
    r->hist[0][1] = face[0] * face[0] + face[2] * face[2] > 0.09f ? wrap_angle(vec_az(face) - yaw) : r->hist[1][1];
    {   /* the face calibration of the first frame can be off (a BT4 head node turned 80 degrees in a strike pose):
           while the chest faces forward the face is taken to face forward too, and the difference is learnt */
        f32 ac = r->hist[0][0] < 0 ? -r->hist[0][0] : r->hist[0][0];
        if (PortGame_IsBT4() && ac < 30.0f * DEG) r->faceBias += wrap_angle(r->hist[0][1] - r->hist[0][0] - r->faceBias) * 0.2f;
        r->hist[0][1] = wrap_angle(r->hist[0][1] - r->faceBias);
    }
    if (r->histN < 7) r->histN++;
    r->chestRel += wrap_angle(r->hist[0][0] - r->chestRel) * 0.3f;
}
/* The turn that puts the pose's visible front where the root faces (PLAN-SCHEMA "Facing and charge fixes"): 180
   degrees when the pose is authored facing backwards (chest AND face more than 110 degrees round on 4 of the last
   7 frames: the Galick and Final Flash donor poses, bank-16 victims); for a twisted pose (a Kamehameha charge,
   chest ~130 degrees round, face forward) just enough that the chest is 80 degrees from the target (side-on), the
   head takes the rest; else 0. */
#define TWIST_MAX (80.0f * DEG)
static f32 pose_front_off(s32 ri) {
    Role *r = &sc.role[ri];
    f32 a[7], x;
    s32 i, j, votes = 0, n = r->histN;
    if (n <= 0) return 0.0f;
    for (i = 0; i < n; i++) {
        f32 c = r->hist[i][0] < 0 ? -r->hist[i][0] : r->hist[i][0], f = r->hist[i][1] < 0 ? -r->hist[i][1] : r->hist[i][1];
        votes += c > 110.0f * DEG && f > 110.0f * DEG;
        a[i] = r->hist[i][0];
    }
    if (votes >= (n < 4 ? n : 4)) return PI;
    for (i = 1; i < n; i++) for (j = i; j > 0 && a[j] < a[j - 1]; j--) { x = a[j]; a[j] = a[j - 1]; a[j - 1] = x; }
    x = a[n / 2];
    if (x > TWIST_MAX) return x - TWIST_MAX;
    if (x < -TWIST_MAX) return x + TWIST_MAX;
    return 0.0f;
}
/* Beams imply facing: from 8 frames before a beam's charge to 8 after its stop the shooter's visible front turns
   onto its target, eased over 8 frames; no turn when the authored yaw is already within about 10 degrees; a
   target more than 75 degrees above or below keeps the authored yaw (the plan's pitch aims), one 20-75 degrees
   off the horizon refines an authored pitch under 30 degrees (60 % of the elevation). */
#define FACE_STEEP (75.0f * DEG)
static f32 beam_facing(s32 ri, f32 yaw, f32 *pitch, Vec4 *pos) {
    const TagPlan *p = &tagPlans[sc.plan];
    Role *r = &sc.role[ri];
    s32 i, t = sc.tick;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_BEAM && c->role == ri && c->charge - 8 < t && t < c->stop + 8) {
            Vec4 aim, chest = bone_pos(r->actor, 17);
            f32 w, dx, dy, dz, h, elev;
            w = t < c->charge ? 1.0f - (c->charge - t) / 8.0f : t >= c->stop ? 1.0f - (t - c->stop + 1) / 8.0f : 1.0f;
            w = TagPlan_Ease(w < 0 ? 0.0f : w, TAG_EASE_SMOOTH);
            if (w <= 0) return yaw;
            plan_point(&c->at, &aim);
            dx = aim.x - pos->x; dz = aim.z - pos->z;
            dy = aim.y - (pos->y + (chest.y - pose_of(r->actor)->pos.y));
            h = sqrtf(dx * dx + dz * dz);
            elev = atan2f(-dy, h > 1e-4f ? h : 1e-4f);   /* + = the target is above (y is down) */
            if ((elev < 0 ? -elev : elev) < FACE_STEEP && h > 1e-3f) {
                f32 want, d, ad, k;
                r->frontOff += wrap_angle(pose_front_off(ri) - r->frontOff) * 0.35f;
                if (Port_TagAttackTest()) Port_TagAttackTrace(6980 + ri, sc.tick, (s32)(r->frontOff / DEG), (s32)(r->hist[0][0] / DEG), (s32)(r->hist[0][1] / DEG));
                want = atan2f(dx, dz) - r->frontOff;
                d = wrap_angle(want - yaw);
                ad = d < 0 ? -d : d;
                k = (ad - 6.0f * DEG) / (8.0f * DEG);   /* within ~10 degrees: left alone */
                k = k <= 0 ? 0.0f : k >= 1 ? 1.0f : TagPlan_Ease(k, TAG_EASE_SMOOTH);
                yaw += d * k * w;
            }
            {
                f32 ae = elev < 0 ? -elev : elev, ap = *pitch < 0 ? -*pitch : *pitch;
                if (ap < 30.0f * DEG && ae > 20.0f * DEG && ae < FACE_STEEP) *pitch += (-elev * 0.6f - *pitch) * w;
            }
            return yaw;
        }
    }
    return yaw;
}
/* ---- heads: the game's own head tracking (BtlChar_UpdateLook) turned toward a plan target ---------------- */

static s32 role_of_obj(s32 objId) {
    s32 ri;
    if (sc.phase != PH_PLAY) return -1;
    if (sc.fusionActive && sc.fusionObj >= 0 && objId == sc.fusionObj) return TAG_ROLE_LEAD;
    for (ri = 0; ri < TAG_ROLES; ri++)
        if (sc.role[ri].actor >= 0 && BattleSide_GetObjId(sc.role[ri].actor) == objId) return ri;
    return -1;
}
/* The point a fighter looks at now: a look cue, else (charging or firing) its beam's aim. */
static s32 look_point(s32 ri, Vec4 *out) {
    const TagPlan *p = &tagPlans[sc.plan];
    s32 i, t = sc.tick;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_LOOK && c->role == ri && c->t <= t && t < c->t1) { plan_point(&c->at, out); return 1; }
    }
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_BEAM && c->role == ri && c->charge <= t && t < c->stop) { plan_point(&c->at, out); return 1; }
    }
    return 0;
}
/* Head tracking (PLAN-SCHEMA "Head tracking must never look like a broken neck"): toward the target at most 45
   degrees sideways and 25 up/down from the body's facing, the turn spread over the upper spine (20 %), the neck
   (35 %) and the head (45 %) on top of the clip; beyond the limit plus 15 degrees, while hidden or while the body
   turns fast, it eases off (6 updates) instead of holding at the limit; the angles themselves follow smoothly, so
   it never flips sides at once. Applied after the engine sampled the pose, before the final matrices. */
#define LOOK_YAW (45.0f * DEG)
#define LOOK_PITCH (25.0f * DEG)
#define LOOK_MARGIN (15.0f * DEG)
extern void Quat_ToMtx(Mtx44 *, Quat *), Quat_FromMtx(Quat *, Mtx44 *);
extern BobjPart *BtlObj_GetNode(BobjObj *, s32);
extern f32 asinf(f32);
/* Turns part `node` of obj by `angle` about the world axis `u` (row vectors: world = local * parent). */
static void turn_part(BobjObj *obj, s32 node, const f32 *u, f32 angle) {
    BobjPart *part = BtlObj_GetNode(obj, node);
    f32 R[3][3], P[3][3], B[3][3], T[3][3], c = cosf(angle), s = sinf(angle), t = 1.0f - c;
    Mtx44 L, out;
    s32 i, j, k;
    if (!part) return;
    /* A (row form) = transpose of the column-form rotation about u */
    R[0][0] = t * u[0] * u[0] + c;        R[1][0] = t * u[0] * u[1] - s * u[2]; R[2][0] = t * u[0] * u[2] + s * u[1];
    R[0][1] = t * u[0] * u[1] + s * u[2]; R[1][1] = t * u[1] * u[1] + c;        R[2][1] = t * u[1] * u[2] - s * u[0];
    R[0][2] = t * u[0] * u[2] - s * u[1]; R[1][2] = t * u[1] * u[2] + s * u[0]; R[2][2] = t * u[2] * u[2] + c;
    for (i = 0; i < 3; i++) {   /* the parent's rotation, rows normalised */
        f32 n = sqrtf(part->parent.m[i][0] * part->parent.m[i][0] + part->parent.m[i][1] * part->parent.m[i][1] +
                      part->parent.m[i][2] * part->parent.m[i][2]);
        for (j = 0; j < 3; j++) P[i][j] = n > 1e-6f ? part->parent.m[i][j] / n : (f32)(i == j);
    }
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) {   /* B = P A P^T */
        f32 v = 0;
        for (k = 0; k < 3; k++) v += P[i][k] * R[k][0] * P[j][0] + P[i][k] * R[k][1] * P[j][1] + P[i][k] * R[k][2] * P[j][2];
        B[i][j] = v;
    }
    Quat_ToMtx(&L, &part->rot);
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) {
        T[i][j] = L.m[i][0] * B[0][j] + L.m[i][1] * B[1][j] + L.m[i][2] * B[2][j];
    }
    out = L;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) out.m[i][j] = T[i][j];
    Quat_FromMtx(&part->rot, &out);
    part->flags &= ~1u;
}
static void head_look(s32 ri) {
    Role *r = &sc.role[ri];
    BobjObj *obj = role_obj(ri);
    BtlMovePose *p = pose_of(r->actor);
    Vec4 at, head;
    f32 want = 0.0f, yaw = wrap_angle(p->rot.y + r->chestRel), dyaw = 0.0f, pitch = 0.0f, u[3], f[3], t[3], ang, n;
    s32 has = look_point(ri, &at);
    if (has && !r->hidden) {
        f32 dx, dy, dz, h;
        head = bone_pos(r->actor, 47);
        dx = at.x - head.x; dy = at.y - head.y; dz = at.z - head.z;
        h = sqrtf(dx * dx + dz * dz);
        if (h + (dy < 0 ? -dy : dy) > 1.0f) {
            dyaw = wrap_angle(atan2f(dx, dz) - yaw);
            pitch = atan2f(-dy, h);   /* + up (y is down) */
            want = (dyaw < LOOK_YAW + LOOK_MARGIN && dyaw > -LOOK_YAW - LOOK_MARGIN &&
                    pitch < LOOK_PITCH + LOOK_MARGIN && pitch > -LOOK_PITCH - LOOK_MARGIN) ? 1.0f : 0.0f;
        }
    }
    if (wrap_angle(yaw - r->lookYawPrev) > 12.0f * DEG || wrap_angle(yaw - r->lookYawPrev) < -12.0f * DEG) want = 0.0f;
    r->lookYawPrev = yaw;
    r->lookW += want > r->lookW ? 1.0f / 6.0f : -1.0f / 6.0f;
    if (r->lookW < 0) r->lookW = 0;
    if (r->lookW > 1) r->lookW = 1;
    if (want > 0) {
        if (dyaw > LOOK_YAW) dyaw = LOOK_YAW;
        if (dyaw < -LOOK_YAW) dyaw = -LOOK_YAW;
        if (pitch > LOOK_PITCH) pitch = LOOK_PITCH;
        if (pitch < -LOOK_PITCH) pitch = -LOOK_PITCH;
        r->lookYaw += (dyaw - r->lookYaw) * 0.3f;
        r->lookPitch += (pitch - r->lookPitch) * 0.3f;
    }
    r->lookOn = r->lookW > 0.01f;
    if (!r->lookOn || !obj) return;
    /* one rotation from the facing to the limited direction, shared out over spine, neck and head */
    f[0] = sinf(yaw); f[1] = 0; f[2] = cosf(yaw);
    t[0] = sinf(yaw + r->lookYaw) * cosf(r->lookPitch); t[1] = -sinf(r->lookPitch); t[2] = cosf(yaw + r->lookYaw) * cosf(r->lookPitch);
    u[0] = f[1] * t[2] - f[2] * t[1]; u[1] = f[2] * t[0] - f[0] * t[2]; u[2] = f[0] * t[1] - f[1] * t[0];
    n = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (n < 1e-5f) return;
    u[0] /= n; u[1] /= n; u[2] /= n;
    ang = asinf(n > 1.0f ? 1.0f : n) * r->lookW;
    if (f[0] * t[0] + f[1] * t[1] + f[2] * t[2] < 0) return;   /* (never behind: the limits keep it in front) */
    turn_part(obj, 17, u, ang * 0.20f);
    turn_part(obj, 46, u, ang * 0.35f);
    turn_part(obj, 47, u, ang * 0.45f);
}
static s32 finite_f(f32 x) { return x == x && x > -1e9f && x < 1e9f; }
/* Baked full-nelson attach step: places the holder's bone 0 relative to the victim's live chest (bone 17)
   using the body-class row and keeps the root shift across the hold and subsequent fall. */
static void nelson_step(s32 ri, const TagPlanCue *nc) {
    s32 vi = nc->role2, ha, va, cls, i, j, k;
    f32 trim[3], ax[3], ay[3], az[3], p17[3], p0w[3], r0[3][3], rx, ry, rz, want[3], delta[3], nextShift[3];
    f32 D[3][3], n;
    const f32 *row;
    BtlMgrChr *hc, *vc;
    BobjObj *ho, *vo;
    BobjPart *p0;
    Mtx44 m17, m0, md;
    Quat qd, qnew;
    BtlMovePose *hp;
    if ((u32)vi >= TAG_ROLES || sc.tick < nc->t || sc.tick >= nc->t1) return;
    ha = sc.role[ri].actor; va = sc.role[vi].actor;
    if (ha < 0 || va < 0) return;
    cls = TagClips_NelsonClass(chara_of(va), trim);
    row = TagClips_NelsonAttach(cls, sc.tick);
    if (!row) return;
    hc = BtlChar_Get(ha); vc = BtlChar_Get(va);
    ho = BtlChar_GetObj(hc); vo = BtlChar_GetObj(vc);
    p0 = ho ? BtlObj_GetNode(ho, 0) : 0;
    if (!ho || !vo || !p0) return;
    BtlCharApi_GetNodeMtx(vc->objId, 17, &m17);
    BtlCharApi_GetNodeMtx(hc->objId, 0, &m0);
    for (i = 0; i < 4; i++) for (j = 0; j < 3; j++) if (!finite_f(m17.m[i][j]) || !finite_f(m0.m[i][j])) return;
    for (i = 0; i < 4; i++) if (!finite_f(*(&p0->rot.x + i))) return;
    for (j = 0; j < 3; j++) { ax[j] = m17.m[0][j]; ay[j] = m17.m[1][j]; az[j] = m17.m[2][j]; p17[j] = m17.m[3][j]; p0w[j] = m0.m[3][j]; }
    for (i = 0; i < 3; i++) {
        f32 *v = i == 0 ? ax : i == 1 ? ay : az;
        n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (n < 1e-6f) return;
        v[0] /= n; v[1] /= n; v[2] /= n;
    }
    rx = row[0] + trim[0]; ry = row[1] + trim[1]; rz = row[2] + trim[2];
    for (i = 0; i < 3; i++) {
        want[i] = p17[i] + ax[i] * rx + ay[i] * ry + az[i] * rz;
        delta[i] = want[i] - p0w[i];
        nextShift[i] = sc.nelsonShift[i] + delta[i];
        if (!finite_f(nextShift[i]) || nextShift[i] > 80.0f || nextShift[i] < -80.0f) return;
    }
    for (i = 0; i < 3; i++) {
        n = sqrtf(m0.m[i][0] * m0.m[i][0] + m0.m[i][1] * m0.m[i][1] + m0.m[i][2] * m0.m[i][2]);
        if (n < 1e-6f) return;
        for (j = 0; j < 3; j++) r0[i][j] = m0.m[i][j] / n;
    }
    for (k = 0; k < 3; k++) {
        const f32 *col = &row[3 + 3 * k];
        f32 W[3];
        for (j = 0; j < 3; j++) W[j] = ax[j] * col[0] + ay[j] * col[1] + az[j] * col[2];
        for (i = 0; i < 3; i++) D[k][i] = r0[i][0] * W[0] + r0[i][1] * W[1] + r0[i][2] * W[2];
        n = sqrtf(D[k][0] * D[k][0] + D[k][1] * D[k][1] + D[k][2] * D[k][2]);
        if (n < 1e-6f) return;
        D[k][0] /= n; D[k][1] /= n; D[k][2] /= n;
    }
    Mtx_StoreIdentity(&md);
    for (k = 0; k < 3; k++) for (i = 0; i < 3; i++) md.m[k][i] = D[k][i];
    Quat_FromMtx(&qd, &md);
    Quat_Mul(&qnew, &p0->rot, &qd);
    n = sqrtf(qnew.x * qnew.x + qnew.y * qnew.y + qnew.z * qnew.z + qnew.w * qnew.w);
    if (n < 1e-6f || !finite_f(n)) return;
    qnew.x /= n; qnew.y /= n; qnew.z /= n; qnew.w /= n;
    p0->rot = qnew;
    p0->flags &= ~1u;
    hp = pose_of(ha);
    hp->pos.x += delta[0]; hp->pos.y += delta[1]; hp->pos.z += delta[2];
    sc.nelsonShift[0] = nextShift[0]; sc.nelsonShift[1] = nextShift[1]; sc.nelsonShift[2] = nextShift[2];
    sc.nelsonHasShift = 1;
    BtlChar_PoseToObj(hc, 1);
}
static void turn_bone_to(BobjObj *obj, s32 bid, s32 childId, const f32 *want) {
    BobjPart *part = BtlObj_GetNode(obj, bid), *child = BtlObj_GetNode(obj, childId);
    f32 cx, cy, cz, cn, wx, wy, wz, wn, dot, ux, uy, uz, un, ang, u[3];
    if (!part || !child) return;
    cx = child->mtx.m[3][0] - part->mtx.m[3][0];
    cy = child->mtx.m[3][1] - part->mtx.m[3][1];
    cz = child->mtx.m[3][2] - part->mtx.m[3][2];
    cn = sqrtf(cx * cx + cy * cy + cz * cz);
    wx = want[0]; wy = want[1]; wz = want[2];
    wn = sqrtf(wx * wx + wy * wy + wz * wz);
    if (cn < 1e-6f || wn < 1e-6f) return;
    cx /= cn; cy /= cn; cz /= cn;
    wx /= wn; wy /= wn; wz /= wn;
    dot = cx * wx + cy * wy + cz * wz;
    if (dot > 0.99999f) return;
    if (dot < -0.9999f) {
        f32 ax = (cx < 0.9f && cx > -0.9f) ? 1.0f : 0.0f;
        f32 ay = (cx < 0.9f && cx > -0.9f) ? 0.0f : 1.0f;
        ux = cy * 0.0f - cz * ay; uy = cz * ax - cx * 0.0f; uz = cx * ay - cy * ax;
        un = sqrtf(ux * ux + uy * uy + uz * uz);
        if (un < 1e-6f) return;
        u[0] = ux / un; u[1] = uy / un; u[2] = uz / un;
        ang = PI;
    } else {
        ux = cy * wz - cz * wy; uy = cz * wx - cx * wz; uz = cx * wy - cy * wx;
        un = sqrtf(ux * ux + uy * uy + uz * uz);
        if (un < 1e-6f) return;
        u[0] = ux / un; u[1] = uy / un; u[2] = uz / un;
        ang = atan2f(un, dot);
    }
    turn_part(obj, bid, u, ang);
}
static void apply_limbs(s32 ri) {
    Role *r;
    const TagPlanSeg *s;
    BobjObj *obj;
    Mtx44 savedXf;
    Quat savedLean;
    BobjBone *bone;
    s32 i, guard = 0;
    if ((u32)ri >= TAG_ROLES) return;
    r = &sc.role[ri];
    if (r->actor < 0 || r->limbsFrame == frameNo || r->seg < 0 || r->bad) return;
    r->limbsFrame = frameNo;
    s = &tagPlans[sc.plan].actor[ri].seg[r->seg];
    if (s->limbs <= 0 || !s->limb) return;
    obj = role_obj(ri);
    if (!obj || !obj->mdl.nodes) return;
    savedXf = obj->xf.mtx;
    savedLean = obj->look.node2;
    Mtx_StoreIdentity(&obj->xf.mtx);
    obj->look.node2.x = obj->look.node2.y = obj->look.node2.z = 0.0f;
    obj->look.node2.w = 1.0f;
    BtlObjPose_CalcMatrices(obj);
    for (bone = obj->mdl.nodes; bone && guard++ < 512;
         bone = bone->last ? 0 : (BobjBone *)((u8 *)bone + bone->next)) {
        for (i = 0; i < s->limbs; i++) {
            if (s->limb[i].bone == (s8)bone->id) {
                turn_bone_to(obj, s->limb[i].bone, s->limb[i].child, s->limb[i].dir);
                BtlObjPose_CalcMatrices(obj);
                break;
            }
        }
    }
    obj->xf.mtx = savedXf;
    obj->look.node2 = savedLean;
    BtlObjPose_CalcMatrices(obj);
}
static void attach_step(s32 ri) {
    Role *r = &sc.role[ri];
    const TagPlan *p = &tagPlans[sc.plan];
    const TagPlanCue *ac = 0;
    s32 i, t0, t1, easeIn, rel, toActor;
    f32 w, off[3];
    BtlMgrChr *oc;
    BtlMovePose *op;
    if ((u32)ri >= TAG_ROLES || r->actor < 0) return;
    for (i = 0; i < p->cues; i++) {
        const TagPlanCue *c = &p->cue[i];
        if (c->type == TAG_CUE_ATTACH && c->role == ri && sc.tick >= c->t && sc.tick < c->t1 + c->frames) ac = c;
    }
    if (!ac) { r->hasAttach = 0; return; }
    if ((u32)ac->role2 >= TAG_ROLES || sc.role[(s32)ac->role2].actor < 0) return;
    toActor = sc.role[(s32)ac->role2].actor;
    t0 = ac->t; t1 = ac->t1;
    easeIn = ac->charge > 0 ? ac->charge : 1;
    rel = ac->frames;
    if (sc.tick <= t1) {
        Vec4 hp, own, wo;
        f32 lo[3];
        apply_limbs((s32)ac->role2);
        hp = ac->id == 127 ? hand_point(toActor, TAG_MUZZLE_MID, 0, 0) : bone_pos(toActor, ac->id);
        own = bone_pos(r->actor, ac->bone);
        lo[0] = ac->at.x; lo[1] = ac->at.y; lo[2] = ac->at.z;
        axes_world(lo, &wo);
        off[0] = hp.x + wo.x - own.x;
        off[1] = hp.y + wo.y - own.y;
        off[2] = hp.z + wo.z - own.z;
        if (!finite_f(off[0]) || !finite_f(off[1]) || !finite_f(off[2])) return;
        r->attachOff[0] = off[0]; r->attachOff[1] = off[1]; r->attachOff[2] = off[2];
        r->hasAttach = 1;
    } else {
        if (!r->hasAttach) return;
        off[0] = r->attachOff[0]; off[1] = r->attachOff[1]; off[2] = r->attachOff[2];
    }
    w = (f32)(sc.tick - t0 + 1) / (f32)easeIn;
    if (w > 1.0f) w = 1.0f;
    if (sc.tick > t1) {
        f32 rw = 1.0f - (f32)(sc.tick - t1) / (f32)(rel > 0 ? rel : 1);
        if (rw < 0.0f) rw = 0.0f;
        w *= rw;
    }
    oc = BtlChar_Get(r->actor);
    op = pose_of(r->actor);
    op->pos.x += off[0] * w;
    op->pos.y += off[1] * w;
    op->pos.z += off[2] * w;
    BtlChar_PoseToObj(oc, 1);
    BtlObjPose_CalcMatrices(BtlChar_GetObj(oc));
}
/* From BtlChar_UpdateHead: 1 for a participant of a playing scene (its head is posed here; the native tracking
   eases out), 0 otherwise. Hold clips get their grip first. */
s32 TagAttack_HeadMode(s32 objId) {
    const TagPlanCue *nc = nelson_cue();
    s32 ri = role_of_obj(objId);
    Role *r;
    if (ri < 0) return 0;
    r = &sc.role[ri];
    {   /* the engine's own update after the actor hook may have turned the fighter: the plan's yaw again */
        BtlMovePose *p = pose_of(r->actor);
        f32 d = wrap_angle(p->rot.y - r->wantYaw);
        if (d > 0.001f || d < -0.001f) {
            if (r->yawFixes++ % 30 == 0) trace(EV_CUE, 460 + ri, (s32)(d / DEG), sc.tick);
            p->rot.y = r->wantYaw;
            BtlChar_PoseToObj(BtlChar_Get(r->actor), 1);
        }
    }
    apply_limbs(ri);
    attach_step(ri);
    if (nc && ri == nc->role && sc.tick >= nc->t && sc.tick < nc->t1) {
        nelson_step(ri, nc);
        r->lookOn = 0;
        return 1;
    }
    if (r->hold) {
        s32 h = -1, v = -1, k;
        for (k = 0; k < TAG_ROLES; k++) if (sc.role[k].hold) {
            if (sc.role[k].hold < 1110) h = k; else v = k;
        }
        TagClips_HoldPose(BtlChar_GetObj(BtlChar_Get(r->actor)), r->hold, r->holdFrame,
                          BtlChar_GetObj(BtlChar_Get(sc.role[h >= 0 ? h : TAG_ROLE_LEAD].actor)),
                          BtlChar_GetObj(BtlChar_Get(sc.role[v >= 0 ? v : TAG_ROLE_VICTIM].actor)));
        r->lookOn = 0;
        return 1;
    }
    head_look(ri);
    if (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0) {
        BobjObj *fobj = role_obj(ri);
        if (fobj) BtlObjPose_CalcMatrices(fobj);
    }
    return 1;
}
s32 TagAttack_LookDir(s32 objId, Vec4 *dir) {
    s32 ri = role_of_obj(objId);
    Vec4 at, head;
    f32 n;
    if (ri < 0 || !look_point(ri, &at)) return 0;
    head = bone_pos(sc.role[ri].actor, 47);
    dir->x = at.x - head.x; dir->y = at.y - head.y; dir->z = at.z - head.z; dir->w = 0;
    n = sqrtf(dir->x * dir->x + dir->y * dir->y + dir->z * dir->z);
    if (n < 0.5f) return 0;
    dir->x /= n; dir->y /= n; dir->z /= n;
    return 1;
}

static f32 wrap_angle(f32 a) {
    if (a > 1000.0f || a < -1000.0f || a != a) return 0.0f;
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}
/* Weapon users (Trunks (Sword) and the like: parameter flag 0x40 or 0x80) hold their weapon drawn through the
   plan's hand strikes, as their own sword strikes do (object flag 0x20 or 0x40, BtlCharApi_HasWeaponOut), and
   put it back between strikes and at the hand-back. */
#define OBJ_FLAGS(obj) ((u32 *)((u8 *)(obj) + 0xA40))
static void weapon_update(s32 ri, s32 restore) {
    extern s32 BtlCharApi_HasWeaponOut(s32);
    Role *r = &sc.role[ri];
    BobjObj *obj = BtlChar_GetObj(BtlChar_Get(r->actor));
    const TagPlanSeg *s;
    s32 want, pf;
    if (!obj || !obj->mdl.param) return;
    if (!r->weaponBit) {
        pf = *(s32 *)((u8 *)obj->mdl.param + 0x10);
        r->weaponBit = pf & 0x40 ? 0x20 : pf & 0x80 ? 0x40 : -1;
        if (r->weaponBit > 0) r->weaponOrig = *OBJ_FLAGS(obj) & r->weaponBit;
    }
    if (r->weaponBit <= 0) return;
    s = r->seg >= 0 ? &tagPlans[sc.plan].actor[ri].seg[r->seg] : 0;
    want = !restore && s && s->contacts > 0 && r->clip.hits > 0 && (limb_of(r->hitMask) == 21 || limb_of(r->hitMask) == 35);
    if (!restore && !want) {   /* a weapon cue: drawn for its window (a sword strike the clip has no hand hit for) */
        const TagPlan *pl = &tagPlans[sc.plan];
        s32 k;
        for (k = 0; k < pl->cues; k++)
            if (pl->cue[k].type == TAG_CUE_WEAPON && pl->cue[k].role == ri && pl->cue[k].t <= sc.tick &&
                sc.tick < pl->cue[k].t1) { want = 1; break; }
    }
    if (want) *OBJ_FLAGS(obj) |= r->weaponBit;
    else *OBJ_FLAGS(obj) = (*OBJ_FLAGS(obj) & ~(u32)r->weaponBit) | r->weaponOrig;
    if (want != r->weaponOut) {
        r->weaponOut = want;
        trace(EV_CUE, 620 + ri, want, BtlCharApi_HasWeaponOut(BattleSide_GetObjId(r->actor)));
    }
}
/* Ground clearance of a posed fighter: the lowest of its body points (pelvis, chest, head with the head's own
   reach, knees, feet, elbows, wrists) against the stage's ground right under each point; > 0 = above it. */
static f32 body_clearance(s32 actor, s32 *lowBone) {
    static const s8 bones[11] = {3, 17, 47, 10, 14, 11, 15, 20, 34, 21, 35};
    static const f32 reach[11] = {2.5f, 2.5f, 3.5f, 1.0f, 1.0f, 0.5f, 0.5f, 1.0f, 1.0f, 0.5f, 0.5f};
    f32 low = 1e9f;
    s32 i, found;
    for (i = 0; i < 11; i++) {
        Vec4 b = bone_pos(actor, bones[i]);
        f32 g = ground_below(b.x, b.y - 400.0f, b.z, &found), c;
        if (!found) continue;
        c = g - b.y - reach[i];   /* y down */
        if (c < low) { low = c; if (lowBone) *lowBone = bones[i]; }
    }
    return low;
}
/* The pose of this tick (root, yaw, lean, clip frame as set) put into the model now, and lifted until no body
   point is under the ground: an airborne fighter whose body swings below its root (a back flip, a landing
   somersault) went into rising or sloped ground and, upside down, into flat ground with the head. Only lifts, by
   exactly the depth: on flat ground a standing fighter has no point under it and does not move. */
static void ground_guard(s32 ri) {
    Role *r = &sc.role[ri];
    BtlMgrChr *c = BtlChar_Get(r->actor);
    BobjObj *obj = BtlChar_GetObj(c);
    BtlMovePose *p = pose_of(r->actor);
    f32 low;
    s32 pass;
    if (!obj || hold_exp(76)) return;   /* (76: probe runs without the guard, for the before numbers) */
    for (pass = 0; ; pass++) {   /* (the model is posed again after the last lift: what is drawn is checked) */
        BtlChar_PoseToObj(c, 1);
        BtlObjAnim_SamplePose(obj);
        BtlObjPose_CalcMatrices(obj);
        if (pass == 3) break;
        low = body_clearance(r->actor, 0);
        if (low >= 0.0f || low < -200.0f) break;
        p->pos.y += low - 0.05f;   /* y down: up by the depth (and a hair, against rounding on slopes) */
        r->groundLift += 0.05f - low;
    }
}
/* ---- the contact on the hit tick ---------------------------------------------------------------------- */
/* The contact fit aims each blow when its segment starts, from the plan and the clips playing then. What it cannot
   see is drawn only on the hit tick: the victim's reaction clip starts on that tick (most reactions do), and a
   strike whose limb reaches the body a tick after or before the plan's hit tick. So on the first picture of each
   blow's hit tick (with or without a spark) the striker and the victim are posed as they will be drawn (clip frame,
   body lean, the segment's limb directions), the striking limb's gap to the victim's body is measured (the body as
   capsules: trunk, neck, head, arms, legs, radii by the victim's height) and closed by moving the striker; the
   shift holds through the hitstop and eases out over the next SNAP_OUT ticks. The striker's root does not go below
   the ground (a root on the floor stays on it; the engine's ground collision would put it back): the height it
   cannot go down by lifts the victim instead, at most 0.8 of its height (the victim is in its hit reaction; a
   standing kick on a small enemy otherwise passed over his head). A gap larger than a body blow's reach (12 units
   plus the fighters' height difference) is left as staged. Timing, damage and the plan's moves are unchanged; only
   where the two bodies meet on the hit picture. */
#define SNAP_OUT 3
static void pose_role(s32 ri);
static void apply_limbs(s32 ri);
/* The body lean of the pose's two lean angles, now (as the engine builds it after the actor hook, BtlChar_UpdateLean). */
static void lean_now(BobjObj *o, const BtlMovePose *q) {
    Vec4 l;
    l.x = -q->unkA0; l.y = 0.0f; l.z = q->unkA4; l.w = 0.0f;
    Quat_FromEuler(&o->look.node2, &l);
}
/* The segment's limb directions on the pose just sampled, now (the head update applies them again, unchanged). */
static void limbs_now(s32 ri) {
    s32 lf = sc.role[ri].limbsFrame;
    sc.role[ri].limbsFrame = -1;
    apply_limbs(ri);
    sc.role[ri].limbsFrame = lf;
}
static const s8 bodyCap[12][2] = {{2, 16}, {16, 17}, {17, 46}, {18, 32}, {19, 20}, {20, 21}, {33, 34}, {34, 35},
                                  {8, 10}, {10, 11}, {12, 14}, {14, 15}};
static const f32 bodyCapR[12] = {0.14f, 0.15f, 0.11f, 0.10f, 0.06f, 0.05f, 0.06f, 0.05f, 0.08f, 0.06f, 0.08f, 0.06f};
/* The surface gap from a point to the victim's body (and the body point it is nearest to). */
static f32 snap_body_gap(s32 vObj, f32 hv, const Vec4 *pt, Vec4 *at) {
    f32 best = 1e9f;
    s32 i;
    Vec4 A, B;
    for (i = 0; i < 13; i++) {
        f32 ab[3], u = 0.0f, l2, q[3], d, rad;
        BtlCharApi_GetNodePos(vObj, i < 12 ? bodyCap[i][0] : 46, &A);
        BtlCharApi_GetNodePos(vObj, i < 12 ? bodyCap[i][1] : 47, &B);
        ab[0] = B.x - A.x; ab[1] = B.y - A.y; ab[2] = B.z - A.z;
        l2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
        if (i == 12) {   /* the head: a sphere on the head node, a little along the neck */
            f32 l = sqrtf(l2) > 0.001f ? sqrtf(l2) : 1.0f;
            q[0] = B.x + ab[0] / l * 0.10f * hv; q[1] = B.y + ab[1] / l * 0.10f * hv; q[2] = B.z + ab[2] / l * 0.10f * hv;
            rad = 0.12f;
        } else {
            if (l2 > 1e-6f) u = ((pt->x - A.x) * ab[0] + (pt->y - A.y) * ab[1] + (pt->z - A.z) * ab[2]) / l2;
            if (u < 0.0f) u = 0.0f;
            if (u > 1.0f) u = 1.0f;
            q[0] = A.x + ab[0] * u; q[1] = A.y + ab[1] * u; q[2] = A.z + ab[2] * u;
            rad = bodyCapR[i];
        }
        d = sqrtf((pt->x - q[0]) * (pt->x - q[0]) + (pt->y - q[1]) * (pt->y - q[1]) + (pt->z - q[2]) * (pt->z - q[2])) - rad * hv;
        if (d < best) { best = d; at->x = q[0]; at->y = q[1]; at->z = q[2]; at->w = 1.0f; }
    }
    return best;
}
/* The ground's share of a role's height at plan time t, as root_world places it (1 = standing on the ground). */
static f32 role_floor_w(s32 ri, f32 t) {
    const TagPlanActor *a = &tagPlans[sc.plan].actor[ri];
    f32 p[3], rot[3];
    s32 floor;
    TagPlan_RootAt(a, t, p, rot, &floor);
    if (!floor && tagPlans[sc.plan].ground > 0 && p[1] >= tagPlans[sc.plan].ground - 0.5f) floor = 1;
    return floor ? 1.0f : floor_weight(a, t);
}
/* The contact shift in force on a role now: whole on its hit tick (the clock stays there through the hitstop),
   then eased out. */
static void snap_at(const Role *r, f32 *x, f32 *y, f32 *z) {
    f32 w = 0.0f;
    if (sc.tick >= r->snapT && sc.tick <= r->snapT + SNAP_OUT) w = 1.0f - (f32)(sc.tick - r->snapT) / (f32)(SNAP_OUT + 1);
    *x = r->snap[0] * w; *y = r->snap[1] * w; *z = r->snap[2] * w;
}
static s32 limb_of_bone(s32 bone) {
    switch (bone) {
    case 31: case 20: return 21;
    case 45: case 34: return 35;
    case 10: return 11;
    case 14: return 15;
    case 11: case 15: case 21: case 35: return bone;
    default: return 21;
    }
}
static void contact_snap(s32 ri, const TagPlanCue *hc, Vec4 *pos, f32 yaw, f32 pitch, f32 roll, s32 lockRoot) {
    Role *r = &sc.role[ri], *vr = &sc.role[TAG_ROLE_VICTIM];
    s32 isFusion = (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0);
    BobjObj *obj = role_obj(ri), *vobj;
    BtlMgrChr *c = BtlChar_Get(r->actor), *vc;
    BtlMovePose *p = pose_of(r->actor), *vp;
    s32 objId = role_obj_id(ri), vObj, limb;
    f32 hs, hv, g, d, sh[3], w, rem, vdy = 0.0f, ox, oy, oz;
    Vec4 lb, at;
    if (hc->flags & 2) return;   /* a blast landing */
    if (hc->role2 >= 0 && hc->role2 != TAG_ROLE_VICTIM) return;
    if (!obj || r->seg < 0 || r->hidden || r->hold || r->nelson || vr->actor < 0 || vr->hold || vr->nelson) return;
    if (vr->posedFrame != frameNo) { pose_role(TAG_ROLE_VICTIM); vr->earlyFrame = frameNo; }
    vc = BtlChar_Get(sc.victim); vp = pose_of(sc.victim); vobj = BtlChar_GetObj(vc); vObj = BattleSide_GetObjId(sc.victim);
    if (!vobj || !vc) return;
    /* the striker as it is drawn this picture */
    if (isFusion) {
        Vec4 lean;
        BobjPart *n0;
        obj->xf.pos = *pos; obj->xf.pos.w = 1.0f;
        obj->xf.rot.x = 0.0f; obj->xf.rot.y = wrap_angle(yaw); obj->xf.rot.z = 0.0f; obj->xf.rot.w = 0.0f;
        lean.x = wrap_angle(pitch); lean.y = 0.0f; lean.z = wrap_angle(-roll); lean.w = 0.0f;
        Quat_FromEuler(&obj->look.node2, &lean);
        BtlObjAnim_SamplePose(obj);
        if (!lockRoot && (n0 = BtlObj_GetNode(obj, 0))) {
            f32 oyw = wrap_angle(yaw) + PI, ca = cosf(oyw), sa = sinf(oyw);
            obj->xf.pos.x -= n0->pos.x * ca + n0->pos.z * sa;
            obj->xf.pos.y -= n0->pos.y;
            obj->xf.pos.z -= -n0->pos.x * sa + n0->pos.z * ca;
        }
        BtlObjXf_Update(obj);
        BtlObjPose_CalcMatrices(obj);
    } else {
        p->pos = *pos; p->rot.x = 0; p->rot.y = wrap_angle(yaw); p->rot.z = 0;
        p->unkA0 = wrap_angle(-pitch); p->unkA4 = wrap_angle(-roll);
        BtlChar_PoseToObj(c, 1);
        BtlObjAnim_SamplePose(obj);
        lean_now(obj, p);
        BtlObjPose_CalcMatrices(obj);
    }
    limbs_now(ri);
    BtlChar_PoseToObj(vc, 1);
    BtlObjAnim_SamplePose(vobj);
    lean_now(vobj, vp);
    BtlObjPose_CalcMatrices(vobj);
    limbs_now(TAG_ROLE_VICTIM);
    hs = BtlCharApi_GetHeight(objId); hv = BtlCharApi_GetHeight(vObj);
    if (hv < 1.0f) hv = 19.5f;
    if (hs < 1.0f) hs = 19.5f;
    limb = r->clip.hits > 0 ? limb_of(r->hitMask) : limb_of_bone(hc->bone);
    if (tagPlans[sc.plan].actor[ri].seg[r->seg].contacts > 1) {
        /* a barrage: either hand (or foot) of the pair strikes */
        s32 o = limb == 21 ? 35 : limb == 35 ? 21 : limb == 11 ? 15 : 11;
        Vec4 lo, ao;
        BtlCharApi_GetNodePos(objId, limb, &lb);
        BtlCharApi_GetNodePos(objId, o, &lo);
        if (snap_body_gap(vObj, hv, &lo, &ao) < snap_body_gap(vObj, hv, &lb, &at)) limb = o;
    }
    BtlCharApi_GetNodePos(objId, limb, &lb);
    g = snap_body_gap(vObj, hv, &lb, &at) - 0.06f * hs;   /* (the fist / foot) */
    if (g <= 0.03f * hv) return;
    d = sqrtf((at.x - lb.x) * (at.x - lb.x) + (at.y - lb.y) * (at.y - lb.y) + (at.z - lb.z) * (at.z - lb.z));
    if (d < 0.001f) return;
    g += 0.01f * hv;
    sh[0] = (at.x - lb.x) * g / d; sh[1] = (at.y - lb.y) * g / d; sh[2] = (at.z - lb.z) * g / d;
    if (g > 12.0f + fabsf(hs - hv)) return;   /* farther than a body blow reaches: as staged */
    /* a root on the ground stays on it: the height it would go down by lifts the victim, the height it would go up
       by lowers an airborne victim */
    w = role_floor_w(ri, (f32)sc.tick);
    rem = sh[1] * w; sh[1] -= rem;
    if (sh[1] > 0.0f) {   /* nor under the ground (the engine's ground collision puts a root there back on it) */
        s32 found;
        f32 gy = ground_below(pos->x + sh[0], pos->y - 400.0f, pos->z + sh[2], &found), room = gy - pos->y;
        if (found) {
            if (room < 0.0f) room = 0.0f;
            if (sh[1] > room) { rem += sh[1] - room; sh[1] = room; }
        }
    }
    if (rem > 0.0f) vdy = -(rem < 0.8f * hv ? rem : 0.8f * hv);
    else if (rem < 0.0f) vdy = -rem * (1.0f - role_floor_w(TAG_ROLE_VICTIM, (f32)sc.tick));
    snap_at(r, &ox, &oy, &oz);   /* (the earlier shift still in force is in pos already) */
    r->snap[0] = ox + sh[0]; r->snap[1] = oy + sh[1]; r->snap[2] = oz + sh[2]; r->snapT = sc.tick;
    r->snapFrame = frameNo; r->snapDown = sh[1] > 0.0f ? sh[1] : 0.0f;
    pos->x += sh[0]; pos->y += sh[1]; pos->z += sh[2];
    if (vdy != 0.0f) {
        snap_at(vr, &ox, &oy, &oz);
        vr->snap[0] = ox; vr->snap[1] = oy + vdy; vr->snap[2] = oz; vr->snapT = sc.tick;
        vp->pos.y += vdy;
        BtlChar_PoseToObj(vc, 1);
        BtlObjAnim_SamplePose(vobj);
        lean_now(vobj, vp);
        BtlObjPose_CalcMatrices(vobj);
        limbs_now(TAG_ROLE_VICTIM);
    }
    trace(EV_CUE, 110 + ri, (s32)(sqrtf(sh[0] * sh[0] + sh[1] * sh[1] + sh[2] * sh[2]) * 10.0f), (s32)(vdy * 10.0f));
}
/* After a contact shift down the ground lifted the striker back by `up` (ground_guard; at most the shift): the victim
   goes up by that much instead (the whole lift of the victim at most 0.8 of its height). */
static void ground_to_victim(s32 ri, f32 up) {
    Role *vr = &sc.role[TAG_ROLE_VICTIM];
    BtlMgrChr *vc = BtlChar_Get(sc.victim);
    BtlMovePose *vp = pose_of(sc.victim);
    BobjObj *vobj = BtlChar_GetObj(vc);
    f32 hv = BtlCharApi_GetHeight(BattleSide_GetObjId(sc.victim)), ox, oy, oz;
    if (!vobj || vr->actor < 0 || vr->hold || vr->nelson) return;
    if (hv < 1.0f) hv = 19.5f;
    snap_at(vr, &ox, &oy, &oz);
    if (up > 0.8f * hv + oy) up = 0.8f * hv + oy;   /* (oy: the lift in force, up is negative y) */
    if (up <= 0.01f) return;
    vr->snap[0] = ox; vr->snap[1] = oy - up; vr->snap[2] = oz; vr->snapT = sc.tick;
    vp->pos.y -= up;
    BtlChar_PoseToObj(vc, 1);
    BtlObjAnim_SamplePose(vobj);
    lean_now(vobj, vp);
    BtlObjPose_CalcMatrices(vobj);
    limbs_now(TAG_ROLE_VICTIM);
    trace(EV_CUE, 113 + ri, (s32)(up * 10.0f), sc.tick);
}
static void pose_role(s32 ri) {
    Role *r = &sc.role[ri];
    const TagPlanActor *a = &tagPlans[sc.plan].actor[ri];
    BtlMgrChr *c = BtlChar_Get(r->actor);
    s32 isFusion = (ri == TAG_ROLE_LEAD && sc.fusionActive && sc.fusionObj >= 0);
    BobjObj *obj = role_obj(ri);
    BtlMovePose *p = pose_of(r->actor);
    f32 u, yaw, pitch, roll, t = sc.tick < 0 ? 0.0f : (f32)sc.tick;
    s32 k = TagPlan_SegmentAt(a, t, &u);
    Vec4 pos;
    if (r->earlyFrame == frameNo) return;   /* posed early this update by a striker's contact (contact_snap) */
    r->posedFrame = frameNo;
    if (k < 0) return;
    if (k != r->seg) { enter_segment(ri, k); r->bad = 0; }
    else if (!r->bad) {
        /* A clip that throws the body far from its root (seen with a few technique clips) is replaced by the
           flight idle for the rest of its segment. */
        Vec4 q = bone_pos(r->actor, 17), w = p->pos;
        f32 dx = q.x - w.x, dy = q.y - w.y, dz = q.z - w.z;
        if (dx * dx + dy * dy + dz * dz > 1500.0f * 1500.0f) {
            r->bad = 1;
            if (isFusion) BtlObjAnim_Play(obj, 0, 38, 1);
            else BtlAnim_Play(c, 38, 0.0f);
            obj->anim.blend = 0;
            lock_root(obj);
            r->anim = 38; r->hold = 0; r->nelson = 0;
            read_clip(obj, r);
            trace(EV_CUE, 450 + ri, k, (s32)sqrtf(dx * dx + dy * dy + dz * dz));
        }
    }
    obj->anim.prevFrame = obj->anim.frame;
    obj->anim.frame = TagPlan_SourceFrame(&a->seg[k], u, &r->clip);
    if (r->hold) { r->holdFrame = obj->anim.frame; obj->anim.frame = TagClips_HoldSource(r->hold, r->holdFrame); }
    obj->anim.step = 0;
    /* Every picture of a hitstop holds the blend, the last one too (the clock stays on the hit tick through it):
       on the last one the victim's reaction blend ran on (a blend of 2 completed there), so the struck body slid
       away from the fist while the hit picture was still frozen (6 units on Final Kamehameha's last blow). */
    if (obj->anim.blend > 0 && sc.hold <= 0 && !sc.frozen) {
        obj->anim.blend -= obj->anim.blendStep;
        if (obj->anim.blend < 0) obj->anim.blend = 0;
    }
    root_world(ri, t, &pos, &yaw, &pitch, &roll);
    if (sc.fusionActive && (ri == TAG_ROLE_LEAD || ri == TAG_ROLE_PARTNER)) {
        BtlChar_SetHeldFlag(c, 0xB);
    }
    if (isFusion && obj) {
        Vec4 lean;
        BobjPart *n0;
        obj->xf.pos = pos; obj->xf.pos.w = 1.0f;
        obj->xf.rot.x = 0.0f; obj->xf.rot.y = wrap_angle(yaw); obj->xf.rot.z = 0.0f; obj->xf.rot.w = 0.0f;
        obj->xf.scale = 1.0f;
        lean.x = wrap_angle(pitch); lean.y = 0.0f; lean.z = wrap_angle(-roll); lean.w = 0.0f;
        Quat_FromEuler(&obj->look.node2, &lean);
        BtlObjAnim_SamplePose(obj);
        if (!(a->seg[k].flags & TAG_SEG_LOCK_ROOT) && (n0 = BtlObj_GetNode(obj, 0))) {
            f32 oy = wrap_angle(yaw) + PI, ca = cosf(oy), sa = sinf(oy);
            obj->xf.pos.x -= n0->pos.x * ca + n0->pos.z * sa;
            obj->xf.pos.y -= n0->pos.y;
            obj->xf.pos.z -= -n0->pos.x * sa + n0->pos.z * ca;
        }
        BtlObjXf_Update(obj);
        BtlObjPose_CalcMatrices(obj);
    }
    {
        const TagPlanCue *nc = nelson_cue();
        if (nc && ri == nc->role && sc.tick >= nc->t && sc.nelsonHasShift) {
            pos.x += sc.nelsonShift[0]; pos.y += sc.nelsonShift[1]; pos.z += sc.nelsonShift[2];
        }
    }
    if (r->hold && Port_TagAttackTest() && sc.tick % 30 == 0)   /* (fixture: the shared root before the template) */
        Port_TagAttackTrace(6920 + ri, sc.tick, (s32)(pos.x * 100.0f), (s32)(pos.y * 100.0f), (s32)(pos.z * 100.0f));
    if (r->hold) {
        /* the full nelson: holder and held share the root; each stands at its template offset from it */
        s32 h = -1, v = -1, q;
        f32 off[3];
        for (q = 0; q < TAG_ROLES; q++) if (sc.role[q].hold) { if (sc.role[q].hold < 1110) h = q; else v = q; }
        TagClips_HoldOffset(r->hold, r->holdFrame, BtlChar_GetObj(BtlChar_Get(sc.role[h >= 0 ? h : TAG_ROLE_LEAD].actor)),
                            BtlChar_GetObj(BtlChar_Get(sc.role[v >= 0 ? v : TAG_ROLE_VICTIM].actor)), off);
        if (Port_TagAttackTest() && sc.tick % 30 == 0)   /* (fixture: the hold template's offset, x100) */
            Port_TagAttackTrace(6930 + ri, sc.tick * 10000 + r->hold, (s32)(off[0] * 100.0f), (s32)(off[1] * 100.0f), (s32)(off[2] * 100.0f));
        /* the template's offset is in the model's frame (turned 180 degrees from the actor's) */
        if (hold_exp(4) || hold_exp(5)) off[0] = off[1] = off[2] = 0;
        if (h == ri && hold_exp(8))
            /* Phase 8b: the grip. Template + clips put Goku 10 units behind Raditz, his palms 6.6 behind Raditz's
               shoulders (measured, constant through the hold, BT3 and BT4); PCSX2 has his hands at Raditz's neck.
               The holder's body moves 3 times as far as its root while the hold clips play (measured: root +7.3,
               chest +21.6: the clips carry the pair placement scaled with the model), so the root moves 6.6 / 2.96.
               A fixed offset (a live correction from the drawn pose ran away). Heights stay the template's: the
               hands sit 2 units above the shoulders, behind the head, as in the PCSX2 hold. */
            off[2] -= 2.23f * sc.scale;
        pos.x += -off[0] * cosf(yaw) - off[2] * sinf(yaw);
        pos.y += off[1];
        pos.z += off[0] * sinf(yaw) - off[2] * cosf(yaw);
        {   /* Phase 8b: the template places each actor's BODY (as PCSX2 plays it: the placement rides in bone 0 and the
               body follows it); the native hold clips still carry the donor pair's own hip travel (measured: the
               holder's body 8 units behind its root, the held one's on it), which put Goku 10 units behind Raditz
               with his palms 7 units from Raditz's shoulders. The pelvis' horizontal distance from the root (last
               frame's pose; constant through the hold) is taken off, so both bodies stand at root + template. */
            Vec4 pel = bone_pos(r->actor, 3), was = p->pos;
            if (hold_exp(6)) { pos.x -= pel.x - was.x; pos.z -= pel.z - was.z; }
        }
    }
    if (a->seg[k].flags & TAG_SEG_FLIP) yaw += PI;
    measure_pose(ri);
    weapon_update(ri, 0);
    if (ri != TAG_ROLE_VICTIM) yaw = beam_facing(ri, yaw, &pitch, &pos);
    {   /* the contact shift in force; on the first picture of a hit tick, measured on the drawn bodies */
        f32 sx, sy, sz;
        snap_at(r, &sx, &sy, &sz);
        pos.x += sx; pos.y += sy; pos.z += sz;
        if (pendingContact[ri]) {
            contact_snap(ri, pendingContact[ri], &pos, yaw, pitch, roll, (a->seg[k].flags & TAG_SEG_LOCK_ROOT) != 0);
            pendingContact[ri] = 0;
        }
    }
    if (isFusion && obj) {
        Vec4 lean;
        BobjPart *n0;
        obj->xf.pos = pos; obj->xf.pos.w = 1.0f;
        obj->xf.rot.x = 0.0f; obj->xf.rot.y = wrap_angle(yaw); obj->xf.rot.z = 0.0f; obj->xf.rot.w = 0.0f;
        obj->xf.scale = 1.0f;
        lean.x = wrap_angle(pitch); lean.y = 0.0f; lean.z = wrap_angle(-roll); lean.w = 0.0f;
        Quat_FromEuler(&obj->look.node2, &lean);
        if (!(a->seg[k].flags & TAG_SEG_LOCK_ROOT) && (n0 = BtlObj_GetNode(obj, 0))) {
            f32 oy = wrap_angle(yaw) + PI, ca = cosf(oy), sa = sinf(oy);
            obj->xf.pos.x -= n0->pos.x * ca + n0->pos.z * sa;
            obj->xf.pos.y -= n0->pos.y;
            obj->xf.pos.z -= -n0->pos.x * sa + n0->pos.z * ca;
        }
        BtlObjXf_Update(obj);
        BtlObjPose_CalcMatrices(obj);
        apply_limbs(ri);
        BtlObj_UpdateChains(obj);
        BtlObjPose_CalcMatrices(obj);
    }
    apply_face(ri, face_rule(ri, k));
    if (Port_TagAttackTest() && sc.wall % 3 == 0) {
        Vec4 q = bone_pos(r->actor, 17), w = p->pos;
        f32 dx = q.x - w.x, dy = q.y - w.y, dz = q.z - w.z;
        Port_TagAttackTrace(800 + ri, (s32)sqrtf(dx * dx + dy * dy + dz * dz), k, (s32)(obj->anim.frame * 10), r->anim);
    }
    if (r->hold && Port_TagAttackTest() && sc.tick % 30 == 0)   /* (fixture: the root finally set) */
        Port_TagAttackTrace(6923 + ri, sc.tick, (s32)(pos.x * 100.0f), (s32)(pos.y * 100.0f), (s32)(pos.z * 100.0f));
    p->pos = pos;
    /* Pitch and roll go through the body lean (the object's own euler x/z do not tilt the model). The lean turns
       the model in its own frame, which faces the other way from the actor's (the object adds 180 degrees of
       yaw): the plan's pitch (+ forward) and roll (+ to the right) go in negated. */
    p->rot.x = 0; p->rot.y = wrap_angle(yaw); p->rot.z = 0;
    r->wantYaw = p->rot.y;
    p->unkA0 = wrap_angle(-pitch); p->unkA4 = wrap_angle(-roll);
    p->speed = p->fallSpeed = 0;
    memset(&p->unk20, 0, sizeof(Vec4)); memset(&p->unk50, 0, sizeof(Vec4));
    memset(&p->unk60, 0, sizeof(Vec4)); memset(&p->unk70, 0, sizeof(Vec4));
    r->groundLift = 0;
    if (ri != TAG_ROLE_VICTIM && !isFusion && !r->hidden && !r->hold && !r->nelson) ground_guard(ri);
    if (r->snapFrame == frameNo && r->groundLift > 0.05f && r->snapDown > 0.05f)
        ground_to_victim(ri, r->groundLift < r->snapDown ? r->groundLift : r->snapDown);
    if (pendingHit[ri]) {
        const TagPlanCue *hc = pendingHit[ri];
        s32 on = hc->role2 >= 0 ? sc.role[(s32)hc->role2].actor : sc.victim;
        pendingHit[ri] = 0;
        if (!isFusion && obj) { BtlChar_PoseToObj(c, 1); BtlObjAnim_SamplePose(obj); BtlObjPose_CalcMatrices(obj); }
        spark(r->actor, r->clip.hits > 0 ? limb_of(r->hitMask) : hc->bone, hc, on);
        BtlCharSnd_PlayCommon(BtlChar_Get(on), 73);
    }
}
/* ---- the dash: the game's own rush attack start --------------------------------------------------------------
   As PCSX2 starts a tag attack (tag_rush_approach.py, tag_rush_launch.py): the starter plays the game's own Ultimate
   Blast start (action 0x105: his own pose 0x16B, the technique start sound 0x2B, the command icon, the battle held
   around the pose), then the game's own homing rush dash (action 0x11D, technique slot 4: start-up, dash sound,
   steering, trail) with Android 17's rush move lent for the dash (TagClips_RushBorrow: his slot-4 technique table
   with no ki cost or damage and catch reaction 0x22, his rush camera and his 11 rush clips, retargeted). The rush's
   catch of the victim (BtlColl_StartThrow) is the contact: that native catch is refused and the scene starts. Any
   other end (the rush ran out, caught another fighter, the starter was hit) is a miss; the starter is put back to
   his stance as the game's own cancel does, before the lent move is returned. One entry, TagAttack_RushStart
   (actor, victim), then TagAttack_RushState() each update, and TagAttack_RushEnd() once. */
#define RUSH_START 0x105
#define RUSH_DASH 0x11D
static struct { s32 actor, victim, pending, contact, idling, toIdle; } rush = {-1, -1, 0, 0, 0, 0};
static void reset_network_rush(void) {
    memset(&rush, 0, sizeof(rush));
    rush.actor = rush.victim = releaseOwn = -1;
}
/* The rollback image includes all the scene/clip state. Compare gameplay across peers without hashing
   resource pointers, local cameras, sounds or HUD choices, which may differ on every machine. */
unsigned long long TagAttack_Digest(unsigned long long h) {
    s32 i;
#define MIX(v) (h = (h ^ (u32)(v)) * 1099511628211ull)
    MIX(frameNo); MIX(rng); MIX(sc.phase); MIX(sc.handbackMask);
    if (sc.phase != PH_NONE) {
        MIX(sc.initiator); MIX(sc.acceptor); MIX(sc.victim); MIX(sc.second); MIX(sc.age);
        MIX(sc.plan); MIX(sc.step); MIX(sc.wall); MIX(sc.tick); MIX(sc.hold); MIX(sc.cue);
        MIX(sc.budget); MIX(sc.paid); MIX(sc.sacPaid); MIX(sc.fusionActive); MIX(sc.fusionWait);
        for (i = 0; i < TAG_ROLES; ++i) MIX(sc.role[i].actor);
    }
    MIX(rush.actor); MIX(rush.victim); MIX(rush.pending); MIX(rush.contact); MIX(rush.idling); MIX(rush.toIdle);
    MIX(releaseOwn);
    for (i = 0; i < TagTeam_Count(); ++i) {
        MIX(down[i].ticks);
        if (down[i].ticks) {
            MIX(down[i].pending); MIX(down[i].member); MIX(down[i].chara); MIX(down[i].hp);
        }
    }
    for (i = 0; i < TagTeam_Count(); ++i) {
        MIX(meter[i]); MIX(chordHeld[i]); MIX(chordRetry[i]); MIX(chordDir[i]); MIX(buffered[i]); MIX(bufferedDir[i]);
    }
#undef MIX
    return h;
}
static s32 rush_running(BtlMgrChr *c) { return c->action == RUSH_START || c->action == RUSH_DASH; }
s32 TagAttack_RushActor(void) { return rush.actor; }   /* (the HUD: no technique name of the starter's own) */
s32 TagAttack_RushStart(s32 actor, s32 victim) {
    BobjObj *obj;
    if (rush.actor >= 0 || actor < 0 || victim < 0) return 0;
    obj = BtlChar_GetObj(BtlChar_Get(actor));
    if (!obj || !TagClips_RushBorrow(obj, chara_of(actor))) return 0;
    rush.actor = actor; rush.victim = victim; rush.pending = 1; rush.contact = 0; rush.toIdle = 0;
    return 1;
}
/* From the action dispatcher (btl_char_action.c), after the running action's decide phase: the queued start, or
   the stance that ends a cancelled rush. -1: nothing. */
s32 TagAttack_RushPendingAction(s32 actor) {
    BtlMgrChr *c;
    if (actor < 0) return -1;
    if (rush.toIdle && actor == rush.toIdle - 1) { rush.toIdle = 0; BtlAct_ClearQueue(BtlChar_Get(actor)); return 0xB; }
    if (!rush.pending || actor != rush.actor) return -1;
    c = BtlChar_Get(actor);
    rush.pending = 0;
    BtlAct_SetQueue(c, 0, RUSH_START);
    BtlAct_SetQueue(c, 1, RUSH_DASH);
    return RUSH_START;
}
/* From BtlColl_StartThrow: the lent rush caught somebody. 1: that catch is not made (the scene takes over). */
s32 TagAttack_RushContact(void *atk, void *def, s32 slot) {
    if (rush.actor < 0 || slot != 4 || atk != (void *)BtlChar_Get(rush.actor) || BtlChar_Get(rush.actor)->action != RUSH_DASH)
        return 0;
    if (!rush.contact) rush.contact = def == (void *)BtlChar_Get(rush.victim) ? 1 : 2;
    return 1;
}
/* 1: the rush caught the victim; 0: still running; -1: over without it (or no rush). */
s32 TagAttack_RushState(void) {
    if (rush.actor < 0) return -1;
    if (rush.contact) return rush.contact == 1 ? 1 : -1;
    if (rush.pending) return 0;
    return rush_running(BtlChar_Get(rush.actor)) ? 0 : -1;
}
/* Ends the rush and returns the lent move. A starter still in the rush is put in his stance first (the action's
   own leave with the lent move in place, the dash trail, aura mode and model colour of the rush ended: PCSX2's
   cancel), at once: his dispatch runs here (1 is returned then). */
s32 TagAttack_RushEnd(void) {
    BtlMgrChr *c;
    s32 ran = 0;
    if (rush.actor < 0) return 0;
    c = BtlChar_Get(rush.actor);
    rush.pending = 0;
    if (rush_running(c)) {
        extern void BtlAct_Update(BtlMgrChr *);
        extern s32 EftGlow_Request(s32, s32), EftAura_Command(s32, s32);
        extern void BtlObj_SetColorMode(void *, s32, s32);
        s32 objId = BattleSide_GetObjId(rush.actor);
        BtlAct_ClearQueue(c);
        rush.toIdle = rush.actor + 1;
        rush.idling = 1; BtlAct_Update(c); rush.idling = 0; ran = 1;
        if (objId >= 0) { EftGlow_Request(objId, 2); EftAura_Command(objId, 5); }
        if (BtlChar_GetObj(c)) BtlObj_SetColorMode(BtlChar_GetObj(c), 6, 0);
    }
    TagClips_RushRestore();
    trace(EV_CUE, 9300, rush.contact, c->action);
    rush.actor = rush.victim = -1;
    rush.contact = 0;
    return ran;
}
/* The starter during the dash: the game's own rush runs, and its catch of the victim starts the scene. A rush that
   misses is a missed tag attack, as PCSX2 counts it (tag_rush_approach.py TICK): the rush ran out without the victim
   or caught another fighter, the starter was hit, a participant went down, 8 s passed or the fight is over. Nothing is
   refunded: the starter's meter is spent (with Keep Meter on a Miss it was never taken, begin_dash); the partner pays
   only on contact. No line is shown and no wait follows (PCSX2 has neither). A rush that ran out leaves the starter in
   its own recovery. 1: the scene holds him this update (or his action ran here). */
static s32 missReason;   /* the last miss (fixture): 1 8 s, 2 hit / down / fight over, 4 ran out, 5 another fighter,
                            6 the battle stopped the dash, 9 no rush start */
static s32 dash(s32 actor) {
    BtlMgrChr *c = BtlChar_Get(actor);
    BtlMovePose *p;
    Vec4 v;
    f32 dx, dy, dz, d, keep;
    s32 st;
    if (sc.ranFrame != frameNo) {
        sc.ranFrame = frameNo;
        sc.age++;
        if (BtlMember_GetActiveGauge(c)->health < sc.startHp || !alive(sc.victim) || !alive(sc.acceptor) ||
            sc.age > DASH_TICKS || !BtlSeq_IsFighting() || rush.actor != actor) {
            s32 ran;
            missReason = sc.age > DASH_TICKS ? 1 : 2;
            trace(EV_MISS, missReason, sc.initiator, sc.victim);
            ran = TagAttack_RushEnd();
            finish(0, 2);
            return ran;
        }
    }
    st = TagAttack_RushState();
    if (Port_TagAttackTest() && sc.age % 6 == 0) {   /* (fixture: the run, every 6 updates) */
        BtlMovePose *q = pose_of(actor), *w = pose_of(sc.victim);
        BtlMgrChr *vc = BtlChar_Get(sc.victim);
        f32 ex = w->pos.x - q->pos.x, ey = w->pos.y - q->pos.y, ez = w->pos.z - q->pos.z;
        Port_TagAttackTrace(6970, sc.age, (s32)(sqrtf(ex * ex + ey * ey + ez * ez) * 10.0f), (s32)(ey * 10.0f), c->action);
        /* the victim's action; the contact and the game's rush check (BtlHit_CheckRush): bodies touching (1 << 16),
           the victim's no-rush flag 0x42 (1 << 4), the rush's miss flag 0x63 (1 << 20); the victim's animation flags
           (0x800: no rush catches it, as its knock-back animations) */
        Port_TagAttackTrace(6971, sc.age, vc->action, rush.contact | BtlChar_TestFlag(vc, 0x42) << 4 |
                            TagTeam_BodiesTouch(actor, sc.victim) << 16 | BtlChar_TestFlag(c, 0x63) << 20,
                            (s32)(BtlAnim_GetFlags(BtlAnim_GetId(vc)) & 0xFFFF));
    }
    if (st == 0) return 0;   /* the game's own rush runs */
    if (st < 0) {
        s32 ran;
        missReason = rush.contact == 2 ? 5 : 4;
        trace(EV_MISS, missReason, sc.initiator, sc.victim);
        if (missReason == 4) releaseOwn = actor;
        ran = TagAttack_RushEnd();
        finish(0, 2);
        return ran;
    }
    TagAttack_RushEnd();
    clear_actor_fx(actor);
    p = pose_of(actor);
    v = pose_of(sc.victim)->pos;
    dx = v.x - p->pos.x; dy = v.y - p->pos.y; dz = v.z - p->pos.z; d = sqrtf(dx * dx + dy * dy + dz * dz);
    keep = d > 0.01f ? CONTACT / d : 0;
    p->pos.x = v.x - dx * keep; p->pos.y = v.y - dy * keep; p->pos.z = v.z - dz * keep;
    p->rot.y = atan2f(dx, dz);
    trace(EV_DASH, sc.age, (s32)d, 1);
    start_play();
    if (sc.phase == PH_PLAY) {
        s32 ri;
        sc.ranFrame = 0;
        scene_step();
        for (ri = 0; ri < TAG_ROLES && sc.phase == PH_PLAY; ri++) if (sc.role[ri].actor == actor) pose_role(ri);
    }
    return 1;
}
s32 TagAttack_ActorHook(void *chr, s32 actor) {
    s32 ri;
    (void)chr;
    if ((u32)actor < (u32)CAP && (sc.handbackMask & (1u << actor))) return 1;
    if (rush.idling || sc.phase < PH_DASH || !TagAttack_Participant(actor)) return 0;
    if (sc.phase == PH_DASH) {
        step_fusion_preload();
        if (actor == sc.initiator) return dash(actor);
        else {
            BtlMovePose *p = pose_of(actor);
            p->speed = p->fallSpeed = 0;
            memset(&p->unk70, 0, sizeof(Vec4));
        }
        return 1;
    }
    scene_step();
    if (sc.phase != PH_PLAY) return 1;
    for (ri = 0; ri < TAG_ROLES; ri++) if (sc.role[ri].actor == actor) pose_role(ri);
    return 1;
}

/* ---- the update: meters, offers, CPU decisions ---------------------------------------------------------- */

static void begin_dash(void) {
    s32 lead, other, plan;
    sc.phase = PH_DASH;
    plan = choose_plan(sc.initiator, sc.acceptor, &lead, &other);
    ensure_fusion_preload(plan);
    {   /* The stage darkens from the dash to the hand-back, as for any special (the game's dark wash, StgTint slot
           0; it checks Mod Settings > Cinematics > Darken the Scene During Specials itself). Not through the fighters'
           request bit 0x12: set from here it was seen as a release every frame (trace 6988: the wash never stayed
           on) and the wash went off at once. PCSX2 darkens the same span. */
        extern void StgTint_Start(u32, s32, f32);
        StgTint_Start(0, 0, 0.2f);
    }
    sc.age = 0;
    sc.ranFrame = 0;
    sc.startHp = BtlMember_GetActiveGauge(BtlChar_Get(sc.initiator))->health;
    /* The starter pays when the dash begins; with Keep Meter on a Miss the cost waits for the contact (PCSX2
       tag_rush_approach BEGIN: the deferred cost), so a miss leaves it untouched. */
    if (!option(TAG_OPT_TAG_ATTACK_KEEP)) meter[sc.initiator] = 0;
    missReason = 0;
    sc.role[TAG_ROLE_LEAD].actor = sc.initiator;
    sc.role[TAG_ROLE_PARTNER].actor = sc.acceptor;
    sc.role[TAG_ROLE_VICTIM].actor = sc.victim;
    {   /* a line the cast started before the dash (a technique call the tag attack has just replaced) ends here */
        s32 ri;
        for (ri = 0; ri < TAG_ROLES; ri++)
            if (sc.role[ri].actor >= 0 && !Voice_IsStopped(sc.role[ri].actor)) Voice_Stop(sc.role[ri].actor);
    }
    clear_actor_fx(sc.initiator);
    clear_actor_fx(sc.acceptor);
    {   /* the game's own rush start; refused (no lent rush move), there is no attempt and nobody pays (PCSX2: BEGIN
           refused) */
        s32 ok = TagAttack_RushStart(sc.initiator, sc.victim);
        trace(EV_CUE, 9301, ok, sc.initiator);
        if (!ok) { missReason = 9; trace(EV_MISS, 9, sc.initiator, sc.victim); refund(sc.initiator); finish(0, 4); return; }
    }
    trace(EV_ACCEPT, sc.initiator, sc.acceptor, sc.victim);
}
static void offer_dir(s32 initiator, s32 second) {
    sc.second = second;
    sc.phase = PH_OFFER;
    sc.initiator = initiator;
    sc.victim = TagTeam_Target(initiator);
    sc.acceptor = -1;
    sc.age = 0;
    trace(EV_OFFER, initiator, sc.victim, TagTeam_InputPlayer(initiator) | (second ? 0x100 : 0));
}
static void offer(s32 initiator) { offer_dir(initiator, 0); }
static void update_offer(void) {
    s32 i;
    sc.age++;
    if (sc.age > OFFER_TICKS || !eligible(sc.initiator) || !victim_ok(sc.initiator, sc.victim)) {
        trace(EV_MISS, 3, sc.initiator, sc.victim);
        sc.phase = PH_NONE;
        return;
    }
    for (i = 0; i < TagTeam_Count(); i++) {
        s32 human = TagTeam_InputPlayer(i) >= 0;
        if (!can_accept(i, sc.initiator, sc.victim)) continue;
        /* The starter still needs a moment it can dash from (a human partner's press stays buffered). */
        if (!rush_window(sc.initiator)) return;
        if (human) {   /* a human partner joins with Left or Right; the caller's choice stands */
            if (!buffered[i] || TagTeam_Target(i) != sc.victim) continue;
            buffered[i] = 0;
        } else {
            if (sc.age < 6) continue;
            if (TagTeam_Target(i) != sc.victim) TagTeam_SetCpuTarget(i, sc.victim);
        }
        sc.acceptor = i;
        begin_dash();
        return;
    }
}
static void cpu_decide(void) {
    s32 i, j;
    if ((frameNo % 20) != 0) return;
    if (!TagOption_CpuCalls(option(TAG_OPT_TAG_ATTACK_CPU))) return;   /* CPU Tag Attacks: Answer players only / Off */
    for (i = 0; i < TagTeam_Count(); i++) {
        if (TagTeam_InputPlayer(i) >= 0 || !can_start(i)) continue;
        for (j = 0; j < TagTeam_Count(); j++) if (can_accept(j, i, TagTeam_Target(i))) break;
        if (j >= TagTeam_Count() || rand_n(3)) continue;
        if (distance(i, TagTeam_Target(i)) > 800.0f) continue;
        offer_dir(i, second_input() ? rand_n(2) : 0);   /* a CPU caller picks Left or Right at random */
        return;
    }
}
/* Every update the battle is paused (nothing of a scene moves; the fixture's pause case resumes it). */
void TagAttack_PausedTick(void) {
    extern void TagAttack_TestPaused(void);
    if (Port_TagAttackTest()) TagAttack_TestPaused();
}
void TagAttack_Update(void) {
    s32 i, n;
    if (!TagTeam_Active() || (Battle_GetWork()->flags & (BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING))) return;
    sc.handbackMask = 0;
    frameNo++;
    if (Port_TagAttackTest()) TagAttack_TestTick(frameNo);
    /* the fixture makes the offers, except in its human-input and CPU cases */
    if (Port_TagAttackTest() && Port_TagAttackTest() != 4 && Port_TagAttackTest() != 5 && sc.phase == PH_NONE) return;
    if (!available() || !BtlSeq_IsFighting()) {
        if (sc.phase == PH_DASH) { missReason = 6; trace(EV_MISS, 6, sc.initiator, sc.victim); finish(0, 3); }
        else if (sc.phase >= PH_PLAY) { refund(sc.initiator); refund(sc.acceptor); finish(0, 3); }
        sc.phase = PH_NONE;
        return;
    }
    if (sc.phase >= PH_DASH) {
        /* keep the stage's dark wash on through the scene: the effects of the scene (charge flares, the native
           special request edges) release it on their own (measured: never on a tick after the dash); asking again
           while it is already going down is ignored by StgTint_Start, a release is turned back */
        extern void StgTint_Start(u32, s32, f32);
        StgTint_Start(0, 0, 0.2f);
    }
    if (Port_TagAttackTest() && sc.phase >= PH_DASH && frameNo % 30 == 0) {   /* (fixture: the stage's dark wash) */
        extern s32 gStgTintColor0[4];
        extern s32 BtlChar_TestFxBit(void *, s32);
        Port_TagAttackTrace(6989, sc.tick, gStgTintColor0[3], BtlChar_TestFxBit(BtlChar_Get(sc.initiator), 0x12), Port_TagOption(TAG_OPT_SPECIAL_DARKEN));
        (void)BtlChar_TestFxBit;
        {
            extern u8 *BtlStage_GetList80(void);
            extern s32 StgTint_IsOn(s32);
            u8 *l = BtlStage_GetList80();
            Port_TagAttackTrace(6988, StgTint_IsOn(0), l ? l[3] : -1, l ? l[7] : -1, l ? (l[4] << 16 | l[5] << 8 | l[6]) : -1);
        }
    }
    n = full_ticks();
    for (i = 0; i < TagTeam_Count() && i < CAP; i++) {
        extern s32 TagOnline_MenuPad(s32);
        s32 menu = TagOnline_MenuPad(TagTeam_InputPlayer(i));
        s32 held = menu ? 0 : chord(i);
        if (menu) buffered[i] = 0;
        if (held && !chordHeld[i]) { buffered[i] = BUFFER_TICKS; bufferedDir[i] = held; chordRetry[i] = 1; }
        else if (buffered[i] > 0 && !BtlChar_IsFrozen(BtlChar_Get(i))) buffered[i]--;
        if (!held) chordRetry[i] = 0;
        chordHeld[i] = held != 0;
        if (held) chordDir[i] = held;
        if (refuseTicks[i] > 0) refuseTicks[i]--;
        if (TagAttack_Participant(i)) continue;
        if (TagSession_Mode() == TAG_MODE_TRAINING && option(TAG_OPT_TAG_ATTACK_TRAINING)) meter[i] = n;
        else if (eligible(i) && team_has_partner(i) && meter[i] < n) meter[i]++;
        if (meter[i] > n) meter[i] = n;
    }
    if (sc.phase == PH_OFFER) {
        memset(chordRetry, 0, sizeof(chordRetry));
        update_offer();
    } else if (sc.phase == PH_NONE) {
        for (i = 0; i < TagTeam_Count(); i++) {
            s32 tryChord = buffered[i] || (chordRetry[i] && chordHeld[i]);
            s32 dir = buffered[i] ? bufferedDir[i] : chordDir[i];
            if (!tryChord || TagTeam_InputPlayer(i) < 0) continue;
            if (can_start(i)) {
                buffered[i] = 0;
                chordRetry[i] = 0;
                offer_dir(i, dir == 2);
                break;
            }
            /* the call would go out but for the cost: say who cannot pay (2 s) */
            if (buffered[i] && cost_kind() && eligible(i) && meter_full(i) && rush_window(i) && victim_ok(i, TagTeam_Target(i))) {
                s32 j, mate = -1;
                buffered[i] = 0;
                chordRetry[i] = 0;
                if (can_pay(i))
                    for (j = 0; j < TagTeam_Count(); j++)
                        if (j != i && !TagTeam_IsEnemy(i, j) && eligible(j) && meter_full(j)) { mate = j; break; }
                refuseTicks[i] = 2 * HZ; refuseWho[i] = can_pay(i) ? mate : -1;
                trace(EV_REFUSE, i, refuseWho[i], 1);
            }
        }
        if (sc.phase == PH_NONE) cpu_decide();
        if (sc.phase == PH_OFFER) {
            memset(chordRetry, 0, sizeof(chordRetry));
            update_offer();
        }
    } else {
        memset(chordRetry, 0, sizeof(chordRetry));
    }
}

/* ---- contacts, pauses, cameras, HUD -------------------------------------------------------------------- */

s32 TagAttack_Blocks(s32 attacker, s32 victim) {
    if (sc.phase == PH_DASH && rush.actor >= 0 && attacker == rush.actor && victim == rush.victim) return 0;
    return sc.phase >= PH_DASH && (TagAttack_Participant(attacker) || TagAttack_Participant(victim));
}
s32 TagAttack_Pauses(s32 actor) {
    return sc.phase == PH_PLAY && option(TAG_OPT_SHARED_TAG_ATTACK) && !TagAttack_Participant(actor);
}
static f32 shake_noise(s32 k) {
    static const s8 table[16] = {7, -3, 5, -8, 2, 6, -5, -1, 8, -6, 3, -2, -7, 4, 1, -4};
    return table[k & 15] / 8.0f;
}
static f32 sceneFov = 40.0f;   /* the scene camera's lens this frame, degrees */
static s32 scene_camera(Vec4 *eye, Vec4 *look, f32 *roll) {
    const TagPlan *p = &tagPlans[sc.plan];
    const TagPlanCam *a, *b;
    f32 u, t = sc.tick < 0 ? 0.0f : (f32)sc.tick, amp = 0;
    Vec4 e2, l2;
    s32 i;
    if (sc.phase != PH_PLAY) return 0;
    u = TagPlan_CameraAt(p, t, &a, &b);
    if (!a) return 0;
    plan_point(&a->look, look); plan_point_ref(&a->eye, eye, look);
    *roll = a->roll;
    sceneFov = a->fov > 1.0f ? a->fov : 40.0f;
    if (u > 0) {
        plan_point(&b->look, &l2); plan_point_ref(&b->eye, &e2, &l2);
        eye->x += (e2.x - eye->x) * u; eye->y += (e2.y - eye->y) * u; eye->z += (e2.z - eye->z) * u;
        look->x += (l2.x - look->x) * u; look->y += (l2.y - look->y) * u; look->z += (l2.z - look->z) * u;
        *roll += (b->roll - a->roll) * u;
        if (b->fov > 1.0f) sceneFov += (b->fov - sceneFov) * u;
    }
    for (i = 0; i < 4; i++) if (sc.wall >= sc.shakeAt[i] && sc.wall < sc.shakeAt[i] + sc.shakeLen[i])
        amp += sc.shakeAmp[i] * (1.0f - (f32)(sc.wall - sc.shakeAt[i]) / sc.shakeLen[i]);
    if (amp > 0) {
        f32 x = shake_noise(sc.wall) * amp, y = shake_noise(sc.wall + 5) * amp, z = shake_noise(sc.wall + 11) * amp;
        eye->x += x; eye->y += y; eye->z += z;
        look->x += x * 0.6f; look->y += y * 0.6f; look->z += z * 0.6f;
    }
    {   /* fov: the eye moves along its line to the look point so the subject keeps the plan's size (fov 40 =
           the native lens = no change), never closer than 5 units */
        extern f32 tanf(f32);
        f32 k = sceneFov > 5.0f && sceneFov < 120.0f ? tanf(sceneFov * 0.5f * DEG) / tanf(20.0f * DEG) : 1.0f;
        f32 dx = eye->x - look->x, dy = eye->y - look->y, dz = eye->z - look->z, d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (k < 0.3f) k = 0.3f;
        if (k > 2.5f) k = 2.5f;
        if (d * k < 5.0f && d > 0.01f) k = 5.0f / d;
        eye->x = look->x + dx * k; eye->y = look->y + dy * k; eye->z = look->z + dz * k;
    }
    *roll *= DEG;
    return 1;
}
/* The native lens on every view (a zoomed projection draws the sky out of step: a light rectangle); the plan's fov\n   is played as a dolly toward the look point instead (scene_camera). */
static void lens(BtlCamView *v, f32 fov) {
    extern void View_BuildProjection(View *);
    f32 zoom = 1.0f;
    (void)fov;
    if (v->view.unk258 != zoom) { v->view.unk258 = zoom; View_BuildProjection(&v->view); }
}
static void apply_camera(BtlCamView *v, Vec4 *eye, Vec4 *look, f32 roll) {
    extern s32 BtlCam_TraceStage(Vec4 *, Vec4 *, Vec4 *, f32 *, s32 *);
    Vec4 want = *eye;
    f32 x, y, z;
    /* Never inside the terrain: the eye moves toward what it looks at until the stage is out of the way. */
    BtlCam_TraceStage(eye, &want, look, 0, 0);
    x = look->x - eye->x; y = look->y - eye->y; z = look->z - eye->z;
    v->pos = *eye; v->pos.w = 1;
    v->rot.x = -atan2f(y, sqrtf(x * x + z * z)); v->rot.y = atan2f(x, z); v->rot.z = roll; v->rot.w = 0;
    lens(v, sceneFov);
}
/* Fixture (hand-back view check): for HANDBACK_VIEWS views after a hand-back, the battle camera's eye against every
   fighter's body (capsules, snap_body_gap) in front of it, and the sight line from the eye to the viewed fighter's
   chest against every other fighter's body. Trace 6994 per view: (view number * 100 + viewed actor, nearest body's
   actor * 1000 + its gap * 10 clamped, the sight line's smallest gap * 100). */
static void handback_probe(s32 viewActor, const BtlCamView *v) {
    Vec4 eye = v->pos, chest, at, pt;
    f32 sy = sinf(v->rot.y), cy = cosf(v->rot.y), best = 1e9f, sight = 1e9f;
    s32 i, s, near = -1, vObj = BattleSide_GetObjId(viewActor);
    if (vObj < 0) return;
    BtlCharApi_GetNodePos(vObj, 17, &chest);
    for (i = 0; i < TagTeam_Count(); i++) {
        s32 obj = BattleSide_GetObjId(i);
        f32 h, g;
        if (obj < 0 || !TagTeam_IsAlive(i) || BtlChar_TestFlag(BtlChar_Get(i), 0xB)) continue;
        h = BtlCharApi_GetHeight(obj);
        g = snap_body_gap(obj, h, &eye, &at);
        if ((at.x - eye.x) * sy + (at.z - eye.z) * cy > -1.0f && g < best) { best = g; near = i; }
        if (i == viewActor) continue;
        for (s = 0; s < 8; s++) {   /* the sight line, up to just before the chest */
            f32 u = s / 8.0f;
            pt.x = eye.x + (chest.x - eye.x) * u; pt.y = eye.y + (chest.y - eye.y) * u; pt.z = eye.z + (chest.z - eye.z) * u;
            g = snap_body_gap(obj, h, &pt, &at);
            if (g < sight) sight = g;
        }
    }
    if (best < handbackEye) handbackEye = best;
    if (sight < handbackSight) handbackSight = sight;
    Port_TagAttackTrace(6994, sc.plan, handbackViews * 100 + viewActor,
                        near * 1000 + (s32)clamp_f(best * 10.0f, -999.0f, 999.0f), (s32)clamp_f(sight * 100.0f, -99999.0f, 99999.0f));
    if (handbackViews % 15 == 0) {   /* the eye from the viewed fighter's root */
        BtlMovePose *q = pose_of(viewActor);
        Port_TagAttackTrace(6996, handbackViews * 100 + viewActor, (s32)((eye.x - q->pos.x) * 100.0f),
                            (s32)((eye.y - q->pos.y) * 100.0f), (s32)((eye.z - q->pos.z) * 100.0f));
    }
    handbackViews++;
    handbackLeft--;
}
s32 TagAttack_TestHandback(s32 what) {
    return what == 0 ? (s32)clamp_f(handbackEye * 100.0f, -99999.0f, 99999.0f) :
           what == 1 ? (s32)clamp_f(handbackSight * 100.0f, -99999.0f, 99999.0f) : handbackViews;
}
s32 TagAttack_ApplyView(s32 viewActor, void *view) {
    Vec4 eye, look;
    f32 roll;
    if (!TagAttack_Participant(viewActor) || !scene_camera(&eye, &look, &roll)) {
        lens((BtlCamView *)view, 40.0f);   /* the native lens back after a scene */
        if (handbackLeft > 0 && Port_TagAttackTest() && sc.phase == PH_NONE) handback_probe(viewActor, (BtlCamView *)view);
        return 0;
    }
    cameraFrames++;
    if ((u32)viewActor < (u32)CAP) viewFrames[viewActor]++;
    apply_camera((BtlCamView *)view, &eye, &look, roll);
    BtlCam_BuildView((BtlCamView *)view, 1);
    return 1;
}
s32 TagAttack_SharedCamera(void) {
    Vec4 eye, look;
    f32 roll;
    BtlCamView *v;
    s32 shared;
    if (sc.phase != PH_PLAY) return 0;
    shared = option(TAG_OPT_SHARED_TAG_ATTACK) ||
             (!TagNet_Active() && TagTeam_VisibleViews() == 1 && TagAttack_Participant(TagTeam_ViewActor(0)));
    if (!shared || !scene_camera(&eye, &look, &roll)) return 0;
    cameraFrames++;
    sharedFrames++;
    BtlCam_SelectView(0); BtlCam_SetLayout(0, 0);
    v = BtlCam_GetNativeView(0);
    apply_camera(v, &eye, &look, roll);
    BtlCam_BuildView(v, 1);
    return 1;
}
u32 TagAttack_Flash(s32 viewActor) {
    f32 a;
    if (probe_bit(32)) return 0;
    if (sc.phase != PH_PLAY || sc.flashLen <= 0 || sc.wall < sc.flashAt || sc.wall >= sc.flashAt + sc.flashLen) return 0;
    if (viewActor >= 0 && !TagAttack_Participant(viewActor) && !option(TAG_OPT_SHARED_TAG_ATTACK)) return 0;
    a = sc.flashPeak * (1.0f - (f32)(sc.wall - sc.flashAt) / sc.flashLen);
    if (a > 0.95f) a = 0.95f;
    /* (a long flash goes as near white as a short one, as on PCSX2: held to 0.45 it lay over the scene as a grey
       veil where PCSX2 whites out) */
    return (u32)sc.flashRgb[0] | (u32)sc.flashRgb[1] << 8 | (u32)sc.flashRgb[2] << 16 | (u32)(a * 255.0f) << 24;
}

/* ---- test hooks ---------------------------------------------------------------------------------------- */

/* For the fixture: fill meters, start an offer, read the state. */
void TagAttack_TestFill(s32 actor) { if ((u32)actor < (u32)CAP) meter[actor] = full_ticks(); }
void TagAttack_TestDrain(s32 actor) { if ((u32)actor < (u32)CAP) meter[actor] = 0; }
s32 TagAttack_TestMissReason(void) { return missReason; }
s32 TagAttack_TestOffer(s32 actor) { if (sc.phase != PH_NONE) return 0; offer(actor); return 1; }
void TagAttack_TestBuffer(s32 actor, s32 dir) { if ((u32)actor < (u32)CAP) { buffered[actor] = BUFFER_TICKS; bufferedDir[actor] = dir; } }
s32 TagAttack_TestRefused(s32 actor) { return (u32)actor < (u32)CAP ? refuseTicks[actor] : 0; }
s32 TagAttack_TestSecond(void) { return sc.second; }
s32 TagAttack_TestPhase(void) { return sc.phase; }
s32 TagAttack_TestPlan(void) { return sc.phase == PH_PLAY ? sc.plan : -1; }
s32 TagAttack_TestTick_(void) { return sc.tick; }
s32 TagAttack_TestCameras(void) { return cameraFrames; }
s32 TagAttack_TestClips(s32 failed) { return failed ? clipFails : clipLoads; }
s32 TagAttack_TestViewFrames(s32 actor) { return actor < 0 ? sharedFrames : (u32)actor < (u32)CAP ? viewFrames[actor] : 0; }
s32 TagAttack_TestAcceptor(void) { return sc.acceptor; }
s32 TagAttack_TestInitiator(void) { return sc.initiator; }
s32 TagAttack_TestLooks(void) {
    s32 ri, n = 0;
    for (ri = 0; ri < TAG_ROLES; ri++) n += sc.phase == PH_PLAY && sc.role[ri].lookOn;
    return n;
}
s32 TagAttack_TestPaid(void) { return sc.paid; }
s32 TagAttack_TestSacPaid(void) { return sc.sacPaid; }
s32 TagAttack_TestBudget(void) { return sc.budget; }
s32 TagAttack_TestRole(s32 r) { return (u32)r < TAG_ROLES ? sc.role[r].actor : -1; }
s32 TagAttack_TestBeam(s32 r) { return (u32)r < TAG_ROLES && sc.role[r].beam ? sc.role[r].beamSlot : 0; }
s32 TagAttack_TestHidden(s32 r) { return (u32)r < TAG_ROLES && sc.role[r].hidden; }
s32 TagAttack_TestCanStart(s32 actor) { return can_start(actor); }
s32 TagAttack_TestChoose(s32 initiator, s32 partner) { s32 a, b; return choose_plan(initiator, partner, &a, &b); }
s32 TagAttack_TestChooseDir(s32 initiator, s32 partner, s32 right) { s32 a, b; return choose_plan_dir(initiator, partner, right, &a, &b); }

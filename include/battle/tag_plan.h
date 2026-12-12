#ifndef BATTLE_TAG_PLAN_H
#define BATTLE_TAG_PLAN_H
/* Tag attack plans: the tables port/tools/tag_plan_compile.py makes from the
   plan JSON files (port/data/tag_plans), and the pure evaluation of a plan at
   a time. Nothing here touches a fighter; tag_attack.c plays the result.
   Clock: plan frames at 30 per second from the dash contact. Space: scene
   anchor units, Y down, yaw in degrees (0 faces +Z). Roles: 0 lead (the
   fighter whose dash connected, or the pair's first character), 1 partner,
   2 victim. Clip frames are the game's own animation frames. */
#include "types.h"

enum { TAG_ROLE_LEAD, TAG_ROLE_PARTNER, TAG_ROLE_VICTIM, TAG_ROLES };
enum { TAG_EASE_LINEAR, TAG_EASE_SMOOTH, TAG_EASE_OUT, TAG_EASE_IN };
/* Symbolic clips, resolved per fighter at run time. */
enum { TAG_ANIM_FLIGHT_IDLE=-1, TAG_ANIM_VICTORY=-2, TAG_ANIM_CHARGE=-3, TAG_ANIM_CHARGE_START=-4,
       TAG_ANIM_BEAM_START=-10, TAG_ANIM_BEAM_CHARGE=-11, TAG_ANIM_BEAM_RELEASE=-12, TAG_ANIM_BEAM_FIRE=-13,
       TAG_ANIM_BEAM_END=-14,
       /* the same beam block aimed down (the technique block's aim-down layer: + 14) */
       TAG_ANIM_AIM_START=-20, TAG_ANIM_AIM_CHARGE=-21, TAG_ANIM_AIM_RELEASE=-22, TAG_ANIM_AIM_FIRE=-23 };
enum { TAG_SEG_LOCK_ROOT=1, TAG_SEG_FIT=2, TAG_SEG_FLIP=4, TAG_SEG_POSE=8, TAG_SEG_STANDIN=16, TAG_SEG_HITWIN=32,
       TAG_SEG_STAY_DOWN=64 /* the victim's last segment: handed back lying */ };
/* Where a segment's clip comes from: a bank (the fighter's own, the common clips, or donor bank `bank`,
   retargeted), an uncompressed entry `anim` of donor model `bank`'s package, or a hold clip of the Goku +
   Piccolo special (anim 1100..1104 holder, 1110..1114 held; the authored grip is applied per frame). */
enum { TAG_SRC_BANK, TAG_SRC_MESH, TAG_SRC_HOLD, TAG_SRC_NELSON };
enum { TAG_KEY_CUT=1, TAG_KEY_FLOOR=2,
       TAG_KEY_TERRAIN=4 /* from this key on the root's height is over the real ground under it (blended in from the
                            key before): a grounded ending that stays on uneven terrain and off the staging lift */ };
enum { TAG_CAM_CUT=1, TAG_CAM_CLOSEUP=2 };
enum { TAG_CUE_HIT=1, TAG_CUE_SFX, TAG_CUE_VOICE, TAG_CUE_SHAKE, TAG_CUE_HITSTOP, TAG_CUE_FLASH, TAG_CUE_AURA,
       TAG_CUE_VANISH, TAG_CUE_BEAM, TAG_CUE_BURST, TAG_CUE_CRASH, TAG_CUE_FACE, TAG_CUE_TRAIL, TAG_CUE_SPEEDLINES,
       TAG_CUE_HOLD, TAG_CUE_LOOK, TAG_CUE_SPHERE, TAG_CUE_WEAPON, TAG_CUE_NELSON, TAG_CUE_ATTACH, TAG_CUE_SWAP };
/* A ki charge (a number of its own, apart from the list above): the game's charge effects from t to t1, growing
   from size `strength` to `peak` (1 = their normal size), size `radius` from the burst on (the burst's particles);
   a second row at t1 with flag 1 is the full-charge burst; flags 2 light rays at the burst, 4 the charge sounds,
   8 the fighter's effects in `rgb` until `frames` ticks after the burst; `fire`: the burst's shock wave in percent
   of the game's (0 none). */
enum { TAG_CUE_CHARGE = 40 };
/* Beam muzzle (cue mode): where on the firing fighter the beam and its charge glow start. */
enum { TAG_MUZZLE_AUTO, TAG_MUZZLE_MID, TAG_MUZZLE_RIGHT, TAG_MUZZLE_LEFT, TAG_MUZZLE_TIPS, TAG_MUZZLE_TIPS_LEFT };
/* Faces (face cue id, and the default rules of the player). */
enum { TAG_FACE_NEUTRAL, TAG_FACE_SHOUT, TAG_FACE_STRAIN, TAG_FACE_PAIN, TAG_FACE_DAZED, TAG_FACE_DEFEATED,
       TAG_FACE_SMILE, TAG_FACE_SURPRISED };
enum { TAG_POINT_FIXED, TAG_POINT_TRACKED };

/* A clip frame: kind 0 the value, 1 the clip's last frame, 2 the hit event
   `hit` (0-based) plus the value. */
typedef struct TagPlanFrame { s8 kind, hit; f32 v; } TagPlanFrame;
typedef struct TagPlanLimb { s8 bone, child; f32 dir[3]; } TagPlanLimb;
typedef struct TagPlanSeg {
    s16 anim; u8 flags; s8 blend; s16 bank; s8 source; /* bank -1 own, -2 common, else a donor character */
    s16 t0, duration;
    TagPlanFrame start, end;
    s8 contacts; f32 contact[8];
    s8 srcHits; s16 srcHit[4]; u32 srcMask[4];   /* contacts of clips without hit windows: frame, limb nodes */
    const TagPlanLimb *limb; s16 limbs;          /* per-segment limb aim targets on top of the clip */
} TagPlanSeg;
typedef struct TagPlanKey { s16 t; u8 ease, flags; f32 pos[3]; f32 yaw, pitch, roll; } TagPlanKey;
/* kind 0: the fixed point (x, y, z); 1: the mean of the roles' bone weighted by w (a "mid" list counts a
   repeated role more), plus the offset (x, y, z) in anchor axes. */
typedef struct TagPlanPoint { s8 kind; s8 w[TAG_ROLES]; s8 bone; f32 x, y, z; } TagPlanPoint;
typedef struct TagPlanCam { s16 t; u8 ease, flags; TagPlanPoint eye, look; f32 roll, fov; } TagPlanCam;   /* fov: degrees, 40 = the native lens */
typedef struct TagPlanPathKey { s16 t; TagPlanPoint at; } TagPlanPathKey;
typedef struct TagPlanCue {
    u8 type; s8 role, role2, bone;
    s16 t, t1, frames, charge, fire, stop, travel, id;
    f32 share, strength, peak, radius;  /* share: percent of the attack's damage; beam: charge size */
    u8 rgb[3]; u8 flags;               /* hit 1 heavy; flash 1 silhouette; aura 1 colour; vanish 1 in;
                                          voice 1 shout (the lip track); beam 1 through, 2 colour, 4 a named technique's
                                          pack (core = chara, slot), 8 a lent pack starts on the fire tick
                                          (the charge glow covers the charge); sphere 1 colour, 2 soft
                                          (a glow: never an opaque core); burst 1 small (a pop on the target) */
    u8 core[3]; u8 mode;               /* sphere: its core colour (strength: halo size in radii); beam: muzzle */
    s8 scales; f32 scale[10][2];       /* beam scale keys, sphere radius keys (t, value) */
    TagPlanPoint at;                   /* beam aim, burst point, look target */
    const TagPlanPathKey *path; s16 paths;   /* sphere centre keys (linear between the evaluated points) */
    const u8 *voice;                   /* voice: technique calls (disc 1 BT3 / 2 BT4, character, line; disc 0 ends)
                                          played instead of the line `id` (a character voice line, 0 none) when the
                                          speaker is one of these characters */
} TagPlanCue;
typedef struct TagPlanActor { const TagPlanSeg *seg; s16 segs; const TagPlanKey *key; s16 keys; s16 end; } TagPlanActor;
typedef struct TagPlan {
    const char *name, *title;          /* title: the attack's name shown to players */
    s16 frames, stops;                 /* stops: hitstop frames inserted on top of frames */
    f32 ground, radius;
    s8 bt4, dashed, sacrifice;
    TagPlanActor actor[TAG_ROLES];
    const TagPlanCam *cam; s16 cams;
    const TagPlanCue *cue; s16 cues;
    s16 fusionChara;
} TagPlan;
/* A pair special: characters of the plan's lead and partner roles (-1 ends a list; partner[0] -2: anybody),
   and the plan for each of them dashing in. disc: 1 BT3, 2 BT4, 3 both. swap: a partner character who dashed
   in plays the lead role. option: 1 = only with tag_attack_spirit_bomb on (with the second input setting on:
   the Right attack); 2 = with the second input setting on, the pair's Right attack only (else as any pair). */
typedef struct TagPlanPair {
    const char *name; s8 disc; s16 lead[12], partner[12]; s8 planLead, planPartner, swap, option;
} TagPlanPair;

/* What the player knows of a clip once it is loaded on the fighter. */
typedef struct TagPlanClip { f32 length; s32 hits; f32 hit[8]; } TagPlanClip;

extern const TagPlan tagPlans[];
extern const s8 tagPlanGeneral[4];  /* two_ki, two_melee, mixed_ki_lead, mixed_ki_partner */
extern const TagPlanPair tagPlanPairs[];
s32 TagPlan_Count(void);
s32 TagPlan_PairCount(void);

f32 TagPlan_Ease(f32 u, s32 kind);
/* The segment playing at plan time t (clamped to the last one) and the time inside it. */
s32 TagPlan_SegmentAt(const TagPlanActor *a, f32 t, f32 *u);
/* Clip frame of segment s at u, with the contact time-warp on the clip's own hit events. */
f32 TagPlan_FrameRef(const TagPlanFrame *f, const TagPlanClip *clip);
f32 TagPlan_SourceFrame(const TagPlanSeg *s, f32 u, const TagPlanClip *clip);
/* Root at t: anchor position, (yaw, pitch, roll) in degrees; *floor = the key in force sits on the floor. */
void TagPlan_RootAt(const TagPlanActor *a, f32 t, f32 *pos, f32 *rot, s32 *floor);
/* Camera keys around t and the eased weight of the second (0 on a cut or outside the keys). */
f32 TagPlan_CameraAt(const TagPlan *p, f32 t, const TagPlanCam **a, const TagPlanCam **b);
f32 TagPlan_BeamScale(const TagPlanCue *c, f32 t);
/* Damage weights in 1/10000 of the attack, cumulative over the hit and burst cues in time order. */
s32 TagPlan_DamageTotal(const TagPlan *p);
#endif

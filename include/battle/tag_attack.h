#ifndef BATTLE_TAG_ATTACK_H
#define BATTLE_TAG_ATTACK_H
/* Tag team attacks: two teammates with full tag meters play a joint attack
   plan (tag_plan.h) on one enemy. Online and local team matches. */
#include "types.h"
#include "sys/math3d.h"

void TagAttack_Reset(void);
/* Meters, input, offers, CPU decisions: once per game update (TagTeam_Update). */
void TagAttack_Update(void);
/* Stage 4 of a fighter's update (BtlAct_Update): 1 = the tag attack owns the
   fighter this update and the native action does not run. */
s32 TagAttack_ActorHook(void *chr, s32 actor);
s32 TagAttack_Participant(s32 actor);
/* A surviving fighter still owes recovery presses after a tag finisher. */
s32 TagAttack_Down(s32 actor);
s32 TagAttack_MutesVoice(s32 actor);   /* the cast says only the plan's lines (dash to hand-back) */
/* Fighters a playing attack keeps still (shared camera); participants are never paused. */
s32 TagAttack_Pauses(s32 actor);
/* Contacts between a participant and anybody are refused (the plan deals the damage). */
s32 TagAttack_Blocks(s32 attacker, s32 victim);
/* Buttons taken from the fighter's battle input while the tag chord is held. */
u32 TagAttack_InputMask(s32 actor, u32 held);
/* Cameras: a participant's own view, or the one shared full-screen view. */
s32 TagAttack_ApplyView(s32 viewActor, void *view);
s32 TagAttack_SharedCamera(void);
/* Beam effects of a playing attack: where the beam of this object and technique slot ends. */
s32 TagAttack_BeamForSlot(s32 objId, s32 slot, Vec4 *end, s32 *age);
/* HUD: meter 0..1000, a teammate's pending offer, flash colour of a view. */
s32 TagAttack_Meter(s32 actor);
s32 TagAttack_Offer(s32 actor);
u32 TagAttack_Flash(s32 viewActor);
s32 TagAttack_Active(void);
/* Every update the battle is paused. */
void TagAttack_PausedTick(void);
/* Heads (BtlChar_UpdateHead): 0 native, 1 the native tracking toward TagAttack_LookDir, 2 the clip's own head. */
s32 TagAttack_HeadMode(s32 objId);
s32 TagAttack_LookDir(s32 objId, Vec4 *dir);
/* The dash of a tag attack: the game's own rush attack start (Ultimate Blast pose, then the homing rush dash)
   with a lent rush move; also for other tag moves that start with a rush (tag_attack.c). */
s32 TagAttack_RushStart(s32 actor, s32 victim);   /* 1: started */
s32 TagAttack_RushState(void);                    /* 1 caught the victim, 0 running, -1 over without it */
s32 TagAttack_RushEnd(void);                      /* returns the lent move (the starter in his stance first) */
s32 TagAttack_RushPendingAction(s32 actor);       /* (the action dispatcher) */
s32 TagAttack_RushContact(void *atk, void *def, s32 slot);   /* (BtlColl_StartThrow) */
/* Width factor of a beam effect (1 unless it is a tag attack's beam with scale keys). */
f32 TagAttack_BeamWidth(s32 objId, s32 slot);
#endif

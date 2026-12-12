#ifndef BATTLE_TAG_CHASE_H
#define BATTLE_TAG_CHASE_H
/* Team chase (the PSP Tag Team chain): after a melee blow sends an enemy flying, the attacker's teammate chases it
   and hits it on, then the attacker, in turns (Team Chase: Chases Before the Finisher, 3), and the next turn is the
   team finisher: the other fighter knocks the enemy up, the turn's fighter spikes it into the ground. A CPU goes by
   itself; a player gets a prompt in his own view (Cross for a chase, Triangle for the finisher). Every dash, blow,
   reaction and point of damage is the game's own (the fighters' native actions through the game's action request).
   Online and local team matches with tag attacks on. */
#include "types.h"

void TagChase_Reset(void);
/* Once per game update (TagTeam_Update, after the tag attacks). */
void TagChase_Update(void);
/* Cross and Triangle of the two fighters of a running chain belong to the chain (BtlInput_Sample). */
u32 TagChase_InputMask(s32 actor);
/* HUD of a fighter's own view: out[0] prompt (0 none, 1 "CROSS: CHASE", 2 "TRIANGLE: TEAM FINISH"), out[1] ticks
   left of its window, out[2] the window, out[3] 1 when drawn gold this frame (it flashes white / gold). */
void TagChase_HudInfo(s32 actor, s32 *out);
/* 1 while a chain runs. */
s32 TagChase_Running(void);
/* The two chasers and their victim, including waits for a teammate's follow-up. */
s32 TagChase_Participant(s32 actor);
#endif

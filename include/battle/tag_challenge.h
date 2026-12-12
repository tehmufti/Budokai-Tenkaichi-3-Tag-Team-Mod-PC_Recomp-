#ifndef BATTLE_TAG_CHALLENGE_H
#define BATTLE_TAG_CHALLENGE_H
#include "types.h"
s32 TagChallenge_FirstCount(void);
s32 TagChallenge_FirstFighter(s32 member,s32 costume);
s32 TagChallenge_Active(void);
s32 TagChallenge_Hidden(s32 actor);
s32 TagChallenge_ModelHidden(s32 actor);
s32 TagChallenge_BetweenWaves(void);
s32 TagChallenge_Timer(void);
void TagChallenge_Select(s32 direction);
s32 TagChallenge_Count(void);
void TagChallenge_Choose(s32 index);
const char *TagChallenge_Title(void);
void TagChallenge_Refill(s32 direction);
const char *TagChallenge_RefillLabel(void);
void TagChallenge_SetupBattle(void);
void TagChallenge_Begin(void);
void TagChallenge_Reset(void);
void TagChallenge_Update(void);
void TagChallenge_End(void);
s32 TagChallenge_Advance(void);
s32 TagChallenge_Wave(void);
void TagChallenge_Damage(s32 actor,s32 amount);
void TagChallenge_Draw(void);
s32 TagChallenge_ResultInput(s32 pad);
s32 TagChallenge_ResultVisible(void);
s32 TagChallenge_IsTower(void);
void TagChallenge_LoadFighter(s32 actor,s32 chara,s32 costume,s32 level);
void TagChallenge_EnterFighter(s32 actor);
s32 TagChallenge_PoolFighter(s32 k,s32 *chara,s32 *costume);
/* Royal Rumble (src/battle/tag_rumble.c), run beside the gauntlet's machinery. */
void TagRumble_SetupBattle(void);
void TagRumble_Begin(void);
void TagRumble_Reset(void);
void TagRumble_End(void);
void TagRumble_Update(void);
s32 TagRumble_Active(void);
s32 TagRumble_Hidden(s32 actor);
s32 TagRumble_Continue(void);
s32 TagRumble_RingOuts(void);
void TagRumble_Damage(s32 victim,s32 attacker);
void TagRumble_Draw(void);
s32 TagRumble_ResultInput(s32 pad);
s32 TagRumble_ResultVisible(void);
#endif

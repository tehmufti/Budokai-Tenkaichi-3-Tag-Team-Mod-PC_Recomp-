#ifndef BATTLE_TAG_RULES_H
#define BATTLE_TAG_RULES_H
#include "types.h"
/* Mod Settings battle rules (src/battle/tag_rules.c, tag_cpu_revive.c). */
s32 TagRules_FriendlyFire(void);
s32 TagRules_CanHarm(s32 attacker, s32 victim);
void TagRules_ClearHealth(void);
void TagRules_SetHealth(s32 actor, s32 percent);
s32 TagRules_Health(s32 actor);
s32 TagRules_HealthMax(s32 actor, s32 base);
s32 TagRules_PlannedHealth(s32 owner, s32 ally, s32 mode);
s32 TagRules_SideLevel(s32 ally, s32 mode);
void TagRules_Reset(void);
void TagRules_Update(void);
/* CPU fighters that go and revive a fallen teammate (tag_cpu_revive.c). */
void TagCpuRevive_Reset(void);
void TagCpuRevive_Update(void);
s32 TagCpuRevive_Holding(s32 actor);
s32 TagCpuRevive_Handle(s32 actor, s32 phase);
s32 TagCpuRevive_Helper(s32 body);
#endif

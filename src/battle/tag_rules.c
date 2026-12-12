#ifdef PORT
/* Battle rules chosen in Mod Settings: friendly fire, health handicaps, the CPU level per side, the taunt
 * button. Everything here reads the match's own state and options, so an online room (whose options come from
 * the host) and a rollback restore see the same decisions. */
#include "common.h"
#include "battle/tag_team.h"
#include "battle/tag_session.h"
#include "battle/tag_lobby.h"
#include "battle/tag_options.h"
#include "battle/tag_fusion.h"
#include "battle/tag_assist.h"
#include "battle/tag_rules.h"
#include "battle/tag_controls.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_seq.h"
#include "sys/pad.h"

extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern s32 BtlChar_IsFrozen(BtlMgrChr *);
extern void BtlAct_ClearQueue(BtlMgrChr *), BtlAct_Request(BtlMgrChr *, s32);
extern s32 BtlAct_GetRequested(BtlMgrChr *);
extern s32 TagNet_Active(void);
extern void *memset(void *, s32, u32);

/* ---- friendly fire ---- */
s32 TagRules_FriendlyFire(void) {
    return TagTeam_Active() && !TagLobby_Practice() && Port_TagOption(TAG_OPT_FRIENDLY_FIRE);
}
/* May a's hits and blasts hurt b? Enemies always; teammates only with friendly fire; never oneself. */
s32 TagRules_CanHarm(s32 a, s32 b) {
    if (TagTeam_IsEnemy(a, b)) return 1;
    return a != b && TagRules_FriendlyFire() && (u32)a < (u32)TagTeam_Count() && (u32)b < (u32)TagTeam_Count();
}

/* ---- health handicap: percent of the normal maximum, per fighter of the match (0 = 100) ---- */
static s16 healthPct[TAG_TEAM_CAPACITY];
void TagRules_ClearHealth(void) { memset(healthPct, 0, sizeof(healthPct)); }
void TagRules_SetHealth(s32 actor, s32 percent) {
    if ((u32)actor < TAG_TEAM_CAPACITY) healthPct[actor] = (s16)(percent < 50 ? 50 : percent > 300 ? 300 : percent);
}
s32 TagRules_Health(s32 actor) {
    return (u32)actor < TAG_TEAM_CAPACITY && healthPct[actor] ? healthPct[actor] : 100;
}
/* BtlMember_LoadParams: the maximum of every form (start, transformation, revival keeps it). */
s32 TagRules_HealthMax(s32 actor, s32 base) {
    s32 pct = TagRules_Health(actor);
    if (pct == 100) return base;
    base = (s32)((long long)base * pct / 100);
    return base < 10000 ? 10000 : base;
}
/* The factor of a fighter planned by the setup page: a player's own, else the CPU factor of its side. */
s32 TagRules_PlannedHealth(s32 owner, s32 ally, s32 mode) {
    static const s32 players[4] = {TAG_OPT_HEALTH_P1, TAG_OPT_HEALTH_P2, TAG_OPT_HEALTH_P3, TAG_OPT_HEALTH_P4};
    if ((u32)owner < 4) return Port_TagOption(players[owner]);
    if (mode != TAG_MODE_TEAM && mode != TAG_MODE_FREE_FOR_ALL && mode != TAG_MODE_TRAINING) return 100;
    return Port_TagOption(ally ? TAG_OPT_HEALTH_CPU_ALLIES : TAG_OPT_HEALTH_CPU_ENEMIES);
}
/* The default CPU level setting (0..4) of a CPU with no level of its own; -1 = the setup page's COM Level. */
s32 TagRules_SideLevel(s32 ally, s32 mode) {
    s32 v;
    if (mode != TAG_MODE_TEAM && mode != TAG_MODE_FREE_FOR_ALL && mode != TAG_MODE_TRAINING) return -1;
    v = Port_TagOption(ally ? TAG_OPT_CPU_LEVEL_ALLIES : TAG_OPT_CPU_LEVEL_ENEMIES);
    return v > 0 ? v - 1 : -1;
}

/* BT4's Sturdy Clothes (ability 0x7A): the BT4 executable's helper at 0x1E118C answers "already torn" for it, and
   its five callers (super finisher, lost clash, the two throw reloads, the rush-finish hold) skip the damaged
   costume. btl_act_f.c, btl_char_coll_b.c and btl_char_api.c ask this. */
s32 Port_SturdyClothes(void *chr) {
    extern s32 PortGame_IsBT4(void), BtlMember_HasAbility(void *, s32); /* (btl_char_member.c) */
    return chr && PortGame_IsBT4() && BtlMember_HasAbility(chr, 0x7A);
}

/* ---- taunt button ---- */
static u32 tauntHeld[TAG_TEAM_CAPACITY];
static s8 taunting[TAG_TEAM_CAPACITY];
void TagRules_Reset(void) {
    memset(tauntHeld, 0, sizeof(tauntHeld));
    memset(taunting, 0, sizeof(taunting));
}
/* Select, Select + Up or Select + Down, with nothing else held: action 0x43 (the fighter's own taunt animation and
   voice, the game's idle taunt). Only from standing, walking or dashing, with nothing queued. Any new button press
   during the taunt stands the fighter up again. */
static void taunt_update(void) {
    s32 i, choice = Port_TagOption(TAG_OPT_TAUNT_BUTTON);
    static const u32 extra[4] = {0, 0, PAD_UP, PAD_DOWN};
    if (!choice || !BtlSeq_IsFighting()) return;
    for (i = 0; i < TagTeam_Count(); i++) {
        s32 player = TagTeam_InputPlayer(i);
        BtlMgrChr *c;
        u32 held, pressed, want = PAD_SELECT | extra[choice], others;
        if (player < 0 || player >= PAD_COUNT || !TagTeam_IsAlive(i)) { taunting[i] = 0; continue; }
        c = BtlChar_Get(i);
        held = gPad[player].held & 0xFFFF;
        pressed = held & ~tauntHeld[i];
        tauntHeld[i] = held;
        if (taunting[i]) {
            if (c->action != 0x43) taunting[i] = 0;
            else if (pressed & ~want) { BtlAct_ClearQueue(c); BtlAct_Request(c, 0xB); taunting[i] = 0; }
            continue;
        }
        others = held & ~want & ~(PAD_LSTICK_LEFT | PAD_LSTICK_RIGHT | PAD_LSTICK_UP | PAD_LSTICK_DOWN);
        if ((held & want) != want || !(pressed & want) || others) continue;
        if (TagTeam_ControlMask(i) & want) continue; /* the target / lock-off button wins */
        if (TagControl_Button(Port_TagOption(TAG_OPT_REVIVE_SEND_BUTTON)) & want) {
            /* targeting a fallen ally: the same button sends a teammate instead (tag_cpu_revive.c) */
            extern s32 TagCpuRevive_SendCandidate(s32, s32 *);
            s32 body;
            TagCpuRevive_SendCandidate(player, &body);
            if (body >= 0) continue;
        }
        if ((c->action != 0xB && c->action != 0xF && c->action != 0x11) || BtlAct_GetRequested(c) != -1 ||
            BtlChar_IsFrozen(c) || TagAssist_Active(i) || TagFusion_Hidden(i) || TagTeam_CinematicPaused(i)) continue;
        BtlAct_ClearQueue(c);
        BtlAct_Request(c, 0x43);
        taunting[i] = 1;
        { extern void Port_TagRulesTrace(s32, s32, s32, s32); Port_TagRulesTrace(1, i, player, c->action); }
    }
}

void TagRules_Update(void) {
    if (!TagTeam_Active() || (Battle_GetWork()->flags & (BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING))) return;
    taunt_update();
}
#endif

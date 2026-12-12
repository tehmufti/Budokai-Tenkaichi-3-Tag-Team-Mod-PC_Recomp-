#ifdef PORT
/* Royal Rumble / Tournament of Power rules (Modded Modes > Royal Rumble).
 *
 * A Free For All (or a two-team battle) whose entrants arrive one after another: the fighters picked on the
 * character screen start on the field; the other slots of the ten are loaded with the next entrants at once and
 * kept hidden (reserves). A reserve enters every Entry Timer seconds, or at once when fewer fighters than the
 * Minimum Field stand. An eliminated CPU's slot is reloaded with the next entrant five seconds later (the gauntlet's
 * loader, tag_challenge.c); a player's slot is not (the player watches). The match never has more than ten
 * fighters and has no time limit; it ends when the queue is used up and one fighter (or one team) stands.
 * Elimination (Mod Settings > Combat > Royal Rumble Elimination): 0 KO (ring-outs off), 1 KO or ring-out,
 * 2 ring-outs only: a KO stuns for four seconds (back with a quarter of the health); the third KO eliminates, so
 * a match on an arena without a ring still ends. Eliminations are credited to the last enemy that hurt the
 * fighter in the previous ten seconds; ring-outs credit nobody. */
#include "common.h"
#include "battle/tag_challenge.h"
#include "battle/tag_options.h"
#include "battle/tag_session.h"
#include "battle/tag_team.h"
#include "battle/tag_fusion.h"
#include "battle/tag_revive.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_seq.h"
#include "battle/btl_obj.h"
#include "battle/battle_setup.h"
#include "battle/battle_work.h"
#include "sys/job.h"
#include "sys/pad.h"
#include "menu/port_screen.h"

extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern s32 BtlChar_TestFlag(BtlMgrChr *, s32);
extern void BtlChar_ClearFlag(BtlMgrChr *, s32);
extern void BtlAct_ClearQueue(BtlMgrChr *), BtlAct_Request(BtlMgrChr *, s32);
extern s32 CpuLevel_FromSetting(u32), Rand_Range(s32);
extern void TagNet_MenuName(s32, s32, u32, s32);
extern void Port_TagMenuTrace(s32, s32, s32, s32, s32, s32);
extern void *memset(void *, s32, u32);

#define RUMBLE_MAX 30
#define SLOTS 10
enum { UNUSED, FIELD, RESERVE, LOADING, OUT, WAITING };
static s32 armed, live, planned, queueCount, nextQueue;
static s16 queueChara[RUMBLE_MAX], queueCostume[RUMBLE_MAX];
static s8 entrantOf[SLOTS], state[SLOTS], startState[SLOTS], startEntrant[SLOTS];
static s32 downTick[SLOTS], koCount[SLOTS], lastHit[SLOTS], lastHitTick[SLOTS], outTick[SLOTS];
static s32 elims[RUMBLE_MAX], order[RUMBLE_MAX], placed, entered[RUMBLE_MAX];
static s32 tick, entryTicks, loadingActor = -1, startQueue;
static s32 bannerTicks, bannerKind, bannerEntrant, winner = -1, resultPending, resultVisible, resultPage;
static BattleMember originals[SLOTS];
static s32 savedOriginals;

s32 TagRumble_Active(void) { return live; }
s32 TagRumble_Hidden(s32 actor) {
    return live && (u32)actor < SLOTS && (state[actor] == RESERVE || state[actor] == LOADING ||
                                          state[actor] == WAITING || (state[actor] == OUT && tick - outTick[actor] >= 150));
}
s32 TagRumble_RingOuts(void) { return !live || Port_TagOption(TAG_OPT_RUMBLE_ELIMINATION) != 0; }

static void name_of(s32 entrant, char *out, s32 size) {
    out[0] = 0;
    if ((u32)entrant < (u32)queueCount) TagNet_MenuName(0, queueChara[entrant], (u32)out, size);
}
static s32 used_anywhere(s32 chara, s32 total) {
    s32 i;
    for (i = 0; i < total; i++) if (queueChara[i] == chara) return 1;
    return 0;
}
/* A random fighter of the running game's roster that is not anywhere in the queue yet (any fighter after 60 tries). */
static void random_entrant(s32 index, s32 total) {
    s32 n = 0, k, chara = 0, costume = 0, tries;
    while (TagChallenge_PoolFighter(n, &chara, &costume)) n++;
    for (tries = 0; tries < 60 && n > 0; tries++) {
        k = Rand_Range(n);
        TagChallenge_PoolFighter(k, &chara, &costume);
        if (!used_anywhere(chara, total)) break;
    }
    queueChara[index] = (s16)chara;
    queueCostume[index] = (s16)costume;
}
static s32 actor_of(s32 t, s32 m, s32 c0, s32 c1) {
    s32 a = 0, mm, tt;
    for (mm = 0; mm < 5; mm++) for (tt = 0; tt < 2; tt++) if (mm < (tt ? c1 : c0)) {
        if (tt == t && mm == m) return a;
        a++;
    }
    return -1;
}

/* Character select chose the unpicked human fighters: merge menu-configured participants & randoms, promote
   up to Minimum Field onto the starting field (ensuring both sides have >= 1 starter), and preload reserves. */
void TagRumble_SetupBattle(void) {
    BattleSetup *b = Battle_GetSetup();
    BattleMember picked[2][5];
    s32 c[2] = {b->sides[0].memberCount, b->sides[1].memberCount}, pickNext[2] = {0, 0};
    s32 humans = TagSession_Players(), t, m, i, p, total, minField, targetField;
    s32 level = CpuLevel_FromSetting(TagSession_DefaultCpuSetting());
    s32 n[2] = {0, 0}, fieldOnSide[2] = {0, 0}, fieldTotal = 0;
    BattleItemSet humanItems[4];
    s8 hasHumanItems[4] = {0, 0, 0, 0};
    s8 slotEntrantIdx[2][5], slotIsField[2][5];
    armed = 1;
    b->rule.timeLimit = 0;
    /* Pre-seeded demo/test matches (BT3_DEMO) populate b->sides[0..1] directly without using menu Character Select slots. */
    if (c[0] > TagSession_Size(0) || c[1] > TagSession_Size(1)) {
        s32 start = c[0] + c[1];
        total = TagSession_RumbleEntrants();
        if (total < start) total = start;
        if (total > RUMBLE_MAX) total = RUMBLE_MAX;
        queueCount = total;
        memset(state, 0, sizeof(state));
        memset(entrantOf, -1, sizeof(entrantOf));
        for (i = 0; i < total; i++) { queueChara[i] = -1; queueCostume[i] = 0; }
        for (m = 0; m < 5; m++) for (t = 0; t < 2; t++) if (m < c[t]) {
            s32 a = actor_of(t, m, c[0], c[1]);
            queueChara[a] = (s16)b->sides[t].members[m].chara;
            queueCostume[a] = (s16)b->sides[t].members[m].costume;
        }
        for (i = start; i < total; i++) random_entrant(i, i);
        {
            s32 reserves = total - start < SLOTS - start ? total - start : SLOTS - start, k = start;
            n[0] = c[0]; n[1] = c[1];
            while (reserves-- > 0) {
                t = n[0] <= n[1] ? 0 : 1;
                if (n[t] >= 5) t ^= 1;
                BattleSetup_SetMember(t, n[t], queueChara[k], queueCostume[k], 0, level, 100.0f, NULL);
                n[t]++; k++;
            }
            b->sides[0].memberCount = n[0];
            b->sides[1].memberCount = n[1];
            {
                s32 placedReserve = start;
                for (m = 0; m < 5; m++) for (t = 0; t < 2; t++) if (m < n[t]) {
                    s32 a = actor_of(t, m, n[0], n[1]);
                    if (m < c[t]) {
                        entrantOf[a] = (s8)actor_of(t, m, c[0], c[1]);
                        startState[a] = FIELD;
                    } else {
                        entrantOf[a] = (s8)placedReserve++;
                        startState[a] = RESERVE;
                    }
                }
                startQueue = placedReserve;
            }
            for (i = 0; i < SLOTS; i++) startEntrant[i] = entrantOf[i];
            {
                s16 ch[RUMBLE_MAX], co[RUMBLE_MAX];
                for (i = 0; i < total; i++) { ch[i] = queueChara[i]; co[i] = queueCostume[i]; }
                for (m = 0; m < 5; m++) for (t = 0; t < 2; t++) if (m < n[t] && startState[actor_of(t, m, n[0], n[1])] == RESERVE) {
                    s32 e = startEntrant[actor_of(t, m, n[0], n[1])];
                    ch[e] = (s16)b->sides[t].members[m].chara;
                    co[e] = (s16)b->sides[t].members[m].costume;
                }
                for (i = 0; i < total; i++) { queueChara[i] = ch[i]; queueCostume[i] = co[i]; }
            }
        }
        planned = 1;
        Port_TagMenuTrace(70, start, total, b->sides[0].memberCount, b->sides[1].memberCount, startQueue);
        return;
    }
    for (t = 0; t < 2; t++) for (m = 0; m < c[t] && m < 5; m++) picked[t][m] = b->sides[t].members[m];
    total = TagSession_RumbleEntrants();
    if (total < humans) total = humans;
    if (total < 2) total = 2;
    if (total > RUMBLE_MAX) total = RUMBLE_MAX;
    queueCount = total;
    memset(state, 0, sizeof(state));
    memset(entrantOf, -1, sizeof(entrantOf));
    for (i = 0; i < total; i++) { queueChara[i] = -1; queueCostume[i] = 0; }
    for (p = 0; p < humans; p++) {
        s32 rc = TagSession_RumbleChara(p);
        if (rc >= 0) {
            queueChara[p] = (s16)rc;
            queueCostume[p] = (s16)TagSession_RumbleCostume(p);
        } else if (rc == -1) {
            s32 side = TagSession_PlayerTeam(p) & 1;
            if (pickNext[side] < c[side]) {
                BattleMember *bm = &picked[side][pickNext[side]++];
                queueChara[p] = (s16)bm->chara;
                queueCostume[p] = (s16)bm->costume;
                humanItems[p] = bm->items;
                hasHumanItems[p] = 1;
            }
        }
    }
    for (i = humans; i < total; i++) {
        s32 rc = TagSession_RumbleChara(i);
        if (rc >= 0 && !used_anywhere(rc, total)) {
            queueChara[i] = (s16)rc;
            queueCostume[i] = (s16)TagSession_RumbleCostume(i);
        }
    }
    for (i = 0; i < total; i++) if (queueChara[i] < 0) random_entrant(i, total);
    for (i = 0; i < total; i++) Port_TagMenuTrace(76, i, queueChara[i], queueCostume[i], i < humans, 0); /* menu tests */

    memset(slotEntrantIdx, -1, sizeof(slotEntrantIdx));
    memset(slotIsField, 0, sizeof(slotIsField));
    b->sides[0].memberCount = b->sides[1].memberCount = 0;
    for (p = 0; p < humans; p++) {
        s32 side = TagSession_PlayerTeam(p) & 1;
        if (n[side] < 5) {
            BattleSetup_SetMember(side, n[side], queueChara[p], queueCostume[p], 0, level, 100.0f,
                                  hasHumanItems[p] ? &humanItems[p] : NULL);
            slotEntrantIdx[side][n[side]] = (s8)p;
            slotIsField[side][n[side]] = 1;
            n[side]++; fieldOnSide[side]++; fieldTotal++;
        }
    }
    minField = Port_TagOption(TAG_OPT_RUMBLE_MIN_FIELD);
    if (minField < 2) minField = 2;
    targetField = humans > minField ? humans : minField;
    if (targetField > SLOTS) targetField = SLOTS;
    for (i = humans; i < total && n[0] + n[1] < SLOTS; i++) {
        s32 needLeft = (fieldOnSide[0] == 0 && n[0] < 5);
        s32 needRight = (fieldOnSide[1] == 0 && n[1] < 5);
        s32 side = needLeft ? 0 : needRight ? 1 : (n[0] <= n[1] ? 0 : 1);
        s32 isField;
        if (n[side] >= 5) side ^= 1;
        isField = (fieldOnSide[side] == 0) || (fieldTotal < targetField);
        if (isField) { fieldOnSide[side]++; fieldTotal++; }
        BattleSetup_SetMember(side, n[side], queueChara[i], queueCostume[i], 0, level, 100.0f, NULL);
        slotEntrantIdx[side][n[side]] = (s8)i;
        slotIsField[side][n[side]] = (s8)isField;
        n[side]++;
    }
    b->sides[0].memberCount = n[0];
    b->sides[1].memberCount = n[1];
    {
        s32 placedReserve = fieldTotal;
        for (m = 0; m < 5; m++) for (t = 0; t < 2; t++) if (m < n[t]) {
            s32 a = actor_of(t, m, n[0], n[1]);
            entrantOf[a] = slotEntrantIdx[t][m];
            startState[a] = slotIsField[t][m] ? FIELD : RESERVE;
        }
        /* Re-index non-human start slots cleanly so queue indices 0..fieldTotal-1 are FIELD and fieldTotal..startQueue-1 are RESERVE. */
        {
            s16 ch[RUMBLE_MAX], co[RUMBLE_MAX];
            s8 mapped[RUMBLE_MAX];
            s32 qField = humans, e;
            for (i = 0; i < total; i++) { ch[i] = queueChara[i]; co[i] = queueCostume[i]; mapped[i] = -1; }
            for (p = 0; p < humans; p++) mapped[p] = (s8)p;
            for (m = 0; m < 5; m++) for (t = 0; t < 2; t++) if (m < n[t]) {
                s32 a = actor_of(t, m, n[0], n[1]);
                e = entrantOf[a];
                if (e >= humans) mapped[e] = (s8)(startState[a] == FIELD ? qField++ : placedReserve++);
            }
            for (e = 0; e < total; e++) if (mapped[e] < 0) mapped[e] = (s8)placedReserve++;
            for (i = 0; i < total; i++) {
                s32 dst = mapped[i];
                queueChara[dst] = ch[i]; queueCostume[dst] = co[i];
            }
            for (i = 0; i < SLOTS; i++) {
                if (entrantOf[i] >= 0) entrantOf[i] = mapped[(s32)entrantOf[i]];
                startEntrant[i] = entrantOf[i];
            }
            startQueue = n[0] + n[1];
        }
    }
    planned = 1;
    Port_TagMenuTrace(70, fieldTotal, total, b->sides[0].memberCount, b->sides[1].memberCount, startQueue);
}
void TagRumble_Begin(void) {
    s32 i;
    live = armed && planned && TagSession_Rumble() && TagTeam_Active();
    savedOriginals = 0;
    if (!live) return;
    for (i = 0; i < SLOTS && i < TagTeam_Count(); i++) originals[i] = TagTeam_Side(i)->members[0];
    savedOriginals = 1;
}
/* Every (re)start of the match: the field and reserves of the first start, the queue from its first unloaded
   entrant again (Fight Again restores the reloaded slots' first fighters, as the gauntlet's first wave). */
void TagRumble_Reset(void) {
    s32 i;
    if (!live) return;
    for (i = 0; i < SLOTS; i++) {
        state[i] = startState[i];
        entrantOf[i] = startEntrant[i];
        downTick[i] = koCount[i] = outTick[i] = 0;
        lastHit[i] = -1;
        if (savedOriginals && i < TagTeam_Count()) {
            BattleMember *m = &TagTeam_Side(i)->members[0];
            void *a = m->buf[0], *b = m->buf[1];
            *m = originals[i];
            m->buf[0] = a; m->buf[1] = b; m->data = a;
        }
    }
    memset(elims, 0, sizeof(elims));
    memset(entered, 0, sizeof(entered));
    for (i = 0; i < SLOTS; i++) if (state[i] == FIELD && (u32)entrantOf[i] < RUMBLE_MAX) entered[(s32)entrantOf[i]] = 1;
    nextQueue = startQueue;
    placed = 0;
    tick = entryTicks = 0;
    loadingActor = -1;
    bannerTicks = 0;
    winner = -1;
    resultPending = resultVisible = 0;
}
void TagRumble_End(void) { live = 0; armed = 0; planned = 0; resultPending = resultVisible = 0; }

void TagRumble_Damage(s32 victim, s32 attacker) {
    if (!live || (u32)victim >= SLOTS || (u32)attacker >= SLOTS || victim == attacker) return;
    lastHit[victim] = attacker;
    lastHitTick[victim] = tick;
}
static s32 standing(s32 a) {
    BtlMgrChr *c = BtlChar_Get(a);
    return state[a] == FIELD && BtlMember_GetActiveGauge(c)->health > 0 && !BtlChar_TestFlag(c, 7);
}
static void banner(s32 kind, s32 entrant) { bannerKind = kind; bannerEntrant = entrant; bannerTicks = 90; }
static void eliminate(s32 a, s32 ringOut) {
    s32 e = entrantOf[a], by = -1;
    state[a] = OUT;
    outTick[a] = tick;
    if (!ringOut && lastHit[a] >= 0 && tick - lastHitTick[a] <= 300 && TagTeam_IsEnemy(lastHit[a], a)) {
        by = entrantOf[lastHit[a]];
        if ((u32)by < RUMBLE_MAX) elims[by]++;
    }
    if ((u32)e < RUMBLE_MAX && placed < RUMBLE_MAX) order[placed++] = e;
    banner(2, e);
    Port_TagMenuTrace(71, a, e, by, ringOut, placed);
}
static void stun_recover(s32 a) {
    BtlMgrChr *c = BtlChar_Get(a);
    BtlMgrGauge *g = BtlMember_GetActiveGauge(c);
    g->health = g->healthMax / 4 > 0 ? g->healthMax / 4 : 1;
    g->lowHealth = g->lowHealthIdle = 0;
    BtlChar_ClearFlag(c, 0x137);
    BtlChar_ClearFlag(c, 0x96);
    BtlChar_ClearFlag(c, 0xE7);
    c->freeze = c->freezeNext = c->freezeDelay = 0;
    BtlAct_ClearQueue(c);
    BtlAct_Request(c, 0xB);
}
static s32 pending(s32 team) {
    s32 a;
    for (a = 0; a < SLOTS && a < TagTeam_Count(); a++) {
        if (team >= 0 && TagTeam_Team(a) != team) continue;
        if (state[a] == RESERVE || state[a] == LOADING || state[a] == WAITING) return 1;
        if (state[a] == OUT && TagTeam_Player(a) < 0 && nextQueue < queueCount) return 1;
    }
    return 0;
}
/* The match ends now: whoever is down is out, the standing fighters are the last places, the first is the winner. */
static void finish(void) {
    s32 a, count = TagTeam_Count() < SLOTS ? TagTeam_Count() : SLOTS, last = -1;
    if (winner >= 0) return;
    for (a = 0; a < count; a++) if (state[a] == FIELD && !standing(a)) eliminate(a, BtlChar_TestFlag(BtlChar_Get(a), 7));
    for (a = 0; a < count; a++) if (standing(a)) {
        if (last < 0 || BtlMember_GetActiveGauge(BtlChar_Get(a))->health < BtlMember_GetActiveGauge(BtlChar_Get(last))->health) {
            if (last >= 0 && placed < RUMBLE_MAX) order[placed++] = entrantOf[last];
            last = a;
        } else if (placed < RUMBLE_MAX) order[placed++] = entrantOf[a];
    }
    if (last >= 0 && placed < RUMBLE_MAX) { order[placed++] = entrantOf[last]; winner = entrantOf[last]; }
    else if (placed > 0) winner = order[placed - 1];
    resultPending = 1;
    bannerTicks = 0;
    Port_TagMenuTrace(73, winner, (u32)winner < RUMBLE_MAX ? elims[winner] : 0, placed, queueCount, tick);
}
/* TagTeam_CheckEnd: 1 while the match must go on although at most one fighter (or team) stands. */
s32 TagRumble_Continue(void) {
    s32 a, team, liveTeams = 0, need = 0, more;
    if (!live) return 0;
    if (TagSession_Mode() == TAG_MODE_FREE_FOR_ALL) more = pending(-1);
    else {
        for (team = 0; team < 2; team++) {
            s32 alive = 0;
            for (a = 0; a < SLOTS && a < TagTeam_Count(); a++) if (TagTeam_Team(a) == team && standing(a)) alive = 1;
            if (alive) liveTeams++;
            else if (pending(team)) need = 1;
        }
        more = liveTeams && need;
    }
    if (!more) finish();
    return more;
}

void TagRumble_Update(void) {
    s32 a, count, field = 0, mode;
    if (!live) return;
    count = TagTeam_Count() < SLOTS ? TagTeam_Count() : SLOTS;
    /* hidden slots stay out of the fight (as the gauntlet's) */
    for (a = 0; a < count; a++) if (TagRumble_Hidden(a)) {
        BtlMember_GetActiveGauge(BtlChar_Get(a))->health = 0;
        BtlObj_Get(BattleSide_GetObjId(a))->active = 0;
    }
    if ((Battle_GetWork()->flags & BATTLE_FLAG_PAUSE) || !BtlSeq_IsFighting()) return;
    tick++;
    if (bannerTicks > 0) bannerTicks--;
    mode = Port_TagOption(TAG_OPT_RUMBLE_ELIMINATION);
    for (a = 0; a < count; a++) {
        BtlMgrChr *c = BtlChar_Get(a);
        s32 ringOut;
        if (state[a] != FIELD) continue;
        ringOut = BtlChar_TestFlag(c, 7);
        if (BtlMember_GetActiveGauge(c)->health > 0 && !ringOut) { downTick[a] = 0; continue; }
        if (!downTick[a]) { downTick[a] = tick; koCount[a]++; }
        if (ringOut) { eliminate(a, 1); continue; }
        if (mode == 2 && koCount[a] < 3) {
            if (tick - downTick[a] >= 120) { stun_recover(a); downTick[a] = 0; }
            continue;
        }
        /* two teams with revival: the team has the usual time to revive before the KO counts */
        if (TagSession_Mode() != TAG_MODE_FREE_FOR_ALL && Port_TagOption(TAG_OPT_REVIVE) && tick - downTick[a] < 150) continue;
        eliminate(a, 0);
    }
    /* an eliminated CPU's slot takes the next entrant (one load at a time) */
    if (loadingActor >= 0) {
        if (BtlJob_GetFreeCount() == BTL_JOB_COUNT) { state[loadingActor] = RESERVE; loadingActor = -1; }
    } else if (nextQueue < queueCount && BtlJob_GetFreeCount() == BTL_JOB_COUNT) {
        for (a = 0; a < count; a++) if (state[a] == OUT && TagTeam_Player(a) < 0 && tick - outTick[a] >= 150) {
            entrantOf[a] = (s8)nextQueue;
            TagChallenge_LoadFighter(a, queueChara[nextQueue], queueCostume[nextQueue], TagSession_DefaultCpuSetting());
            nextQueue++;
            state[a] = LOADING;
            loadingActor = a;
            break;
        }
    }
    for (a = 0; a < count; a++) if (standing(a)) field++;
    entryTicks++;
    {
        s32 needTeam = -1, t;
        if (TagSession_Mode() == TAG_MODE_TEAM) {
            for (t = 0; t < 2 && needTeam < 0; t++) {
                s32 aliveT = 0, hasRes = 0;
                for (a = 0; a < count; a++) if (TagTeam_Team(a) == t) {
                    if (standing(a)) aliveT = 1;
                    if (state[a] == RESERVE) hasRes = 1;
                }
                if (!aliveT && hasRes) needTeam = t;
            }
        }
        if (needTeam >= 0 || entryTicks >= Port_TagOption(TAG_OPT_RUMBLE_ENTRY_SECONDS) * 30 || field < Port_TagOption(TAG_OPT_RUMBLE_MIN_FIELD)) {
            s32 best = -1;
            for (a = 0; a < count; a++) if (state[a] == RESERVE && (needTeam < 0 || TagTeam_Team(a) == needTeam) && (best < 0 || entrantOf[a] < entrantOf[best])) best = a;
            if (best >= 0) {
                TagChallenge_EnterFighter(best);
                state[best] = FIELD;
                downTick[best] = koCount[best] = 0;
                lastHit[best] = -1;
                if ((u32)entrantOf[best] < RUMBLE_MAX) entered[(s32)entrantOf[best]] = 1;
                entryTicks = 0;
                banner(1, entrantOf[best]);
                Port_TagMenuTrace(72, best, entrantOf[best], field, nextQueue, queueCount);
            } else if (entryTicks > 30 * 90) entryTicks = 30 * 90;
        }
    }
}

/* ---- on screen: the next entrant during the match, the board on the result screen ---- */
s32 TagRumble_ResultVisible(void) { return live && resultVisible; }
s32 TagRumble_ResultInput(s32 pad) {
    /* (any finished match: the winner can stand on either presentation side, BTL_RESULT_WIN_P1 or _P2, or it is
       a draw; only "Fight Again" from the pause menu (abort) has no board) */
    if (!live || !resultPending || !(BattleResult_GetFlags() & 0x07)) /* WIN_P1 | WIN_P2 | DRAW */
        return 0;
    if (!resultVisible) { resultVisible = 1; resultPage = 0; return 1; }
    if (gPad[pad].gamePressed & PADG_CROSS) { resultPending = resultVisible = 0; Snd_PlaySe(1, 1); return 1; }
    /* (ten places a page: up to 30 entrants) */
    if (placed > 10) {
        s32 pages = (placed + 9) / 10;
        if (gPad[pad].gameRepeat & (PADG_LEFT | PADG_UP)) { resultPage = (resultPage + pages - 1) % pages; Snd_PlaySe(1, 0); }
        if (gPad[pad].gameRepeat & (PADG_RIGHT | PADG_DOWN)) { resultPage = (resultPage + 1) % pages; Snd_PlaySe(1, 0); }
    }
    return 1;
}
void TagRumble_Draw(void) {
    char text[160], name[64];
    s32 i, a, count = TagTeam_Count() < SLOTS ? TagTeam_Count() : SLOTS;
    if (!live) return;
    if (resultVisible) {
        Ps_PageSet(); Ps_SetShift(0); Ps_Align(1);
        Ps_Rect(14, 24, 498, 424, Ps_Rgba(20, 16, 41, 126), Ps_Rgba(28, 28, 60, 126));
        Ps_Heading(256, 34, "ROYAL RUMBLE", 1.6f, 460, 128);
        name_of(winner, name, sizeof(name));
        sprintf(text, Port_TagText("WINNER: %s"), name);
        Ps_Text(256, 80, text, 1.0f, 460, 1);
        Ps_Align(0);
        Ps_Text(40, 120, "PLACE", 0.62f, 80, 3);
        Ps_Text(120, 120, "FIGHTER", 0.62f, 240, 3);
        Ps_Text(380, 120, "ELIMINATIONS", 0.62f, 120, 3);
        /* finishing order: the winner first, then the last eliminated first */
        for (i = resultPage * 10; i < placed && i < resultPage * 10 + 10; i++) {
            s32 e = order[placed - 1 - i];
            f32 y = 144 + 22 * (i - resultPage * 10);
            name_of(e, name, sizeof(name));
            sprintf(text, "%d", i + 1);
            Ps_Text(40, y, text, 0.7f, 60, i ? 2 : 1);
            Ps_Text(120, y, name, 0.7f, 250, i ? 2 : 1);
            sprintf(text, "%d", (u32)e < RUMBLE_MAX ? elims[e] : 0);
            Ps_Text(400, y, text, 0.7f, 60, i ? 2 : 1);
        }
        Ps_Align(1);
        if (placed > 10)
            sprintf(text, Port_TagText("%d entrants    Page %d / %d    Directions - More    Cross - Continue"), queueCount,
                    resultPage + 1, (placed + 9) / 10);
        else sprintf(text, Port_TagText("%d entrants    Cross - Continue"), queueCount);
        Ps_Text(256, 393, text, 0.68f, 460, 3);
        Font_FlushAll();
        return;
    }
    if ((Battle_GetWork()->flags & BATTLE_FLAG_PAUSE) || Port_TagOption(TAG_OPT_HIDE_ALL_HUD) || !BtlSeq_IsFighting()) return;
    Ps_PageSet(); Ps_SetShift(0); Ps_Align(1);
    {
        s32 left = queueCount, reserve = 0;
        for (i = 0; i < queueCount && i < RUMBLE_MAX; i++) if (entered[i]) left--;
        for (a = 0; a < count; a++) if (state[a] == RESERVE) reserve = 1;
        if (left > 0) {
            s32 seconds = Port_TagOption(TAG_OPT_RUMBLE_ENTRY_SECONDS) - entryTicks / 30;
            if (seconds < 0) seconds = 0;
            if (reserve) sprintf(text, Port_TagText("NEXT ENTRANT %d    %d LEFT"), seconds, left);
            else sprintf(text, Port_TagText("%d LEFT"), left);
        } else {
            s32 field = 0;
            for (a = 0; a < count; a++) if (standing(a)) field++;
            sprintf(text, Port_TagText("FIELD %d"), field);
        }
        Ps_TextExOuter(256, 40, text, 0.55f, 300, Ps_Rgba(255, 244, 194, 128), Ps_Rgba(255, 206, 82, 128),
                       Ps_Rgba(0, 0, 0, 128), Ps_Rgba(0, 0, 0, 128), 0.8f);
    }
    if (bannerTicks > 0) {
        name_of(bannerEntrant, name, sizeof(name));
        sprintf(text, Port_TagText(bannerKind == 1 ? "%s ENTERS!" : "%s IS OUT!"), name);
        Ps_TextExOuter(256, 62, text, 0.65f, 360, Ps_Rgba(255, 244, 194, 128),
                       bannerKind == 1 ? Ps_Rgba(120, 220, 255, 128) : Ps_Rgba(255, 120, 90, 128),
                       Ps_Rgba(0, 0, 0, 128), Ps_Rgba(0, 0, 0, 128), 0.8f);
    }
    Font_FlushAll();
}
#endif

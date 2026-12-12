/* Opt-in team chase fixture (BT3_TAG_TEST_TAG_ATTACK=20 or 21; port/tests/tag_attack_runtime.py, the chase_* cases).
 * Real fighters, the real loader, the game's own actions and damage: the fixture only stages the opener in front of
 * the enemy and asks for the opener's blow-away hit (the game's homing strike with the Dragon Homing counter at 1, the
 * blow the PCSX2 version's rig used), fills the opener's tag meter, and presses a player's button on the first update
 * of each prompt (as the PCSX2 rig pressed); the chain (src/battle/tag_chase.c) does the rest.
 *   BT3_TAG_TEST_TAG_ATTACK_ARGS=opener,partner,victim,... (the tag attack fixture's arguments; only these three)
 *   BT3_TAG_CHASE_LAUNCH: the opener's blow (default 111 = 0x6F, the homing strike)
 *   BT3_TAG_CHASE_PRESS_DELAY=n: a player presses once a prompt has shown for n updates (default 0: at once)
 *   case 20: players press on each prompt. A whole chain must play (up to 12 launches: a launch into a wall or the
 *            floor ends a chain early, as in the game): the partner, the opener, ... in turns (3202), the finisher's
 *            set-up by the other fighter and its spike by the turn's fighter (3203), the game's damage and every blow
 *            landed by the game's "attack connected" (3204), the tag meter rule (3201), a player's prompts (3206).
 *            With Team Chase off: launches open no chain (3205).
 *   case 21: the player never presses: after the partner's first blow the chain ends with "missed prompt" when the
 *            0.8 s window runs out (3210).
 * Traces: 7400 .. 7412 (the chain's own: 7300 .. 7306). Pictures (BT3_TAG_SHOTS): every update from each blow (1 s),
 * during each chain and 1.5 s after the last, numbered in order. */
#include "common.h"
#include "battle/tag_team.h"
#include "battle/tag_options.h"
#include "battle/tag_chase.h"
#include "battle/battle.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/btl_seq.h"
#include "sys/pad.h"
extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern void BtlAct_Request(BtlMgrChr *, s32), BtlAct_ClearQueue(BtlMgrChr *);
extern void BtlChar_Place(BtlMgrChr *, Vec4 *, Vec4 *, s32);
extern s32 BtlStage_FindZoneNear(s32, Vec4 *);
extern s32 Port_TagAttackTest(void), Port_TagAttackTestValue(s32);
extern void Port_TagTestCheck(s32, s32), Port_TagAttackTrace(s32, s32, s32, s32, s32), Port_TagAttackShot(s32);
extern void TagAttack_TestFill(s32);
extern s32 TagAttack_MeterFullTicks(void), TagAttack_MeterTicks(s32);
extern void TagAttack_SetMeterTicks(s32, s32);
extern s32 TagTeam_SetChaseTarget(s32, s32);
extern s32 TagChase_TestState(s32), TagChase_TestCount(s32);
extern char *getenv(const char *);
extern int atoi(const char *);

#define MAX_ATTEMPTS 12
static s32 arg(s32 i, s32 fallback) { s32 v = Port_TagAttackTestValue(i); return v < 0 ? fallback : v; }
static s32 health(s32 i) { return BtlMember_GetActiveGauge(BtlChar_Get(i))->health; }
static s32 human(s32 i) { return TagTeam_InputPlayer(i) >= 0; }
static void place(s32 i, f32 x, f32 z, f32 yaw) {
    BtlMgrChr *c = BtlChar_Get(i);
    Vec4 p, r = {0, 0, 0, 0};
    p.x = x; p.y = -100; p.z = z; p.w = 1; r.y = yaw;
    BtlAct_ClearQueue(c); BtlAct_Request(c, 0xB);
    BtlChar_Place(c, &p, &r, BtlStage_FindZoneNear(-1, &p));
}

void TagChase_TestTick(void) {
    static s32 tick, opener, partner, victim, attempt, attemptTick = -1000, launches, chains, lastState, lastLinks;
    static s32 chasers[16], nChasers, setup = -1, spike = -1, hpOpen, presses, humanTurns, landTick, done, doneTick;
    static s32 launchSeen, chainOpener = -1, chainPartner = -1, gainMode, pressedLast[16], shown[16], flag0, added0, skip0, shots;
    s32 test = Port_TagAttackTest(), state, i, info[4];
    s32 launch = getenv("BT3_TAG_CHASE_LAUNCH") ? atoi(getenv("BT3_TAG_CHASE_LAUNCH")) : 0x6F;
    s32 delay = getenv("BT3_TAG_CHASE_PRESS_DELAY") ? atoi(getenv("BT3_TAG_CHASE_PRESS_DELAY")) : 0;
    if (!TagTeam_Active() || !BtlSeq_IsFighting()) return;
    tick++;
    state = TagChase_TestState(0);
    if (tick == 1) {
        opener = arg(0, 0); partner = arg(1, 2); victim = arg(2, 1);
        Port_TagOptionSet(TAG_OPT_TAG_ATTACKS, 1);
        Port_TagOptionSet(TAG_OPT_CINEMATIC_PAUSE, 0);
        Battle_GetSetup()->rule.timeLimit = 0;   /* (no time limit: up to 12 launches) */
        gainMode = Port_TagOption(TAG_OPT_TAG_CHASE_METER) == 0;
        Port_TagAttackTrace(7400, Port_TagOption(TAG_OPT_TAG_CHASE), Port_TagOption(TAG_OPT_TAG_CHASE_LINKS),
                            Port_TagOption(TAG_OPT_TAG_CHASE_METER), TagTeam_Count());
        for (i = 0; i < TagTeam_Count(); i++)
            Port_TagAttackTrace(7401, i, TagTeam_Team(i), TagTeam_InputPlayer(i), BtlChar_Get(i)->injectOn);
        Port_TagTestCheck(TagTeam_Team(opener) == TagTeam_Team(partner) && TagTeam_IsEnemy(opener, victim), 3200);
    }
    /* a new launch: everybody staged, the enemy kept up, the opener's meter full, then (3 updates later) its blow;
       once the enemy is out of its last hit reaction (a staged fighter keeps a running one) */
    if (!done && state == 0 && TagChase_TestState(9) == 0 && tick >= 30 && tick - attemptTick >= 90 &&
        (BtlChar_Get(victim)->action < 0xBD || tick - attemptTick >= 300)) {
        if (attempt >= MAX_ATTEMPTS) {
            Port_TagAttackTrace(7405, attempt, launches, chains, 0);
            Port_TagTestCheck(0, Port_TagOption(TAG_OPT_TAG_CHASE) ? (test == 21 ? 3210 : 3203) : 3205);
        }
        attempt++; attemptTick = tick; launchSeen = 0;
        for (i = 0; i < TagTeam_Count(); i++) {
            if (i == victim) place(i, 0, 0, 0);
            else if (i == opener) place(i, 0, 60, 3.14159265f);
            else if (i == partner) place(i, 250, 250, 3.14159265f);
            else place(i, -400 - 80 * i, -500, 0);
        }
        BtlMember_GetActiveGauge(BtlChar_Get(victim))->healthMax = 400000;
        BtlMember_GetActiveGauge(BtlChar_Get(victim))->health = 400000;
        TagAttack_TestFill(opener);   /* the opener pays a chase from it (A chase costs 25 %) */
        TagTeam_SetChaseTarget(opener, victim);
        TagTeam_SetChaseTarget(partner, victim);
    }
    if (!done && tick == attemptTick + 3 && state == 0) {
        BtlMgrChr *c = BtlChar_Get(opener);
        TagTeam_SetChaseTarget(opener, victim);
        c->unkD68 = 1;
        BtlAct_ClearQueue(c);
        BtlAct_Request(c, launch);
        Port_TagAttackTrace(7402, attempt, launch, c->action, BtlChar_Get(victim)->action);
    }
    if (tick - attemptTick >= 3 && tick - attemptTick < 45 && !done) {
        s32 va = BtlChar_Get(victim)->action;
        Port_TagAttackTrace(7403, tick - attemptTick, BtlChar_Get(opener)->action, va, state);
        if ((va == 0xD5 || va == 0xD6 || va == 0xDF) && !launchSeen) { launchSeen = 1; launches++; }
    }
    /* a player presses on the first update of each prompt (case 20; BT3_TAG_CHASE_PRESS_DELAY=n: once it has shown
       for n updates, so the pictures show it) */
    for (i = 0; i < TagTeam_Count() && i < 16; i++) {
        s32 p = TagTeam_InputPlayer(i);
        if (p < 0 || p >= PAD_COUNT) continue;
        TagChase_HudInfo(i, info);
        shown[i] = info[0] ? shown[i] + 1 : 0;
        if (info[0] && test == 20 && shown[i] > delay && !pressedLast[i]) {
            gPad[p].held |= info[0] == 1 ? PAD_CROSS : PAD_TRIANGLE;
            pressedLast[i] = 1; presses++;
            Port_TagAttackTrace(7404, i, info[0], info[1], info[2]);
        } else pressedLast[i] = 0;
    }
    /* the chain as it ran last update */
    if (state && !lastState) {
        chains++;
        chainOpener = TagChase_TestState(2); chainPartner = TagChase_TestState(3);
        nChasers = 0; setup = spike = -1; humanTurns = 0; presses = 0; landTick = 0;
        hpOpen = health(victim);
        flag0 = TagChase_TestCount(16); added0 = TagChase_TestCount(14); skip0 = TagChase_TestCount(11);
        {   /* the meter rule: the opener paid a quarter of a full meter (cost), or nothing (the meter fills a tick an
               update by itself: the chain opened on the last update) */
            s32 full = TagAttack_MeterFullTicks(), m = TagAttack_MeterTicks(chainOpener);
            s32 cost = Port_TagOption(TAG_OPT_TAG_CHASE_METER) == 2 ? (s32)((u32)(full * 16384) >> 16) : 0;
            Port_TagAttackTrace(7406, chains, full, m, cost);
            Port_TagTestCheck(m >= full - cost && m <= full - cost + 2, 3201);
            if (gainMode) { TagAttack_SetMeterTicks(chainOpener, 0); TagAttack_SetMeterTicks(chainPartner, 0); }
        }
    }
    if (state == 2 || state == 3) {
        s32 links = TagChase_TestState(6), fin = TagChase_TestState(7), turn = TagChase_TestState(4);
        if (fin == 0 && links < 16 && links == nChasers) { chasers[nChasers++] = turn; humanTurns += human(turn); }
        if (fin == 1 && setup < 0) setup = turn;
        if (fin == 2 && spike < 0) { spike = turn; humanTurns += human(turn); }
    }
    if (state && TagChase_TestState(6) == 1 && lastLinks == 0 && !landTick) landTick = tick;
    lastLinks = state ? TagChase_TestState(6) : 0;
    if (!state && lastState && !done) {
        s32 reason = TagChase_TestState(8), L = Port_TagOption(TAG_OPT_TAG_CHASE_LINKS), k, ok = 1;
        Port_TagAttackTrace(7405, chains, reason, nChasers, health(victim) - hpOpen);
        if (test == 21 && reason == 1) {
            Port_TagAttackTrace(7407, landTick, tick, tick - landTick, nChasers);
            Port_TagTestCheck(landTick && nChasers == 1 && tick - landTick >= 24 && tick - landTick <= 27 &&
                              human(TagChase_TestState(4)), 3210);
            done = 1; doneTick = tick;
        } else if (test == 20 && reason == 7) {
            for (k = 0; k < nChasers; k++) {
                Port_TagAttackTrace(7408, k, chasers[k], k % 2 ? chainOpener : chainPartner, 0);
                if (chasers[k] != (k % 2 ? chainOpener : chainPartner)) ok = 0;
            }
            Port_TagTestCheck(ok && nChasers == L, 3202);
            /* the finisher: the turn after the last chase is the spiker (L even: the partner), the other sets it up */
            Port_TagAttackTrace(7409, setup, spike, L % 2 ? chainOpener : chainPartner, TagChase_TestCount(10));
            Port_TagTestCheck(spike == (L % 2 ? chainOpener : chainPartner) && setup == (L % 2 ? chainPartner : chainOpener) &&
                              TagChase_TestCount(10) >= 1, 3203);
            /* every blow is the game's: the enemy lost health; each chase and the spike landed by the game's own
               "attack connected" (the set-up too, unless it was skipped) */
            Port_TagAttackTrace(7410, hpOpen, health(victim), TagChase_TestCount(16) - flag0, TagChase_TestCount(11) - skip0);
            Port_TagTestCheck(health(victim) < hpOpen &&
                              TagChase_TestCount(16) - flag0 + TagChase_TestCount(11) - skip0 == L + 2, 3204);
            if (gainMode) {   /* each landed chase added 8 % to its chaser's meter (it also fills by itself) */
                s32 full = TagAttack_MeterFullTicks(), gain = (s32)((u32)(full * 5243) >> 16), a = 0, b = 0;
                for (k = 0; k < nChasers; k++) { if (chasers[k] == chainOpener) a++; else b++; }
                Port_TagAttackTrace(7411, TagAttack_MeterTicks(chainOpener), a * gain, TagAttack_MeterTicks(chainPartner), b * gain);
                Port_TagTestCheck(TagChase_TestCount(14) - added0 == (a + b) * gain && TagAttack_MeterTicks(chainOpener) >= a * gain &&
                                  TagAttack_MeterTicks(chainPartner) >= b * gain, 3207);
            }
            Port_TagAttackTrace(7412, presses, humanTurns, 0, 0);
            Port_TagTestCheck(presses >= humanTurns, 3206);
            done = 1; doneTick = tick;
        }
    }
    if (!Port_TagOption(TAG_OPT_TAG_CHASE)) {
        if (state) Port_TagTestCheck(0, 3205);
        if (attempt >= 5 && tick - attemptTick == 80) {
            Port_TagAttackTrace(7405, attempt, launches, chains, 0);
            Port_TagTestCheck(launches >= 3 && chains == 0, 3205);
            Port_TagTestCheck(1, 99);
        }
    }
    /* pictures, numbered in order (below 9000: ppm_frames keeps 9000 and up apart): from each blow (1 s), during each
       chain, 1.5 s after the last */
    if (shots < 9000 && (state || (!done && tick - attemptTick < 30) || (done && tick - doneTick < 45)))
        Port_TagAttackShot(shots++);
    if (done && tick - doneTick == 45) Port_TagTestCheck(1, 99);
    if (tick == 6000) Port_TagTestCheck(0, 3299);
    lastState = state;
}

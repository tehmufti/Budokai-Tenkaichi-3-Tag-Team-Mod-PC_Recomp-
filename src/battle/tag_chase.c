/* Team chase: the PSP Tag Team chain after a blow that sends an enemy flying (tag_chase.h). The PCSX2 version's
 * chain (tools/tag_chase.py) rule for rule, at 30 updates a second:
 *  - a fighter enters a blown-away reaction (0xD5, 0xD6, 0xDF) while no chain runs: the opener is the nearest enemy
 *    of it that targets it from one of the game's melee attacks; the partner is the opener's nearest living teammate
 *    within 1500 units that is free (a CPU standing, moving, guarding or charging; a player not being hit and
 *    targeting that enemy). A CPU partner answers a CPU's launch by its CPU level (40 % + 2 % x level), always a
 *    player's. Team Chase: Tag Meter "A chase costs 25 %": the opener pays a quarter of a tag meter, or no chain.
 *  - turns: the partner first, then the opener, alternating. A CPU goes 0.1 s after the launch, later 2 updates
 *    after the last blow; a player presses Cross (1.1 s, later 0.8 s) and may press already while his teammate
 *    chases. After `links` chases (3) the next turn is the team finisher (Triangle): the other fighter knocks the
 *    enemy up (homing strike 0x6D), the turn's fighter spikes it into the ground (0x6E), a burst on the enemy, then
 *    its crash into the floor (dust, the heavy landing).
 *  - a chase: the game's homing dash (0x19, through the game's action request, started in its flying animation as
 *    the game's dash out of a smash), carried along the line to the enemy, then within 60 units the game's homing
 *    strike (0x6F; 0x6D when the enemy is lower than 100 above the ground) with the Dragon Homing counter at 1, so
 *    it is the game's blow-away hit. Farther than 1500 units, or no dash: the game's vanishing strike. A blow has
 *    landed when the game raises "attack connected" (flag 0x5B) on the chaser in the requested action.
 *  - ends: a missed prompt, the enemy out of a hit reaction for more than 4 updates (recovered / on the ground), the
 *    chaser hit or down, a blow that missed (homing strikes retry twice), the finisher done; then 1.5 s of rest.
 * Every dash, blow, reaction and point of damage is the game's own; the enemy keeps every native way out. */
#include "common.h"
#include "battle/tag_chase.h"
#include "battle/tag_team.h"
#include "battle/tag_attack.h"
#include "battle/tag_options.h"
#include "battle/tag_fusion.h"
#include "battle/tag_challenge.h"
#include "battle/tag_session.h"
#include "battle/tag_lobby.h"
#include "battle/battle.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/bobj_a.h"
#include "battle/btl_seq.h"
#include "sys/pad.h"

typedef struct ChaseImpactArg { Vec4 pos, dir; s32 id, objId, unk28, unk2C; } ChaseImpactArg;
extern void *memset(void *, s32, u32);
extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern BobjObj *BtlChar_GetObj(BtlMgrChr *);
extern s32 BtlChar_TestFlag(BtlMgrChr *, s32);
extern void BtlAct_Request(BtlMgrChr *, s32);
extern f32 BtlAct_GetHeight(BtlMgrChr *);
extern void BtlAnim_Play(BtlMgrChr *, s32, f32);
extern void BtlChar_Place(BtlMgrChr *, Vec4 *, Vec4 *, s32), BtlChar_ObjToPose(BtlMgrChr *);
extern s32 BtlStage_FindZoneNear(s32, Vec4 *);
extern f32 Stg_CalcYaw(f32, f32, f32, f32);
extern void BtlObjXf_Update(BobjObj *), BtlObjPose_CalcMatrices(BobjObj *);
extern s32 BtlObjBody_Update(BobjObj *, s32);
extern void BtlCharSnd_PlayCommon(BtlMgrChr *, s32);
extern void BtlCharApi_GetNodePos(s32, s32, Vec4 *);
extern s32 BattleSide_GetObjId(s32);
extern s32 EftImpact_SpawnBlast(void *, f32, f32);
extern void EftGndDust_SpawnBurst(s32, f32, f32), EftGndDust_SpawnLandingScaled(s32, Vec4 *, Vec4 *, f32, f32);
extern f32 sqrtf(f32);
extern s32 TagNet_Active(void);
extern s32 TagTeam_SetChaseTarget(s32, s32);
extern s32 TagAttack_MeterFullTicks(void), TagAttack_MeterTicks(s32);
extern void TagAttack_SetMeterTicks(s32, s32);
extern s32 Port_TagAttackTest(void);
extern void Port_TagAttackTrace(s32, s32, s32, s32, s32);
extern void TagChase_TestTick(void);

#define CAP PORT_FIGHTER_CAPACITY
/* The PCSX2 record's tunables as it installs them (tag_chase.TUNABLES, frames at 30 a second). */
#define GAIN_Q16 5243            /* 8 % of a full tag meter, in 1/65536 */
#define COST_Q16 16384           /* 25 % */
#define OPEN_RANGE 1500.0f       /* the partner is this near the launched enemy */
#define DASH_MAX 1500.0f         /* nearer than this he dashes; farther, the vanishing strike */
#define REACH 60.0f              /* the strike is asked for inside this distance */
#define STANDOFF 170.0f          /* the next fighter, following along, keeps this distance */
#define CARRY 28.0f              /* units an update the dash is helped along */
#define CARRY_STOP 45.0f         /* never carried nearer than this */
#define STRIKE_CARRY 20.0f       /* the same help during a homing strike, so its wind-up keeps up */
#define CARRY_FROM 1
#define DASH_ACT 0x19            /* the homing dash */
#define DASH_MOTION 0x19         /* its flying animation (0x18 is its start-up from standing) */
#define DASH_GRACE 4
#define DASH_TIMEOUT 48          /* 1.6 s */
#define CPU_FIRST_DELAY 3        /* 0.1 s */
#define CPU_DELAY 2
#define WINDOW_FIRST 33          /* 1.1 s */
#define WINDOW 24                /* 0.8 s */
#define STRIKE_TIMEOUT 12        /* 0.4 s: a homing strike connects at once or not at all */
#define VANISH_TIMEOUT 57        /* 1.9 s: a vanishing strike lands about 1.4 s after it is asked for */
#define RETRIES 2
#define COOLDOWN 45              /* 1.5 s */
#define FIN_SETUP 0x6D           /* homing strike up */
#define FIN_SPIKE 0x6E           /* homing strike down */
#define FIN_SETUP_V 0x5C         /* the same by vanishing strike */
#define FIN_SPIKE_V 0x5D
#define FIN_CRASH_TICKS 60
#define BURST_SCALE 1.2f
#define CRASH_SCALE 0.8f
#define LOW 100.0f               /* an enemy nearer the ground than this is knocked up (LOW_STRIKE) */
#define LOW_STRIKE 0x6D
#define GROUND_GRACE 4
#define FLASH 4
#define CHANCE_BASE 40
#define CHANCE_PER 2
#define EARLY_TRIES 3
#define CONNECTED 0x5B           /* the game raises it on a fighter whose attack connected */
#define MELEE_FIRST 0x44         /* the game's melee attacks (rush .. before ki) */
#define MELEE_END 0xAE
#define FREE_FIRST 0x0B          /* standing, moving, guarding, charging */
#define FREE_END 0x44
#define HURT_FIRST 0xBD          /* from here on a fighter is being hit, down, changing or in a technique */
#define BIT(i) (1u << (i))
enum { ST_NONE, ST_TURN, ST_DASH, ST_STRIKE, ST_CRASH = 5 };
enum { MODE_NONE, MODE_GAIN, MODE_COST };
/* End reasons (as counted by the PCSX2 record). */
enum { END_MISSED = 1, END_ESCAPED, END_LANDED, END_BUSY, END_BLOW, END_FIN_MISSED, END_FINISHED, END_GONE };
static const s32 strikes[8] = {0x6F, 0x6F, 0x6F, 0x6F, 0x6F, 0x6F, 0x6F, 0x6F};
static const s32 vanishes[8] = {0x5B, 0x5A, 0x5B, 0x5A, 0x5B, 0x5A, 0x5B, 0x5A};

static struct {
    s32 state, victim, opener, partner, turn, other, links, ticks, window, act, victimHp, fin, retry;
    u32 early, skipped;
    s32 earlyReq, cooldown, reason, kind, cpuWait, lost, want, dashed, grounded;
} ch;
static s32 prevAction[CAP], held[CAP], prevHeld[CAP], masked[CAP], frameClock;
static u32 rng = 12345;
/* counters (tests and traces): launches, opened, declined, no opener/partner/meter, fallbacks, retries, landings by
   link, the finisher's set-up and spike, crashes, ends by reason, meter paid and added */
enum { K_LAUNCHES, K_OPENED, K_DECLINED, K_NO_OPENER, K_NO_PARTNER, K_NO_METER, K_FALLBACK, K_RETRIED, K_FIN_GO,
       K_FIN_SET, K_FIN_LANDED, K_FIN_SKIP, K_CRASH, K_PAID, K_ADDED, K_CARRIED, K_BY_FLAG, K_LANDED, K_ENDS = K_LANDED + 8,
       K_COUNT = K_ENDS + 9 };
static s32 counts[K_COUNT];

static s32 links_wanted(void) {
    s32 n = Port_TagOption(TAG_OPT_TAG_CHASE_LINKS);
    return n < 1 ? 1 : n > 8 ? 8 : n;
}
/* Team Chase: Tag Meter, listed as PCSX2 lists it: 0 each chase fills it, 1 no change, 2 a chase costs 25 %. */
static s32 meter_mode(void) {
    s32 v = Port_TagOption(TAG_OPT_TAG_CHASE_METER);
    return v == 0 ? MODE_GAIN : v == 1 ? MODE_NONE : MODE_COST;
}
static s32 enabled(void) {
    return TagTeam_Active() && Port_TagOption(TAG_OPT_TAG_ATTACKS) && Port_TagOption(TAG_OPT_TAG_CHASE) &&
           !TagLobby_Practice() && TagSession_Mode() != TAG_MODE_FREE_FOR_ALL;
}
static s32 rand_n(s32 n) {
    rng = rng * 1103515245u + 12345u + (u32)frameClock;
    return (s32)((rng >> 16) % (u32)(n > 0 ? n : 1));
}
static s32 count(void) { s32 n = TagTeam_Count(); return n < CAP ? n : CAP; }
/* A fighter of the match that is on the field (not a fusion's hidden half, a waiting wave or lobby body). */
static s32 present(s32 i) {
    return (u32)i < (u32)count() && !TagFusion_Hidden(i) && !TagChallenge_Hidden(i) && !TagLobby_Hidden(i);
}
static BtlMgrChr *chr(s32 i) { return BtlChar_Get(i); }
static BtlMovePose *pose_of(s32 i) { return (BtlMovePose *)&BtlChar_Get(i)->pose; }
static s32 cpu(s32 i) { return chr(i)->injectOn != 0; }
static s32 action(s32 i) { return chr(i)->action; }
#define GONE (-0x7FFFFFFF)
static s32 hp(s32 i) {
    BtlMgrChr *c = chr(i);
    if (c->curMember < 0 || c->curMember >= 5) return GONE;
    return BtlMember_GetActiveGauge(c)->health;
}
static f32 dist(s32 i, s32 j) {
    Vec4 *a = &pose_of(i)->pos, *b = &pose_of(j)->pos;
    f32 x = a->x - b->x, y = a->y - b->y, z = a->z - b->z;
    return sqrtf(x * x + y * y + z * z);
}
static s32 in_launch(s32 a) { return a == 0xD5 || a == 0xD6 || a == 0xDF; }
/* hit reactions off the ground and wall hits */
static s32 in_hurt(s32 a) {
    return (a >= 0xBD && a <= 0xD6) || a == 0xD9 || a == 0xDF || a == 0xE0 || (a >= 0xE6 && a <= 0xE9);
}
/* lying, the floor crash, getting up */
static s32 in_ground(s32 a) { return a == 0xD8 || (a >= 0xDA && a <= 0xDE) || (a >= 0xE1 && a <= 0xE5); }
static s32 pressed(s32 i) { return held[i] & ~prevHeld[i]; }
static void trace(s32 event, s32 a, s32 b, s32 c, s32 d) { Port_TagAttackTrace(event, a, b, c, d); }

/* The fighter moves `speed` units along the straight line to the enemy, never nearer than `stop`, facing it: the
   game's placement with a fresh zone, the model refreshed and read back (the PCSX2 version's STEP). */
static void step(s32 actor, s32 enemy, f32 stop, f32 speed) {
    BtlMgrChr *c = chr(actor);
    BobjObj *obj = BtlChar_GetObj(c);
    Vec4 e = pose_of(enemy)->pos, pos, rot;
    f32 dx, dy, dz, d, nd, k;
    if (obj == NULL) return;
    dx = pose_of(actor)->pos.x - e.x; dy = pose_of(actor)->pos.y - e.y; dz = pose_of(actor)->pos.z - e.z;
    d = dx * dx + dy * dy + dz * dz;
    if (d < 1.0f) return;
    d = sqrtf(d);
    if (d <= stop) return;
    nd = d - speed;
    if (nd < stop) nd = stop;
    k = nd / d;
    pos.x = e.x + dx * k; pos.y = e.y + dy * k; pos.z = e.z + dz * k; pos.w = 1.0f;
    rot.x = 0.0f; rot.y = Stg_CalcYaw(pos.x, pos.z, e.x, e.z); rot.z = 0.0f; rot.w = 1.0f;
    pose_of(actor)->yaw = rot.y;   /* attacks steer by the heading */
    BtlChar_Place(c, &pos, &rot, BtlStage_FindZoneNear(-1, &pos));
    BtlObjXf_Update(obj);
    BtlObjPose_CalcMatrices(obj);
    BtlObjBody_Update(obj, 0);
    BtlChar_ObjToPose(c);
    c->prevPose = c->pose;
    if (obj->body.cur != NULL && obj->body.prev != NULL) *obj->body.prev = *obj->body.cur;
    counts[K_CARRIED]++;
}
/* The game's homing dash; its start-up may be skipped once it runs (skip_start). */
static void ask_dash(s32 actor) {
    ch.skipped &= ~BIT(actor);
    BtlAct_Request(chr(actor), DASH_ACT);
}
/* Once per dash the running dash goes straight to its flying animation, as the game's own dash out of a smash does,
   instead of the half second of start-up it has from standing. */
static void skip_start(s32 actor) {
    if (ch.skipped & BIT(actor)) return;
    ch.skipped |= BIT(actor);
    BtlAnim_Play(chr(actor), DASH_MOTION, 0.15f);
}
static void swap_roles(void) { s32 t = ch.turn; ch.turn = ch.other; ch.other = t; }

/* The finisher's burst on the enemy (the PCSX2 version's fx burst, flags energy | sound): the game's energy blast
   (impact 0) at its torso, and the explosion sound. */
static void burst(s32 victim) {
    ChaseImpactArg arg;
    s32 obj = BattleSide_GetObjId(victim);
    memset(&arg, 0, sizeof(arg));
    BtlCharApi_GetNodePos(obj, 17, &arg.pos);
    arg.pos.w = 1.0f;
    arg.dir.y = -1.0f;
    arg.id = 0; arg.objId = obj;
    EftImpact_SpawnBlast(&arg, BURST_SCALE, 0.0f);
    BtlCharSnd_PlayCommon(chr(victim), 71);
}
/* Its crash into the floor: the game's landing dust ring at the ground under it, its dust burst, the heavy landing. */
static void crash(s32 victim) {
    s32 obj = BattleSide_GetObjId(victim);
    Vec4 ground = pose_of(victim)->unkB0, up = {0.0f, -1.0f, 0.0f, 1.0f};
    ground.w = 1.0f;
    EftGndDust_SpawnLandingScaled(obj, &ground, &up, 1.0f, CRASH_SCALE);
    EftGndDust_SpawnBurst(obj, CRASH_SCALE, 1.0f);
    BtlCharSnd_PlayCommon(chr(victim), 0x25);
}

static void end(s32 reason) {
    trace(7305, reason, ch.links, ch.fin, ch.turn);
    ch.reason = reason;
    counts[K_ENDS + reason]++;
    ch.state = ST_NONE; ch.fin = 0; ch.early = 0; ch.want = 0;
    ch.cooldown = COOLDOWN;
}
/* The blow is asked for: the strike starts with the homing counter at 0 when its camera cut is not wanted (a CPU's
   blow must not take a player's view away from his own fighter); the counter is 1 again from the next update,
   before the hit. */
static void request(s32 act) {
    BtlMgrChr *c = chr(ch.turn);
    ch.want = act;
    c->unkD68 = cpu(ch.turn) ? 0 : 1;
    BtlAct_Request(c, act);
    trace(7303, act, ch.kind, ch.turn, (s32)dist(ch.turn, ch.victim));
    ch.state = ST_STRIKE; ch.act = 0;
    ch.victimHp = hp(ch.victim);
}
static void vanish(void) {
    ch.kind = 1;
    request(ch.fin == 0 ? vanishes[ch.links < 8 ? ch.links : 7] : ch.fin == 1 ? FIN_SETUP_V : FIN_SPIKE_V);
}
static void strike_now(void) {
    s32 act;
    ch.kind = 0;
    if (ch.fin == 0) {
        act = strikes[ch.links < 8 ? ch.links : 7];
        if (BtlAct_GetHeight(chr(ch.victim)) < LOW) act = LOW_STRIKE;
    } else act = ch.fin == 1 ? FIN_SETUP : FIN_SPIKE;
    request(act);
}
/* Aim at the enemy; inside reach the strike, else the dash, else (too far) the vanishing strike. */
static void approach(void) {
    f32 d;
    ch.early &= ~BIT(ch.turn);
    TagTeam_SetChaseTarget(ch.turn, ch.victim);
    ch.act = ch.lost = ch.dashed = 0;
    d = dist(ch.turn, ch.victim);
    if (d <= REACH) { strike_now(); return; }
    if (!(d <= DASH_MAX)) { vanish(); return; }
    if (action(ch.turn) != DASH_ACT) ask_dash(ch.turn);
    ch.state = ST_DASH;
}
/* A chase, or the finisher (the other fighter's set-up first: the roles swap until it has landed). */
static void go(void) {
    ch.retry = 0;
    trace(7302, ch.links, ch.fin, ch.turn, ch.other);
    if (ch.links < links_wanted()) { approach(); return; }
    counts[K_FIN_GO]++;
    ch.earlyReq = 0;
    ch.early &= ~BIT(ch.turn);
    ch.fin = 1;
    swap_roles();
    approach();
}
static void fin_next(void) { swap_roles(); ch.fin = 2; ch.retry = 0; approach(); }
static void landed(s32 health) {
    ch.victimHp = health;
    trace(7304, ch.links, ch.fin, ch.turn, health);
    if (ch.fin == 1) { counts[K_FIN_SET]++; fin_next(); return; }
    if (ch.fin >= 2) {
        counts[K_FIN_LANDED]++;
        ch.fin = 3; ch.state = ST_CRASH; ch.act = 0;
        burst(ch.victim);
        return;
    }
    counts[K_LANDED + (ch.links < 8 ? ch.links : 7)]++;
    ch.links++;
    if (meter_mode() == MODE_GAIN) {
        s32 full = TagAttack_MeterFullTicks(), gain = (s32)((u32)(full * GAIN_Q16) >> 16), m;
        m = TagAttack_MeterTicks(ch.turn) + gain;
        if (m > full) m = full;
        TagAttack_SetMeterTicks(ch.turn, m);
        counts[K_ADDED] += gain;
    }
    swap_roles();
    ch.state = ST_TURN; ch.act = 0;
    ch.ticks = ch.window = WINDOW;
    ch.cpuWait = CPU_DELAY;
}

/* A launch: the opener, the cost, the partner and its answer. 1 when a chain opened. */
static s32 open_chain(s32 launched) {
    s32 j, n = count(), opener = -1, partner = -1, cost = 0;
    f32 best = 1.0e9f, d;
    if (TagAttack_Active()) return 0;
    for (j = 0; j < n; j++) {
        s32 a;
        if (j == launched || !TagTeam_IsEnemy(j, launched) || !present(j) || TagTeam_Target(j) != launched) continue;
        a = action(j);
        if (a < MELEE_FIRST || a >= MELEE_END || hp(j) <= 0) continue;
        d = dist(j, launched);
        if (d < best) { best = d; opener = j; }
    }
    if (opener < 0) { counts[K_NO_OPENER]++; trace(7300, launched, -1, 0, 0); return 0; }
    if (meter_mode() == MODE_COST) {
        cost = (s32)((u32)(TagAttack_MeterFullTicks() * COST_Q16) >> 16);
        if (TagAttack_MeterTicks(opener) < cost) { counts[K_NO_METER]++; trace(7300, launched, opener, 1, 0); return 0; }
    }
    best = OPEN_RANGE;
    for (j = 0; j < n; j++) {
        s32 a;
        if (j == opener || j == launched || TagTeam_IsEnemy(j, opener) || !present(j) || hp(j) <= 0) continue;
        a = action(j);
        if (cpu(j)) { if (a < FREE_FIRST || a >= FREE_END) continue; }
        else if (a >= HURT_FIRST || TagTeam_Target(j) != launched) continue;
        d = dist(j, launched);
        if (d < best) { best = d; partner = j; }
    }
    if (partner < 0) { counts[K_NO_PARTNER]++; trace(7300, launched, opener, 2, 0); return 0; }
    if (hp(launched) == GONE) return 0;
    if (cpu(partner) && cpu(opener)) {
        BtlMgrChr *c = chr(partner);
        s32 level = c->members[c->curMember].cpuLevel;
        if (level < 0) level = 0;
        if (level >= 100) level = 99;
        if (!(rand_n(100) < CHANCE_BASE + CHANCE_PER * level)) {
            counts[K_DECLINED]++; trace(7300, launched, opener, 3, partner); return 0;
        }
    }
    if (cost) { TagAttack_SetMeterTicks(opener, TagAttack_MeterTicks(opener) - cost); counts[K_PAID] += cost; }
    ch.victim = launched; ch.opener = opener; ch.partner = partner;
    ch.turn = partner; ch.other = opener;
    ch.links = ch.fin = ch.earlyReq = ch.retry = ch.act = ch.lost = ch.kind = ch.want = ch.grounded = 0;
    ch.early = 0;
    ch.victimHp = hp(launched);
    ch.ticks = ch.window = WINDOW_FIRST;
    ch.cpuWait = CPU_FIRST_DELAY;
    ch.state = ST_TURN;
    counts[K_OPENED]++;
    trace(7301, launched, opener, partner, cost);
    return 1;
}

/* During a blow the other fighter gets ready: a CPU follows along, a player may press early ("W chase"); in the
   finisher the spiker comes along by himself during the set-up. */
static void early(void) {
    s32 next, a;
    if (ch.fin == 2) return;
    if (ch.fin == 1) next = 1;
    else {
        next = ch.links + 1 < links_wanted();   /* 1: he chases next (0: his turn is the finisher) */
        if (!(ch.early & BIT(ch.other))) {
            if (!cpu(ch.other) && !(pressed(ch.other) & (next ? PAD_CROSS : PAD_TRIANGLE))) return;
            ch.early |= BIT(ch.other);
            ch.earlyReq = 0;
        }
    }
    if (!next) return;
    a = action(ch.other);
    if (a == DASH_ACT) { skip_start(ch.other); step(ch.other, ch.victim, STANDOFF, CARRY); return; }
    if (a < FREE_FIRST || a >= FREE_END || ch.earlyReq >= EARLY_TRIES) return;
    ch.earlyReq++;
    if (dist(ch.other, ch.victim) <= STANDOFF) return;
    TagTeam_SetChaseTarget(ch.other, ch.victim);
    ask_dash(ch.other);
}
/* 1: the turn. A CPU goes after its reaction time; a player on his button, inside the window. */
static void turn(void) {
    if (cpu(ch.turn)) {
        if (++ch.act < ch.cpuWait) return;
    } else if (!(ch.early & BIT(ch.turn))) {
        if (ch.ticks <= 0) { end(END_MISSED); return; }
        ch.ticks--;
        if (!(pressed(ch.turn) & (ch.links < links_wanted() ? PAD_CROSS : PAD_TRIANGLE))) return;
    }
    go();
}
/* 2: the dash. Inside reach the strike; a dash that never starts or runs out becomes the vanishing strike; a fighter
   that strikes by itself out of its running dash (a player on Square, a CPU's own decision) is in its strike. */
static void dash(void) {
    BtlMgrChr *c = chr(ch.turn);
    c->unkD68 = 1;
    ch.act++;
    if (ch.dashed && c->action >= MELEE_FIRST && c->action < MELEE_END) {
        ch.want = c->action; ch.kind = 0;
        ch.state = ST_STRIKE; ch.act = 0; ch.victimHp = hp(ch.victim);
        return;
    }
    if (dist(ch.turn, ch.victim) <= REACH) { strike_now(); return; }
    if (c->action != DASH_ACT) {
        if (++ch.lost < DASH_GRACE) return;
        counts[K_FALLBACK]++; trace(7306, 0, ch.act, ch.turn, 0);
        vanish();
        return;
    }
    ch.lost = 0; ch.dashed = 1;
    skip_start(ch.turn);
    if (ch.act >= DASH_TIMEOUT) { counts[K_FALLBACK]++; trace(7306, 1, ch.act, ch.turn, 0); vanish(); return; }
    if (ch.act < CARRY_FROM) return;
    step(ch.turn, ch.victim, CARRY_STOP, CARRY);
}
/* 3: the strike. It landed when the game says the fighter's attack connected (in the action that was asked for).
   A homing strike that misses: he dashes again. */
static void strike(void) {
    BtlMgrChr *c = chr(ch.turn);
    s32 health;
    c->unkD68 = 1;
    ch.act++;
    health = hp(ch.victim);
    if (c->action == ch.want && BtlChar_TestFlag(c, CONNECTED)) { counts[K_BY_FLAG]++; landed(health); return; }
    ch.victimHp = health;
    if (ch.kind == 0) step(ch.turn, ch.victim, CARRY_STOP, STRIKE_CARRY);
    if (ch.act < (ch.kind ? VANISH_TIMEOUT : STRIKE_TIMEOUT)) return;
    if (ch.kind == 0 && ch.retry < RETRIES) { ch.retry++; counts[K_RETRIED]++; trace(7306, 2, ch.retry, ch.turn, 0); approach(); return; }
    if (ch.fin == 0) { end(END_BLOW); return; }
    if (ch.fin != 1) { end(END_FIN_MISSED); return; }
    counts[K_FIN_SKIP]++;   /* the set-up never landed: the spike anyway */
    fin_next();
}
/* 5: after the spike: the enemy's crash into the ground, then the chain is over. */
static void crash_wait(void) {
    s32 a = action(ch.victim);
    ch.act++;
    if (in_ground(a)) { counts[K_CRASH]++; crash(ch.victim); end(END_FINISHED); return; }
    if (!in_hurt(a) || ch.act >= FIN_CRASH_TICKS) end(END_FINISHED);
}
static void run_chain(void) {
    s32 a;
    if (TagAttack_Active() || !present(ch.victim) || !present(ch.turn) || !present(ch.other) ||
        hp(ch.victim) == GONE) { end(END_GONE); return; }
    /* Cross and Triangle of the two fighters belong to the chain while it runs. */
    masked[ch.turn] = masked[ch.other] = 1;
    if (ch.state == ST_CRASH) { crash_wait(); return; }
    /* The enemy must still be in a hit reaction off the ground (out of it for more than 4 updates in a row ends the
       chain: a blow that lifts it off a wall or the floor passes through a ground action for an update); the fighter
       whose blow it is alive and not being hit. */
    a = action(ch.victim);
    if (in_hurt(a)) ch.grounded = 0;
    else if (++ch.grounded > GROUND_GRACE) { end(in_ground(a) ? END_LANDED : END_ESCAPED); return; }
    if (action(ch.turn) >= HURT_FIRST) { end(END_BUSY); return; }
    a = hp(ch.turn);
    if (a == GONE) { end(END_GONE); return; }
    if (a <= 0) { end(END_BUSY); return; }
    if (ch.state == ST_TURN) { turn(); return; }
    early();
    if (ch.state == ST_DASH) dash(); else strike();
}

/* ch consists entirely of 32-bit counters/IDs. Include the input history that decides buffered turns. */
unsigned long long TagChase_Digest(unsigned long long h) {
    const u8 *bytes = (const u8 *)&ch;
    s32 i;
#define MIX(v) (h = (h ^ (u32)(v)) * 1099511628211ull)
    MIX(frameClock); MIX(rng);
    for (i = 0; i < (s32)sizeof(ch); ++i) MIX(bytes[i]);
    for (i = 0; i < TagTeam_Count(); ++i) {
        MIX(prevAction[i]); MIX(held[i]); MIX(prevHeld[i]); MIX(masked[i]);
    }
#undef MIX
    return h;
}
void TagChase_Reset(void) {
    if (TagNet_Active()) { frameClock = 0; rng = 12345; }
    memset(&ch, 0, sizeof(ch));
    memset(prevAction, 0, sizeof(prevAction));
    memset(held, 0, sizeof(held));
    memset(prevHeld, 0, sizeof(prevHeld));
    memset(masked, 0, sizeof(masked));
    memset(counts, 0, sizeof(counts));
    ch.victim = ch.turn = ch.other = ch.opener = ch.partner = -1;
}
void TagChase_Update(void) {
    s32 i, n = count();
    if (!TagTeam_Active() || (Battle_GetWork()->flags & (BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING))) return;
    frameClock++;
    if (Port_TagAttackTest() >= 20 && Port_TagAttackTest() < 30) TagChase_TestTick();
    /* this update's buttons of every player's fighter (the tag options' pad rows) */
    for (i = 0; i < n; i++) {
        s32 p = TagTeam_InputPlayer(i);
        prevHeld[i] = held[i];
        { extern s32 TagOnline_MenuPad(s32);
          held[i] = p >= 0 && p < PAD_COUNT && !cpu(i) && !TagOnline_MenuPad(p) ? (s32)gPad[p].held : 0; }
        masked[i] = 0;
    }
    if (!enabled() || !BtlSeq_IsFighting()) {
        if (ch.state) end(END_GONE);
        for (i = 0; i < n; i++) prevAction[i] = action(i);
        return;
    }
    if (ch.cooldown > 0) ch.cooldown--;
    /* every fighter's action: a launch may open a chain */
    for (i = 0; i < n; i++) {
        s32 now, before;
        if (!present(i)) continue;
        now = action(i); before = prevAction[i]; prevAction[i] = now;
        if (ch.state || ch.cooldown || !in_launch(now) || in_launch(before)) continue;
        counts[K_LAUNCHES]++;
        if (open_chain(i)) return;
    }
    if (ch.state) run_chain();
}
u32 TagChase_InputMask(s32 actor) {
    return (u32)actor < (u32)CAP && masked[actor] ? PAD_CROSS | PAD_TRIANGLE : 0;
}
s32 TagChase_Running(void) { return ch.state != ST_NONE; }
s32 TagChase_Participant(s32 actor) {
    return ch.state != ST_NONE && (u32)actor < (u32)CAP &&
           (actor == ch.opener || actor == ch.partner || actor == ch.victim);
}
/* The prompt in a player's own view: his turn, 'CROSS: CHASE' (the finisher: 'TRIANGLE: TEAM FINISH') and the
   window's draining bar; while the other fighter chases, the same line with a full bar (he may press already). */
void TagChase_HudInfo(s32 actor, s32 *out) {
    s32 next = ch.links, ticks, window;
    out[0] = out[1] = out[2] = out[3] = 0;
    if (!ch.state || !present(actor) || cpu(actor) || !enabled()) return;
    if (ch.turn == actor) {
        if (ch.state != ST_TURN) return;
        ticks = ch.ticks; window = ch.window;
    } else if (ch.other == actor) {
        if (ch.fin || (ch.state != ST_DASH && ch.state != ST_STRIKE) || (ch.early & BIT(actor))) return;
        next++;
        ticks = window = WINDOW;
    } else return;
    out[0] = next < links_wanted() ? 1 : 2;
    out[1] = ticks; out[2] = window;
    out[3] = (frameClock & FLASH) != 0;
}

/* ---- tests (src/battle/tag_chase_test.c, port/tests/tag_attack_runtime.py) ---- */
s32 TagChase_TestState(s32 k) {
    switch (k) {
    case 0: return ch.state;
    case 1: return ch.victim;
    case 2: return ch.opener;
    case 3: return ch.partner;
    case 4: return ch.turn;
    case 5: return ch.other;
    case 6: return ch.links;
    case 7: return ch.fin;
    case 8: return ch.reason;
    case 9: return ch.cooldown;
    case 10: return ch.want;
    case 11: return ch.kind;
    default: return -1;
    }
}
s32 TagChase_TestCount(s32 k) { return (u32)k < (u32)K_COUNT ? counts[k] : 0; }

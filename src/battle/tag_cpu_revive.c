#ifdef PORT
/* CPU fighters that go to a fallen teammate and revive it (Mod Settings > Revival > CPU Fighters Revive
 * Teammates). The revival itself is TagRevive_Update's, the same for players and CPUs (cost, channel time,
 * range, unblocked hits stop it): this only brings a CPU there and keeps it there.
 *
 * The helper is driven through its own input path, as the AI drives it (btl_ai_mgr.c hands the CPU's injected
 * buttons and stick to TagCpuRevive_Input while it helps): the stick toward the body in the fighter's own
 * movement frame, Cross held for the dash while far, R1 / R2 to climb or descend. So it moves with the game's
 * own locomotion (dash start, loop and stop, flight, aura, sound), collides with terrain, walls and fighters,
 * and can be hit on the way. Inside the ring its input is neutral, as a player standing there; the revival runs.
 *   choose: a CPU teammate of the body that is free (ordinary action, not frozen, not assisting), has the blast
 *           stocks, at least 30 % health, is not cooling down, and no living enemy stands near the body; the
 *           nearest one within 1500 units, one helper per body.
 *   way:    rock or a wall between them (the line from chest to chest is blocked), or no progress for half a
 *           second: it flies up (R1) while still heading for the body, and comes down again on the far side.
 *   end:    the body stands up (normal AI again at once); or the helper is hurt, the body is gone, 12 s pass, or
 *           it stops getting closer for five seconds (cannot arrive, even over the top): then 8 s of cooldown. */
#include "common.h"
#include "battle/tag_team.h"
#include "battle/tag_session.h"
#include "battle/tag_options.h"
#include "battle/tag_fusion.h"
#include "battle/tag_assist.h"
#include "battle/tag_challenge.h"
#include "battle/tag_rules.h"
#include "battle/tag_clash.h"
#include "battle/btl_char_mgr.h"
#include "battle/btl_char_move.h"
#include "battle/btl_input.h"
#include "battle/btl_seq.h"
#include "battle/tag_controls.h"
#include "sys/pad.h"

extern void *memset(void *, s32, u32);
extern BtlMgrChr *BtlChar_Get(s32);
extern BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *);
extern BtlMgrMember *BtlMember_GetActive(BtlMgrChr *);
extern s32 BtlChar_IsFrozen(BtlMgrChr *), BtlChar_TestFlag(BtlMgrChr *, s32);
extern f32 sqrtf(f32), atan2f(f32, f32), sinf(f32), cosf(f32);
extern s32 BtlCharApi_IsInRushSequence(s32), BtlCharApi_IsChanging(s32), BtlCharApi_HasCamPriority(s32);
extern s32 TagRevive_Enabled(void), TagRevive_Cost(void), TagRevive_Helper(s32);
extern f32 TagRevive_Radius(void);
extern void Port_TagRulesTrace(s32, s32, s32, s32);
extern s32 StgCol_TraceSegment(void *);
extern s32 TagAttack_Participant(s32);
extern f32 BtlCharApi_GetHeight(s32);

enum { IDLE, GO, CHANNEL };
s32 TagCpuRevive_AskCandidate(s32, s32 *), TagCpuRevive_SendCandidate(s32, s32 *);
typedef struct Helper { s32 state, body, hp, life, still, ordered, climb; f32 best; } Helper;
static Helper helpers[TAG_TEAM_CAPACITY];
static s32 cooldown[TAG_TEAM_CAPACITY];
/* Initiative (F12a): per fallen body, the tick it fell and the random first delay before anyone considers it.
   Match-seeded random (reset with the match): every PC of a room draws the same numbers. */
static s32 downSince[TAG_TEAM_CAPACITY], firstDelay[TAG_TEAM_CAPACITY], ticks;
static u32 seed;
/* Order feedback per local player (F12b/c): 1 coming, 2 cannot, 3 nobody; the CPU named; time left. */
static s32 noteKind[4], noteActor[4], noteTicks[4];
static u32 roll(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

void TagCpuRevive_Reset(void) {
    s32 i;
    memset(helpers, 0, sizeof(helpers));
    memset(cooldown, 0, sizeof(cooldown));
    memset(downSince, 0, sizeof(downSince));
    memset(noteTicks, 0, sizeof(noteTicks));
    ticks = 0;
    seed = 0x6A09E667u;
    for (i = 0; i < TAG_TEAM_CAPACITY; i++) helpers[i].body = -1;
}
s32 TagCpuRevive_Holding(s32 actor) {
    return (u32)actor < TAG_TEAM_CAPACITY && helpers[actor].state != IDLE;
}
s32 TagCpuRevive_Helper(s32 body) {
    s32 i;
    for (i = 0; i < TAG_TEAM_CAPACITY; i++) if (helpers[i].state != IDLE && helpers[i].body == body) return i;
    return -1;
}
s32 TagCpuRevive_Handle(s32 actor, s32 phase) { (void)actor; (void)phase; return 0; }
static s32 cpu(s32 actor) {
    return TagTeam_InputPlayer(actor) < 0 && TagTeam_Side(actor)->control == BTL_CONTROL_CPU;
}
static Vec4 position(s32 actor) { return ((BtlMovePose *)&BtlChar_Get(actor)->pose)->pos; }
static f32 flat2(Vec4 a, Vec4 b) { f32 x = a.x - b.x, z = a.z - b.z; return x * x + z * z; }
static s32 fallen(s32 body) {
    BtlMgrChr *c = BtlChar_Get(body);
    return BtlMember_GetActiveGauge(c)->health <= 0 && !BtlChar_TestFlag(c, 7) && !TagFusion_Hidden(body) &&
           !TagChallenge_Hidden(body);
}
static s32 free_cpu(s32 actor) {
    BtlMgrChr *c = BtlChar_Get(actor);
    BtlMgrGauge *g = BtlMember_GetActiveGauge(c);
    return cpu(actor) && TagTeam_IsAlive(actor) && !TagFusion_Hidden(actor) && !BtlChar_IsFrozen(c) &&
           !TagAttack_Participant(actor) &&
           !TagTeam_CinematicPaused(actor) && !TagAssist_Active(actor) && BtlClash_Opponent(actor) < 0 &&
           c->action >= 0xB && c->action < 0x37 && !BtlCharApi_IsInRushSequence(c->objId) &&
           !BtlCharApi_IsChanging(c->objId) && !BtlCharApi_HasCamPriority(c->objId) &&
           g->blast >= TagRevive_Cost() * 100000 && g->health * 10 >= g->healthMax * 3;
}
static void stop(s32 actor, s32 rest) {
    Helper *h = &helpers[actor];
    Port_TagRulesTrace(3, actor, h->body, rest);
    memset(h, 0, sizeof(*h));
    h->body = -1;
    cooldown[actor] = rest;
}
/* Inside the ring, roughly level with the body: there, the revival counts the helper. */
static s32 arrived(s32 actor, s32 body) {
    Vec4 a = position(actor), b = position(body);
    f32 r = TagRevive_Radius() * 0.7f, y = a.y - b.y;
    return flat2(a, b) <= r * r && y * y <= TagRevive_Radius() * TagRevive_Radius() * 0.6f;
}
/* Rock or a wall between a helper and the body, chest to chest (the stage's own line test). */
static s32 blocked_way(s32 helper, s32 body) {
    struct { Vec4 a, b; } __attribute__((aligned(16))) seg;
    BtlMgrChr *h = BtlChar_Get(helper), *b = BtlChar_Get(body);
    seg.a = position(helper);
    seg.b = position(body);
    seg.a.y -= BtlCharApi_GetHeight(h->objId) * 0.5f;
    seg.b.y -= BtlCharApi_GetHeight(b->objId) * 0.3f;
    seg.a.w = seg.b.w = 1;
    return StgCol_TraceSegment(&seg) != 0;
}
/* Willingness per second, in thousandths (F12a): Sometimes 120, Often 300 at the base, times the CPU level
   (0.6 .. 1.4), its own health (none under 30 %), distance (nearer = keener), an enemy attacking it now (x0.3),
   whether it is losing its own fight (x0.8), how long the body has been down (up to x2 after 10 s), a fallen player
   (x1.4), and being the last of its team standing (x1.5). */
static s32 willingness(s32 helper, s32 body) {
    extern s32 CpuLevel_ToSetting(s32), TagCpu_Attacker(s32);
    BtlMgrChr *c = BtlChar_Get(helper);
    BtlMgrGauge *g = BtlMember_GetActiveGauge(c);
    s32 level = CpuLevel_ToSetting(BtlMember_GetActive(c)->cpuLevel), standing = 0, k, target = TagTeam_Target(helper);
    f32 p = Port_TagOption(TAG_OPT_CPU_REVIVE) >= 2 ? 300.0f : 120.0f, hp, d;
    if (level < 0) level = 2;
    p *= 0.6f + 0.2f * level;
    hp = g->healthMax > 0 ? (f32)g->health / g->healthMax : 0;
    p *= hp < 0.3f ? 0.0f : hp < 0.7f ? (hp - 0.3f) / 0.4f : 1.0f;
    d = sqrtf(flat2(position(helper), position(body)));
    p *= d < 300 ? 1.3f : d < 800 ? 1.0f : 0.6f;
    if (TagCpu_Attacker(helper) >= 0) p *= 0.3f;
    if ((u32)target < (u32)TagTeam_Count() && TagTeam_IsAlive(target)) {
        BtlMgrGauge *t = BtlMember_GetActiveGauge(BtlChar_Get(target));
        if (t->healthMax > 0 && (f32)t->health / t->healthMax > hp) p *= 0.8f;
    }
    {
        f32 down = (ticks - downSince[body]) / 30.0f;
        p *= 1.0f + (down > 10 ? 10 : down) / 10.0f;
    }
    if (TagTeam_Player(body) >= 0) p *= 1.4f;
    for (k = 0; k < TagTeam_Count(); k++) if (!TagTeam_IsEnemy(helper, k) && TagTeam_IsAlive(k)) standing++;
    if (standing <= 1) p *= 1.5f;
    return p > 1000 ? 1000 : (s32)p;
}
/* Who a fallen player watching an able CPU teammate may ask (F12b); -1 none. */
s32 TagCpuRevive_AskCandidate(s32 player, s32 *bodyOut) {
    s32 own = TagTeam_ControlActor(player), cpuActor = TagTeam_ViewActor(player);
    *bodyOut = -1;
    if (!TagTeam_Active() || !TagRevive_Enabled() || (u32)own >= (u32)TagTeam_Count() || !fallen(own) ||
        !TagTeam_Spectating(player) || (u32)cpuActor >= (u32)TagTeam_Count() || TagTeam_IsEnemy(own, cpuActor) ||
        !free_cpu(cpuActor) || helpers[cpuActor].state != IDLE || TagCpuRevive_Helper(own) >= 0) return -1;
    *bodyOut = own;
    return cpuActor;
}
/* For a living player targeting a fallen ally (F12c): the nearest able CPU teammate (-1 none; *bodyOut is the ally,
   or -1 when no prompt belongs there at all). */
s32 TagCpuRevive_SendCandidate(s32 player, s32 *bodyOut) {
    s32 own = TagTeam_ControlActor(player), body, k, best = -1;
    f32 nearest = 1.0e30f;
    *bodyOut = -1;
    if (!TagTeam_Active() || !TagRevive_Enabled() || (u32)own >= (u32)TagTeam_Count() || !TagTeam_IsAlive(own)) return -1;
    body = TagTeam_Target(own);
    if ((u32)body >= (u32)TagTeam_Count() || TagTeam_IsEnemy(own, body) || !fallen(body) || TagCpuRevive_Helper(body) >= 0) return -1;
    *bodyOut = body;
    for (k = 0; k < TagTeam_Count(); k++) {
        f32 d;
        if (k == own || TagTeam_IsEnemy(own, k) || helpers[k].state != IDLE || !free_cpu(k)) continue;
        d = flat2(position(k), position(body));
        if (d < nearest) { nearest = d; best = k; }
    }
    return best;
}
/* A player's order: the CPU goes now if it can (orders skip the random policy, not the safety rules). */
static void order(s32 player, s32 helper, s32 body) {
    noteTicks[player] = 90;
    noteActor[player] = helper;
    if (helper < 0) { noteKind[player] = 3; Port_TagRulesTrace(7, player, body, -1); return; }
    if (!free_cpu(helper) || helpers[helper].state != IDLE) { noteKind[player] = 2; Port_TagRulesTrace(7, player, body, helper); return; }
    {
        Helper *h = &helpers[helper];
        h->state = GO; h->body = body; h->life = 0; h->still = 0; h->ordered = 1;
        h->best = flat2(position(helper), position(body));
        h->hp = BtlMember_GetActiveGauge(BtlChar_Get(helper))->health;
        cooldown[helper] = 0;
    }
    noteKind[player] = 1;
    Port_TagRulesTrace(8, player, helper, body);
}
/* The order feedback of a local player: kind (0 none) and the CPU named. */
s32 TagCpuRevive_Note(s32 player, s32 *actor) {
    if ((u32)player >= 4 || noteTicks[player] <= 0) return 0;
    *actor = noteActor[player];
    return noteKind[player];
}
void TagCpuRevive_Update(void) {
    s32 i, j, count = TagTeam_Count(), on;
    f32 radius = TagRevive_Radius();
    static s32 clock;
    if (!TagTeam_Active()) return;
    on = TagRevive_Enabled() && BtlSeq_IsFighting() &&
         !TagChallenge_BetweenWaves();
    for (i = 0; i < count; i++) {
        Helper *h = &helpers[i];
        BtlMgrChr *c = BtlChar_Get(i);
        f32 d;
        if (cooldown[i] > 0) cooldown[i]--;
        if (h->state == IDLE) continue;
        h->life++;
        if (!on || !TagTeam_IsAlive(i) || !cpu(i) || (u32)h->body >= (u32)count) { stop(i, 0); continue; }
        /* taken into a tag attack (its partner, or its victim): the scene owns it; it may go again afterwards */
        if (TagAttack_Participant(i)) { stop(i, 60); continue; }
        if (!fallen(h->body)) {
            /* stood up (revived, back to the normal AI at once) or gone */
            stop(i, BtlMember_GetActiveGauge(BtlChar_Get(h->body))->health > 0 ? 0 : 240);
            continue;
        }
        if (BtlMember_GetActiveGauge(c)->health < h->hp) { stop(i, 240); continue; } /* hurt: interrupted */
        if (h->life > 360) { stop(i, 240); continue; }
        if (BtlChar_IsFrozen(c) || TagTeam_CinematicPaused(i)) continue;
        d = flat2(position(i), position(h->body));
        if (h->state == GO) {
            if (arrived(i, h->body)) { h->state = CHANNEL; Port_TagRulesTrace(4, i, h->body, h->life); continue; }
            /* in the way: rock or a wall between them, or no progress for half a second: over the top */
            if (h->climb > 0) h->climb--;
            if (blocked_way(i, h->body) || h->still > 15) h->climb = 20;
            /* cannot arrive: no real progress for five seconds */
            if (d < h->best * 0.95f) { h->best = d; h->still = 0; }
            else if (++h->still > 150) { stop(i, 240); continue; }
        } else if (!arrived(i, h->body)) {
            /* pushed out of the ring: walk back in */
            h->state = GO; h->best = d; h->still = 0;
        }
        if ((h->life % 30) == 0) Port_TagRulesTrace(5, i, (s32)sqrtf(d), c->action);
    }
    if (!on) return;
    ticks++;
    for (i = 0; i < count && i < 4; i++) if (noteTicks[i] > 0) noteTicks[i]--;
    /* players' orders (F12b "revive me", F12c "send a teammate") */
    for (i = 0; i < count && i < 4; i++) {
        s32 body, helper;
        if (i >= TagTeam_ViewCount()) break;
        helper = TagCpuRevive_AskCandidate(i, &body);
        if (helper >= 0 && (gPad[i].pressed & TagControl_Button(Port_TagOption(TAG_OPT_REVIVE_ASK_BUTTON)))) order(i, helper, body);
        helper = TagCpuRevive_SendCandidate(i, &body);
        if (body >= 0 && (gPad[i].pressed & TagControl_Button(Port_TagOption(TAG_OPT_REVIVE_SEND_BUTTON)))) order(i, helper, body);
    }
    /* initiative (F12a): bodies remember when they fell; after a random first delay each able CPU teammate rolls
       once a second */
    for (i = 0; i < count; i++) {
        if (!fallen(i)) { downSince[i] = 0; continue; }
        if (!downSince[i]) { downSince[i] = ticks; firstDelay[i] = 60 + (s32)(roll() % 120); }
    }
    if (!Port_TagOption(TAG_OPT_CPU_REVIVE)) return;
    for (i = 0; i < count; i++) {
        Vec4 b;
        if (!downSince[i] || ticks - downSince[i] < firstDelay[i] || TagCpuRevive_Helper(i) >= 0) continue;
        j = TagRevive_Helper(i);
        if (j >= 0 && !cpu(j)) continue; /* a player is already reviving it */
        b = position(i);
        for (j = 0; j < count; j++) {
            if (j == i || !TagTeam_IsEnemy(j, i) || !TagTeam_IsAlive(j)) continue;
            if (flat2(position(j), b) <= radius * radius * 6.25f) break;
        }
        if (j < count) continue; /* a living enemy within 2.5 rings of the body: nobody goes */
        for (j = 0; j < count; j++) {
            s32 chance;
            if (j == i || TagTeam_IsEnemy(i, j) || helpers[j].state != IDLE || cooldown[j] || !free_cpu(j)) continue;
            if ((ticks + j * 7) % 30) continue;
            chance = willingness(j, i);
            if ((s32)(roll() % 1000) < chance) {
                Helper *h = &helpers[j];
                h->state = GO; h->body = i; h->life = 0; h->still = 0; h->ordered = 0;
                h->best = flat2(position(j), b);
                h->hp = BtlMember_GetActiveGauge(BtlChar_Get(j))->health;
                Port_TagRulesTrace(6, j, i, chance + 10000); /* decided to go */
                break;
            }
            Port_TagRulesTrace(6, j, i, chance); /* rolled, stays */
        }
    }
}
/* btl_ai_mgr.c, in place of the AI's own input while this CPU helps: the input a player would give. The stick is
   in the fighter's movement frame (up = toward its target, right = to the right of that line). */
void TagCpuRevive_Input(s32 actor) {
    Helper *h;
    BtlInputChr *in;
    Vec4 a, b, t;
    f32 toBody, toTarget, rel, flat, dy, r;
    u32 buttons = 0;
    if ((u32)actor >= TAG_TEAM_CAPACITY || helpers[actor].state == IDLE) return;
    h = &helpers[actor];
    in = (BtlInputChr *)BtlChar_Get(actor);
    in->injectStickX = in->injectStickY = 0.0f;
    in->injectButtons = 0;
    if (h->state != GO) return; /* channelling: standing still in the ring */
    a = position(actor);
    b = position(h->body);
    t = position(TagTeam_Target(actor));
    toBody = atan2f(b.x - a.x, b.z - a.z);
    toTarget = atan2f(t.x - a.x, t.z - a.z);
    rel = toBody - toTarget;
    flat = sqrtf(flat2(a, b));
    dy = b.y - a.y; /* (y grows downwards) */
    r = TagRevive_Radius();
    if (flat > r * 0.5f) {
        in->injectStickX = sinf(rel);
        in->injectStickY = -cosf(rel);
        if (flat > r * 3.0f) buttons |= BTLB_DASH; /* far: the dash */
    }
    if (h->climb > 0) buttons = (buttons & ~BTLB_DASH) | BTLB_ASCEND; /* over the rock in the way */
    else if (dy > r * 0.5f) buttons |= BTLB_DESCEND;
    else if (dy < -r * 0.5f) buttons |= BTLB_ASCEND;
    in->injectButtons = buttons;
}
#endif

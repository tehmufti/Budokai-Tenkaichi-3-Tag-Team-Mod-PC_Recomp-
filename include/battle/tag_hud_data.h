#ifndef TAG_HUD_DATA_H
#define TAG_HUD_DATA_H
/* A value-only snapshot crosses the game/render thread boundary. No fighter,
 * model, or renderer pointers are shared. Coordinates use the game's 512x448 page. */
#include "tag_capacity.h"
#define TAG_HUD_MAX TAG_ACTOR_CAPACITY
typedef struct TagHudPoint { float x, y, scale; int visible; } TagHudPoint;
/* Homogeneous projection of the body's centre and its three world axes.
 * Copying this basis is much smaller than sending every ribbon vertex. */
typedef struct TagHudRing {
    float centre[4], x[4], y[4], z[4];
    int visible;
} TagHudRing;
typedef struct TagHudActor {
    int chara, costume, team, player, target;
    int hp, hpMax, ki, kiMax, stocks, stockMax, hits, damage;
    int down, eliminated, helper, reviveTicks, prompt;
    int fusedInto, fusionSeconds, fusionRequest;
    int fusionBody, fusionDuration, fusionController, fusionNext, fusionSwitchSeconds;
    int assistAlly, assistReady, assistPower, attacking, absent;
    int tagMeter, tagOffer; /* tag attack meter 0..1000; the teammate whose tag attack waits for an answer, or -1 */
    /* tag attack options: cost kind (0 none, 1 blast stocks, 2 ki bars), units needed and owned; a refused call's
       ticks left and who cannot pay (-1 the fighter itself, else that teammate's character); the plans of Left and
       Right while Charge Ki is held (-1 none); the plan an offer to this fighter calls (-1 none) */
    int tagCostKind, tagCostNeed, tagCostHave, tagRefuse, tagRefuseWho, tagHintLeft, tagHintRight, tagOfferPlan;
    char tagHintLeftName[40], tagHintRightName[40], tagOfferName[40];   /* the attacks' names (English) */
    int tagCallMate; char tagCallName[40];   /* the caller of a pending offer: the teammate's character, the attack */
    /* the team chase's prompt in this fighter's own view (tag_chase.h): 0 none, 1 CROSS: CHASE, 2 TRIANGLE: TEAM
       FINISH; the ticks left of its window and the window (the bar); 1 when it is gold this frame */
    int chasePrompt, chaseTicks, chaseWindow, chaseGold;
    char practiceLabel[32];
} TagHudActor;
typedef struct TagHudView {
    int actor, controlActor, takeover, visible, spectating, rect[4];
    int reviveBody;
    unsigned tagFlash; /* tag attack flash over this view: RGB + alpha << 24 */
    TagHudPoint heads[TAG_HUD_MAX];
    TagHudPoint warnings[TAG_HUD_MAX];
    TagHudRing rings[TAG_HUD_MAX];
    /* CPU revive orders (tag_cpu_revive.c): the CPU this player may ask to revive it / the fallen ally a CPU may be
       sent to (with the CPU, -1 when none can), the feedback line (1 coming, 2 cannot, 3 nobody) and its CPU. */
    int reviveAsk, sendBody, sendHelper, orderNote, orderActor;
} TagHudView;
typedef struct TagHudState {
    int active, count, views, shared, shown, paused, timeLeft, frame;
    int teamCount, winnerTeam; /* 3..5 teams: a colour each; the winner once the match is decided, else -1 */
    int reviveEnabled, reviveDuration, reviveCost;
    int tagAttacks; /* tag attacks are available in this match */
    TagHudActor actors[TAG_HUD_MAX];
    TagHudView view[TAG_HUD_MAX];
} TagHudState;
#endif

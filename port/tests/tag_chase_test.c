/* The team chase on the host: the catalogue rows (include/battle/tag_options.h), their Spanish rows, and the rules of
   src/battle/tag_chase.c (the PCSX2 version's tools/tag_chase.py) against a small simulated match: who opens a chain,
   the meter rule, the turns, the prompt and its window, the dash and its carry, the strikes, the finisher, the ends.
     gcc -std=c11 -Wall -Wextra -Iinclude -Isrc/battle -o tag_chase_test port/tests/tag_chase_test.c -lm &&
     ./tag_chase_test   (run from the game tree's root) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#define PORT_FIGHTER_CAPACITY 15
#undef NULL   /* the game's common.h has its own */
#define memset chase_memset
#include "../../src/battle/tag_chase.c"
#undef memset
void *chase_memset(void *p, s32 v, u32 n) { return memset(p, v, n); }

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

/* ---- the simulated match ---- */
#define N 6
static BtlMgrChr fighters[N];
static BobjObj objs[N];
static BobjSphere spheres[N][2];
static s32 teams[N], targets[N], players[N], flags[N], heights[N], hidden[N], requests[N][64], nRequests[N];
static s32 anims[N], places[N], blasts, landings, bursts, sounds[N][8], nSounds[N];
static s32 values[TAG_OPT_COUNT], active = 1, attackActive, netActive, practice, mode, meters[N], fullTicks = 900;
static BattleWork work;
Pad gPad[PAD_COUNT];
static s32 traces[8000];

BtlMgrChr *BtlChar_Get(s32 i) { return &fighters[i]; }
BtlMgrGauge *BtlMember_GetActiveGauge(BtlMgrChr *c) { return &c->members[c->curMember].gauge; }
BobjObj *BtlChar_GetObj(BtlMgrChr *c) { return &objs[c - fighters]; }
s32 BtlChar_TestFlag(BtlMgrChr *c, s32 f) { return f == CONNECTED && flags[c - fighters]; }
void BtlAct_Request(BtlMgrChr *c, s32 a) {
    s32 i = (s32)(c - fighters);
    if (nRequests[i] < 64) requests[i][nRequests[i]++] = a;
    c->action = a;
}
f32 BtlAct_GetHeight(BtlMgrChr *c) { return (f32)heights[c - fighters]; }
void BtlAnim_Play(BtlMgrChr *c, s32 a, f32 b) { (void)b; if (a == DASH_MOTION) anims[c - fighters]++; }
void BtlChar_Place(BtlMgrChr *c, Vec4 *p, Vec4 *r, s32 z) { (void)r; (void)z; ((BtlMovePose *)&c->pose)->pos = *p; places[c - fighters]++; }
void BtlChar_ObjToPose(BtlMgrChr *c) { (void)c; }
s32 BtlStage_FindZoneNear(s32 z, Vec4 *p) { (void)z; (void)p; return 0; }
f32 Stg_CalcYaw(f32 x0, f32 z0, f32 x1, f32 z1) { return atan2f(x1 - x0, z1 - z0); }
void BtlObjXf_Update(BobjObj *o) { (void)o; }
void BtlObjPose_CalcMatrices(BobjObj *o) { (void)o; }
s32 BtlObjBody_Update(BobjObj *o, s32 p) { (void)o; (void)p; return 0; }
void BtlCharSnd_PlayCommon(BtlMgrChr *c, s32 id) { s32 i = (s32)(c - fighters); if (nSounds[i] < 8) sounds[i][nSounds[i]++] = id; }
void BtlCharApi_GetNodePos(s32 obj, s32 node, Vec4 *out) { (void)node; *out = ((BtlMovePose *)&fighters[obj].pose)->pos; }
s32 BattleSide_GetObjId(s32 side) { return side; }
s32 EftImpact_SpawnBlast(void *arg, f32 scale, f32 rise) { (void)arg; (void)rise; if (scale == BURST_SCALE) blasts++; return 0; }
void EftGndDust_SpawnBurst(s32 obj, f32 scale, f32 bright) { (void)obj; (void)scale; (void)bright; bursts++; }
void EftGndDust_SpawnLandingScaled(s32 obj, Vec4 *p, Vec4 *d, f32 b, f32 s) { (void)obj; (void)p; (void)d; (void)b; (void)s; landings++; }
s32 TagNet_Active(void) { return netActive; }
s32 TagOnline_MenuPad(s32 i) { return netActive && i == PAD_COUNT-1 && (work.flags & BATTLE_FLAG_PAUSE_MENU); }
s32 TagTeam_Active(void) { return active; }
s32 TagTeam_Count(void) { return N; }
s32 TagTeam_Team(s32 i) { return teams[i]; }
s32 TagTeam_Target(s32 i) { return targets[i]; }
s32 TagTeam_IsEnemy(s32 a, s32 b) { return teams[a] != teams[b]; }
s32 TagTeam_InputPlayer(s32 i) { return players[i]; }
s32 TagTeam_SetChaseTarget(s32 a, s32 t) { if (!TagTeam_IsEnemy(a, t)) return 0; targets[a] = t; return 1; }
s32 TagFusion_Hidden(s32 i) { return hidden[i]; }
s32 TagChallenge_Hidden(s32 i) { (void)i; return 0; }
int TagLobby_Hidden(int i) { (void)i; return 0; }
int TagLobby_Practice(void) { return practice; }
s32 TagSession_Mode(void) { return mode; }
s32 TagAttack_Active(void) { return attackActive; }
s32 TagAttack_MeterFullTicks(void) { return fullTicks; }
s32 TagAttack_MeterTicks(s32 i) { return meters[i]; }
void TagAttack_SetMeterTicks(s32 i, s32 t) { meters[i] = t; }
int Port_TagOption(int option) { return option >= 0 && option < TAG_OPT_COUNT ? values[option] : 0; }
s32 Port_TagAttackTest(void) { return 0; }
void Port_TagAttackTrace(s32 e, s32 a, s32 b, s32 c, s32 d) { (void)a; (void)b; (void)c; (void)d; if (e >= 0 && e < 8000) traces[e]++; }
void TagChase_TestTick(void) {}
BattleWork *Battle_GetWork(void) { return &work; }
s32 BtlSeq_IsFighting(void) { return 1; }

static Vec4 *pos(s32 i) { return &((BtlMovePose *)&fighters[i].pose)->pos; }
static void at(s32 i, f32 x, f32 z) { pos(i)->x = x; pos(i)->y = 0; pos(i)->z = z; pos(i)->w = 1; }
/* Two teams of three: 0 (a player, pad 0), 2 and 4 on team 0; 1, 3 and 5 on team 1; everyone CPU but 0. The opener 0
   in its homing strike at the enemy 1, the partner 2 standing 400 units away, the others far off. */
static void setup(void) {
    s32 i;
    memset(fighters, 0, sizeof(fighters));
    memset(objs, 0, sizeof(objs));
    memset(flags, 0, sizeof(flags)); memset(hidden, 0, sizeof(hidden)); memset(nRequests, 0, sizeof(nRequests));
    memset(anims, 0, sizeof(anims)); memset(places, 0, sizeof(places)); memset(nSounds, 0, sizeof(nSounds));
    memset(traces, 0, sizeof(traces)); memset(gPad, 0, sizeof(gPad));
    blasts = landings = bursts = 0;
    active = 1; attackActive = netActive = practice = mode = 0; work.flags = 0;
    for (i = 0; i < TAG_OPT_COUNT; i++) values[i] = tagOptionInfo[i].initial;
    values[TAG_OPT_TAG_ATTACKS] = 1;
    for (i = 0; i < N; i++) {
        teams[i] = i & 1;
        players[i] = i == 0 ? 0 : -1;
        fighters[i].injectOn = i != 0;
        fighters[i].curMember = 0;
        fighters[i].members[0].gauge.health = fighters[i].members[0].gauge.healthMax = 40000;
        fighters[i].members[0].cpuLevel = 30;
        fighters[i].action = 0x0B;
        objs[i].body.cur = &spheres[i][0]; objs[i].body.prev = &spheres[i][1];
        targets[i] = i & 1 ? 0 : 1;
        heights[i] = 300;
        meters[i] = fullTicks;
        at(i, 3000.0f + 500 * i, 3000.0f);
    }
    at(1, 0, 0); at(0, 0, 60); at(2, 400, 0);
    fighters[0].action = 0x6F;
    TagChase_Reset();
}
static void update(void) { TagChase_Update(); }
static void press(s32 player, u32 buttons) { gPad[player].held = buttons; update(); gPad[player].held = 0; }
/* the enemy is blown away (the launch update) */
static void launch(void) { update(); fighters[1].action = 0xD5; update(); }
/* the fighter's blow connects on this update */
static void connect(s32 i) { flags[i] = 1; update(); flags[i] = 0; }
static s32 last_request(s32 i) { return nRequests[i] ? requests[i][nRequests[i] - 1] : -1; }

static void catalogue(void) {
    static const struct { int id; const char *key, *label; int min, max, initial; } rows[] = {
        {TAG_OPT_TAG_CHASE, "tag_chase", "Team Chase", 0, 1, 1},
        {TAG_OPT_TAG_CHASE_LINKS, "tag_chase_links", "Team Chase: Chases Before the Finisher", 1, 8, 3},
        {TAG_OPT_TAG_CHASE_METER, "tag_chase_meter", "Team Chase: Tag Meter", 0, 2, 2},
        {TAG_OPT_TAG_CHASE_LARGE_HUD, "tag_chase_large_hud", "Team Chase: Larger Center Prompt", 0, 1, 0}};
    int k, i, prevPage = -1, n = 0;
    /* four new stable ids appended after CPU Tag Attacks: every older id keeps its number */
    CHECK(!strcmp(tagOptionGroups[13], "Tag Attacks"));
    CHECK(TAG_OPT_TAG_CHASE == TAG_OPT_TAG_ATTACK_CPU + 1 && TAG_OPT_TAG_CHASE_LARGE_HUD + 1 == TAG_OPT_ACTIVE_RAGDOLLS);
    for (k = 0; k < 4; k++) {
        const TagOptionInfo *o = &tagOptionInfo[rows[k].id];
        CHECK(rows[k].id == TAG_OPT_TAG_CHASE + k);
        CHECK(!strcmp(o->key, rows[k].key) && !strcmp(o->label, rows[k].label));
        CHECK(o->group == 13 && o->min == rows[k].min && o->max == rows[k].max && o->step == 1 && o->initial == rows[k].initial);
        CHECK(o->help[0] && strlen(o->help) < 120);   /* one line of the settings page's help */
        CHECK(TagOption_Shown(rows[k].id, 0) && TagOption_Shown(rows[k].id, 1));
        /* the prompt's size is the viewer's own; the rules are the host's in a room */
        CHECK(TagOption_IsPresentation(rows[k].id) == (rows[k].id == TAG_OPT_TAG_CHASE_LARGE_HUD));
        for (i = 0; i < TAG_OPT_COUNT; i++) if (i != rows[k].id) CHECK(strcmp(tagOptionInfo[i].key, rows[k].key) != 0);
    }
    /* listed at the end of the Tag Attacks page, in this order */
    for (k = 0; k < TAG_OPT_COUNT; k++) {
        int id = TagOption_ListId(k);
        if (tagOptionInfo[id].group != 13) continue;
        if (id >= TAG_OPT_TAG_CHASE) { CHECK(id == TAG_OPT_TAG_CHASE + n); n++; }
        else CHECK(n == 0);
        prevPage = id;
    }
    CHECK(n == 4 && prevPage == TAG_OPT_TAG_CHASE_LARGE_HUD);
    /* the PCSX2 version's menu order of the meter rule: gain, no change, cost (the default) */
    values[TAG_OPT_TAG_CHASE_METER] = 0; CHECK(meter_mode() == MODE_GAIN);
    values[TAG_OPT_TAG_CHASE_METER] = 1; CHECK(meter_mode() == MODE_NONE);
    values[TAG_OPT_TAG_CHASE_METER] = 2; CHECK(meter_mode() == MODE_COST);
}

static void spanish(void) {
    static const char *rows[][2] = {
        {"Team Chase", "Persecución en equipo"},
        {"Team Chase: Chases Before the Finisher", "Persecución en equipo: golpes antes del remate"},
        {"Team Chase: Tag Meter", "Persecución en equipo: medidor"},
        {"Team Chase: Larger Center Prompt", "Persecución en equipo: aviso central grande"},
        {"Each chase fills it (8 %)", "Cada golpe lo llena (8 %)"}, {"No change", "Sin cambios"},
        {"A chase costs 25 %", "Una persecución cuesta el 25 %"},
        {"CROSS: CHASE", "CRUZ: PERSEGUIR"}, {"TRIANGLE: TEAM FINISH", "TRIANGULO: REMATE EN EQUIPO"}};
    enum { R = sizeof(rows) / sizeof(rows[0]) };
    char line[2048];
    int found[R + 4] = {0}, i;
    FILE *f = fopen("port/translations/tag/es.tsv", "rb");
    CHECK(f != NULL);
    if (!f) return;
    while (fgets(line, sizeof(line), f)) {
        char *tab = strchr(line, '\t'), *end;
        if (!tab) continue;
        *tab++ = 0;
        for (end = tab + strlen(tab); end > tab && (end[-1] == '\n' || end[-1] == '\r'); ) *--end = 0;
        for (i = 0; i < R; i++) if (!strcmp(line, rows[i][0]) && !strcmp(tab, rows[i][1])) found[i]++;
        for (i = 0; i < 4; i++) if (!strcmp(line, tagOptionInfo[TAG_OPT_TAG_CHASE + i].help) && *tab) found[R + i]++;
    }
    fclose(f);
    for (i = 0; i < R + 4; i++) CHECK(found[i] == 1);
}

/* Who opens a chain, and when not. */
static void opening(void) {
    s32 i, opened, tries;
    setup();
    launch();
    CHECK(TagChase_Running() && ch.victim == 1 && ch.opener == 0 && ch.partner == 2);
    CHECK(TagChase_Participant(0) && TagChase_Participant(1) && TagChase_Participant(2));
    CHECK(!TagChase_Participant(3) && !TagChase_Participant(-1));
    CHECK(ch.turn == 2 && ch.other == 0 && ch.state == ST_TURN && ch.ticks == WINDOW_FIRST && ch.cpuWait == CPU_FIRST_DELAY);
    /* A chase costs 25 % (the default): the opener pays a quarter of a full meter */
    CHECK(meters[0] == fullTicks - fullTicks / 4 && meters[2] == fullTicks);
    /* a launch from a launch is not a new one; no second chain while one runs */
    update(); CHECK(counts[K_LAUNCHES] == 1 && counts[K_OPENED] == 1);
    /* not enough meter: no chain */
    setup(); meters[0] = fullTicks / 4 - 1; launch();
    CHECK(!TagChase_Running() && counts[K_NO_METER] == 1 && meters[0] == fullTicks / 4 - 1);
    /* no change / each chase fills it: nothing is paid */
    setup(); values[TAG_OPT_TAG_CHASE_METER] = 1; meters[0] = 0; launch(); CHECK(TagChase_Running() && meters[0] == 0);
    setup(); values[TAG_OPT_TAG_CHASE_METER] = 0; meters[0] = 0; launch(); CHECK(TagChase_Running() && meters[0] == 0);
    /* the opener must target the enemy from a melee attack */
    setup(); fighters[0].action = 0xAE; launch(); CHECK(!TagChase_Running() && counts[K_NO_OPENER] == 1);
    setup(); targets[0] = 3; launch(); CHECK(!TagChase_Running());
    /* the partner: within 1500 units of the enemy, alive, free (a CPU standing .. charging) */
    setup(); at(2, 1600, 0); launch(); CHECK(!TagChase_Running() && counts[K_NO_PARTNER] == 1);
    setup(); fighters[2].action = 0x44; launch(); CHECK(!TagChase_Running());
    setup(); fighters[2].members[0].gauge.health = 0; launch(); CHECK(!TagChase_Running());
    setup(); hidden[2] = 1; launch(); CHECK(!TagChase_Running());
    /* the nearest free teammate is the partner */
    setup(); at(4, 100, 0); launch(); CHECK(ch.partner == 4);
    /* a player partner must not be hit and must target that enemy */
    setup(); players[2] = 1; fighters[2].injectOn = 0; fighters[2].action = 0x50; targets[2] = 1; launch(); CHECK(ch.partner == 2);
    setup(); players[2] = 1; fighters[2].injectOn = 0; targets[2] = 3; launch(); CHECK(!TagChase_Running());
    setup(); players[2] = 1; fighters[2].injectOn = 0; fighters[2].action = 0xBD; launch(); CHECK(!TagChase_Running());
    /* every launch reaction opens one (0xD5, 0xD6, 0xDF), nothing else does */
    for (i = 0; i < 3; i++) {
        setup(); update(); fighters[1].action = i == 0 ? 0xD5 : i == 1 ? 0xD6 : 0xDF; update(); CHECK(TagChase_Running());
    }
    setup(); update(); fighters[1].action = 0xBD; update(); CHECK(!TagChase_Running());
    /* off: the switch, tag attacks off, a Free-for-all, practice, paused, a tag attack running */
    setup(); values[TAG_OPT_TAG_CHASE] = 0; launch(); CHECK(!TagChase_Running());
    setup(); values[TAG_OPT_TAG_ATTACKS] = 0; launch(); CHECK(!TagChase_Running());
    setup(); mode = TAG_MODE_FREE_FOR_ALL; launch(); CHECK(!TagChase_Running());
    /* The remote teammate at the last input slot takes the first turn. Their menu cannot answer it. */
    setup(); netActive = 1; values[TAG_OPT_TAG_ATTACK_CPU] = 2;
    players[2] = PAD_COUNT - 1; fighters[2].injectOn = 0;
    TagChase_Reset(); launch(); CHECK(ch.state == ST_TURN && ch.turn == 2);
    work.flags = BATTLE_FLAG_PAUSE_MENU;
    press(PAD_COUNT - 1, PAD_CROSS); CHECK(ch.state == ST_TURN);
    work.flags = 0;
    press(PAD_COUNT - 1, PAD_CROSS); CHECK(ch.state == ST_DASH);
    { unsigned long long initial;
      TagChase_Reset(); initial = TagChase_Digest(0);
      update(); CHECK(TagChase_Digest(0) != initial);
      TagChase_Reset(); CHECK(TagChase_Digest(0) == initial); }
    setup(); netActive = practice = 1; launch(); CHECK(!TagChase_Running());
    setup(); practice = 1; launch(); CHECK(!TagChase_Running());
    setup(); attackActive = 1; launch(); CHECK(!TagChase_Running());
    setup(); work.flags = BATTLE_FLAG_PAUSE; launch(); CHECK(!TagChase_Running());
    /* a CPU's launch: a CPU partner answers by its level, 40 % + 2 % a level (level 30: always) */
    setup(); fighters[0].injectOn = 1; players[0] = -1; launch(); CHECK(TagChase_Running());
    opened = tries = 0;
    for (i = 0; i < 400; i++) {
        setup(); fighters[0].injectOn = 1; players[0] = -1; fighters[2].members[0].cpuLevel = 0;
        rng = i * 7919 + 1;
        launch(); opened += TagChase_Running(); tries++;
    }
    CHECK(opened > tries * 30 / 100 && opened < tries * 50 / 100);
    /* a player's launch: a CPU partner always answers */
    setup(); fighters[2].members[0].cpuLevel = 0;
    opened = 0;
    for (i = 0; i < 50; i++) { setup(); fighters[2].members[0].cpuLevel = 0; rng = i * 31 + 5; launch(); opened += TagChase_Running(); }
    CHECK(opened == 50);
    /* 1.5 s of rest after a chain */
    setup(); launch(); fighters[1].action = 0x0B;
    for (i = 0; i < GROUND_GRACE + 1; i++) update();
    CHECK(!TagChase_Running() && ch.reason == END_ESCAPED && ch.cooldown == COOLDOWN);
    fighters[1].action = 0xD5; fighters[0].action = 0x6F; update();
    CHECK(!TagChase_Running());
}

/* A CPU's turn: its reaction time, the game's homing dash (started in its flying animation), carried along the line
   to the enemy, then the homing strike with the Dragon Homing counter; its landing by the game's flag. */
static void cpu_turn(void) {
    s32 i, before;
    f32 d0, d1;
    setup(); launch();
    update(); update();
    CHECK(ch.state == ST_TURN && nRequests[2] == 0);
    update();   /* the third update after the launch: he goes */
    CHECK(ch.state == ST_DASH && last_request(2) == DASH_ACT && targets[2] == 1);
    d0 = dist(2, 1);
    update();
    d1 = dist(2, 1);
    CHECK(anims[2] == 1 && fabsf(d0 - d1 - CARRY) < 0.01f && fighters[2].unkD68 == 1);
    update(); CHECK(anims[2] == 1);   /* the flying animation once a dash */
    for (i = 0; i < 40 && ch.state == ST_DASH; i++) update();
    /* the carry stops 45 units off; inside 60 the strike (0x6F: the enemy is 300 above the ground) */
    CHECK(ch.state == ST_STRIKE && ch.want == 0x6F && ch.kind == 0 && last_request(2) == 0x6F);
    CHECK(dist(2, 1) >= CARRY_STOP - 0.01f && dist(2, 1) <= REACH);
    CHECK(fighters[2].unkD68 == 0);   /* a CPU's blow asked for without its camera cut */
    update(); CHECK(fighters[2].unkD68 == 1);
    /* the strike's carry keeps the 45 units */
    CHECK(dist(2, 1) >= CARRY_STOP - 0.01f);
    /* not landed without the game's flag; landed with it: the player's turn, a 0.8 s window */
    fighters[1].action = 0xD5;
    update(); CHECK(ch.state == ST_STRIKE);
    before = ch.links;
    connect(2);
    CHECK(ch.links == before + 1 && ch.turn == 0 && ch.other == 2 && ch.state == ST_TURN && ch.ticks == WINDOW);
    CHECK(counts[K_BY_FLAG] == 1 && counts[K_LANDED] == 1);
    /* a low enemy: the knock-up instead */
    setup(); heights[1] = 50; at(2, 30, 30); launch(); update(); update(); update();
    CHECK(ch.state == ST_STRIKE && ch.want == LOW_STRIKE);
}

/* A player's turn: the prompt, its window, Cross; the early press; Cross and Triangle kept from the game. */
static void player_turn(void) {
    s32 i, info[4];
    setup(); launch();
    /* the partner (CPU) chases first: the player sees "CROSS: CHASE" with a full bar while it does */
    TagChase_HudInfo(0, info); CHECK(info[0] == 0);   /* nothing during the CPU's reaction time */
    update(); update(); update();
    TagChase_HudInfo(0, info); CHECK(info[0] == 1 && info[1] == WINDOW && info[2] == WINDOW);
    TagChase_HudInfo(2, info); CHECK(info[0] == 0);   /* never for a CPU */
    CHECK(TagChase_InputMask(0) == (PAD_CROSS | PAD_TRIANGLE) && TagChase_InputMask(2) == (PAD_CROSS | PAD_TRIANGLE));
    CHECK(TagChase_InputMask(4) == 0);
    while (ch.state == ST_DASH) update();
    fighters[1].action = 0xD5;
    connect(2);
    CHECK(ch.turn == 0 && ch.state == ST_TURN);
    /* the window drains */
    update();
    TagChase_HudInfo(0, info); CHECK(info[0] == 1 && info[1] == WINDOW - 1 && info[2] == WINDOW);
    /* Cross: his dash (the player 400 units off) */
    at(0, 0, 400);
    gPad[0].held = PAD_CROSS; update(); gPad[0].held = 0;
    CHECK(ch.state == ST_DASH && last_request(0) == DASH_ACT && fighters[0].unkD68 == 0);
    update(); CHECK(fighters[0].unkD68 == 1 && anims[0] == 1);
    /* a player's blow is asked for with its camera cut (the counter at 1) */
    while (ch.state == ST_DASH) update();
    CHECK(ch.state == ST_STRIKE && fighters[0].unkD68 == 1);
    /* a missed window ends the chain: 24 updates of window, the 25th ends it */
    setup(); launch(); update(); update(); update();
    while (ch.state == ST_DASH) update();
    fighters[1].action = 0xD5; connect(2);
    for (i = 0; i < WINDOW; i++) { update(); CHECK(TagChase_Running()); }
    update(); CHECK(!TagChase_Running() && ch.reason == END_MISSED);
    /* Triangle is not the chase button */
    setup(); launch(); update(); update(); update();
    while (ch.state == ST_DASH) update();
    fighters[1].action = 0xD5; connect(2);
    press(0, PAD_TRIANGLE); CHECK(ch.state == ST_TURN);
    press(0, PAD_CROSS); CHECK(ch.state != ST_TURN);
    /* the early press: Cross while his teammate chases; his turn then goes at once */
    setup(); launch(); update(); update(); update();
    CHECK(ch.state == ST_DASH);
    press(0, PAD_CROSS);
    CHECK(ch.early & BIT(0));
    TagChase_HudInfo(0, info); CHECK(info[0] == 0);
    while (ch.state == ST_DASH) update();
    fighters[1].action = 0xD5; connect(2);
    CHECK(ch.turn == 0 && ch.state == ST_TURN);
    update(); CHECK(ch.state != ST_TURN);
}

/* The early step of a CPU that chases next: it dashes along to 170 units. */
static void follow_along(void) {
    s32 i;
    setup(); fighters[0].injectOn = 1; players[0] = -1; at(0, 0, 900); fighters[0].action = 0x6F;
    launch();
    fighters[0].action = 0x0B;
    update(); update(); update();
    CHECK(ch.turn == 2 && ch.state == ST_DASH);
    update();
    CHECK(ch.early & BIT(0));
    CHECK(last_request(0) == DASH_ACT && ch.earlyReq == 1);
    for (i = 0; i < 30; i++) update();
    CHECK(dist(0, 1) >= STANDOFF - 0.01f && dist(0, 1) < 900);
}

/* A whole chain of 3 chases (partner, opener, partner) and the finisher: the opener knocks the enemy up, the partner
   spikes it down; the burst, the crash, the end; the meter rule "each chase fills it". */
static void whole_chain(void) {
    s32 k, i, chaser[8], n = 0, setupBy = -1, spikeBy = -1;
    setup(); values[TAG_OPT_TAG_CHASE_METER] = 0; meters[0] = meters[2] = 0;
    launch();
    for (k = 0; k < 400 && TagChase_Running(); k++) {
        s32 info[4];
        TagChase_HudInfo(0, info);
        if (info[0] && ch.turn == 0 && ch.state == ST_TURN) {
            CHECK(info[0] == (ch.links < 3 ? 1 : 2));
            press(0, info[0] == 1 ? PAD_CROSS : PAD_TRIANGLE);
            continue;
        }
        if (ch.state == ST_STRIKE) {
            if (ch.fin == 0 && n == ch.links) chaser[n++] = ch.turn;
            if (ch.fin == 1) setupBy = ch.turn;
            if (ch.fin == 2) spikeBy = ch.turn;
            fighters[1].action = 0xD5;
            connect(ch.turn);
            continue;
        }
        if (ch.state == ST_CRASH) { fighters[1].action = 0xD8; update(); continue; }
        update();
    }
    CHECK(!TagChase_Running() && ch.reason == END_FINISHED);
    CHECK(n == 3 && chaser[0] == 2 && chaser[1] == 0 && chaser[2] == 2);
    /* after 3 chases the turn is the opener's: the partner sets up (0x6D), the opener spikes (0x6E) */
    CHECK(setupBy == 2 && spikeBy == 0);
    for (i = 0; i < nRequests[2]; i++) if (requests[2][i] == FIN_SETUP) break;
    CHECK(i < nRequests[2]);
    for (i = 0; i < nRequests[0]; i++) if (requests[0][i] == FIN_SPIKE) break;
    CHECK(i < nRequests[0]);
    /* the game's blast and explosion on the enemy, then its crash: landing dust, dust burst, the heavy landing */
    CHECK(blasts == 1 && landings == 1 && bursts == 1);
    CHECK(nSounds[1] == 2 && sounds[1][0] == 71 && sounds[1][1] == 0x25);
    /* each chase that landed added 8 % to its chaser's meter: the partner two, the opener one */
    CHECK(meters[2] == 2 * ((fullTicks * GAIN_Q16) >> 16) && meters[0] == (fullTicks * GAIN_Q16) >> 16);
    CHECK(counts[K_FIN_SET] == 1 && counts[K_FIN_LANDED] == 1 && counts[K_CRASH] == 1);
    /* Chases Before the Finisher 1: the opener's turn is the finisher at once (the partner chased once) */
    setup(); values[TAG_OPT_TAG_CHASE_LINKS] = 1; launch();
    update(); update(); update();
    while (ch.state == ST_DASH) update();
    fighters[1].action = 0xD5; connect(2);
    { s32 info[4]; TagChase_HudInfo(0, info); CHECK(info[0] == 2); }
    press(0, PAD_TRIANGLE);
    CHECK(ch.fin == 1 && ch.turn == 2 && ch.other == 0);
}

/* Fallbacks and ends: too far (vanishing strike), a dash that never starts, a strike that misses (two retries),
   the chaser hit, the enemy on the ground, a tag attack. */
static void ends(void) {
    s32 i;
    /* farther than 1500: the vanishing strike (0x5B, then 0x5A on the next link) */
    setup(); at(2, 1400, 0); launch(); at(1, -200, 0); update(); update(); update();
    CHECK(ch.state == ST_STRIKE && ch.kind == 1 && ch.want == 0x5B);
    fighters[1].action = 0xD5; connect(2);
    CHECK(ch.links == 1);
    /* a dash that never starts: after 4 updates the vanishing strike */
    setup(); launch(); update(); update(); update();
    CHECK(ch.state == ST_DASH);
    fighters[2].action = 0x0B;
    for (i = 0; i < DASH_GRACE - 1; i++) { update(); fighters[2].action = 0x0B; CHECK(ch.state == ST_DASH); }
    update();
    CHECK(ch.state == ST_STRIKE && ch.kind == 1 && counts[K_FALLBACK] == 1);
    /* a homing strike that never connects: two more tries, then the chain ends */
    setup(); at(2, 50, 0); launch(); update(); update(); update();
    CHECK(ch.state == ST_STRIKE && ch.kind == 0);
    for (i = 0; i < 200 && TagChase_Running(); i++) {
        fighters[1].action = 0xD5;
        if (ch.state == ST_STRIKE && ch.kind == 1) break;
        update();
    }
    CHECK(!TagChase_Running() && ch.reason == END_BLOW && counts[K_RETRIED] == RETRIES);
    /* the chaser is hit */
    setup(); launch(); update(); update(); update();
    fighters[2].action = 0xC0; update();
    CHECK(!TagChase_Running() && ch.reason == END_BUSY);
    /* the enemy on the ground for more than 4 updates */
    setup(); launch(); fighters[1].action = 0xD8;
    for (i = 0; i < GROUND_GRACE; i++) { update(); CHECK(TagChase_Running()); }
    update(); CHECK(!TagChase_Running() && ch.reason == END_LANDED);
    /* a ground action for an update or two is passed through */
    setup(); launch(); fighters[1].action = 0xD8; update(); update(); fighters[1].action = 0xD5; update();
    CHECK(TagChase_Running() && ch.grounded == 0);
    /* a tag attack starts: the chain gives way */
    setup(); launch(); attackActive = 1; update();
    CHECK(!TagChase_Running() && ch.reason == END_GONE);
    CHECK(!TagChase_Participant(0) && !TagChase_Participant(1) && !TagChase_Participant(2));
    /* the switch turned off mid-chain */
    setup(); launch(); values[TAG_OPT_TAG_CHASE] = 0; update();
    CHECK(!TagChase_Running() && TagChase_InputMask(0) == 0);
    /* a hidden fighter (a fusion's partner) */
    setup(); launch(); hidden[2] = 1; update();
    CHECK(!TagChase_Running() && ch.reason == END_GONE);
}

int main(void) {
    catalogue();
    spanish();
    opening();
    cpu_turn();
    player_turn();
    follow_along();
    whole_chain();
    ends();
    printf("tag chase: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}

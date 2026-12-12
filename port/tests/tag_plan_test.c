/* Tag attack plans: the compiled tables (port/tools/tag_plan_compile.py) and
   the pure evaluation in src/battle/tag_plan.c, on the host.
     python port/tools/tag_plan_compile.py --check &&
     gcc -std=c11 -Wall -Wextra -Iinclude -Isrc/battle -o tag_plan_test port/tests/tag_plan_test.c -lm && ./tag_plan_test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../src/battle/tag_plan.c"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static int near(float a, float b, float e) { return fabsf(a - b) <= e; }

static void tables(void) {
    int i, r, k;
    CHECK(TagPlan_Count() >= 8);
    for (i = 0; i < 4; i++) CHECK(tagPlanGeneral[i] >= 0 && tagPlanGeneral[i] < TagPlan_Count());
    CHECK(!strcmp(tagPlans[tagPlanGeneral[0]].name, "two_ki"));
    CHECK(!strcmp(tagPlans[tagPlanGeneral[1]].name, "two_melee"));
    for (i = 0; i < TagPlan_PairCount(); i++) {
        const TagPlanPair *p = &tagPlanPairs[i];
        CHECK(p->planLead >= 0 && p->planLead < TagPlan_Count() && p->planPartner >= 0 && p->planPartner < TagPlan_Count());
        CHECK(p->lead[0] >= 0 && (p->partner[0] >= 0 || p->partner[0] == -2));
    }
    for (i = 0; i < TagPlan_Count(); i++) {
        const TagPlan *p = &tagPlans[i];
        int total = TagPlan_DamageTotal(p);
        CHECK(total >= 9999 && total <= 10001);
        CHECK(p->frames > 0 && p->frames <= 1800 && p->cams > 0);
        for (r = 0; r < TAG_ROLES; r++) {
            const TagPlanActor *a = &p->actor[r];
            CHECK(a->segs > 0 && a->keys > 0);
            for (k = 1; k < a->segs; k++) CHECK(a->seg[k].t0 == a->seg[k - 1].t0 + a->seg[k - 1].duration);
            for (k = 1; k < a->keys; k++) CHECK(a->key[k].t >= a->key[k - 1].t);
            for (k = 0; k < a->segs; k++) {
                const TagPlanSeg *s = &a->seg[k];
                CHECK(s->duration > 0 && s->contacts >= 0 && s->contacts <= 8);
                if (s->flags & TAG_SEG_FIT) CHECK(s->contacts > 0);
                CHECK(s->source >= TAG_SRC_BANK && s->source <= TAG_SRC_NELSON && s->srcHits >= 0 && s->srcHits <= 4);
                CHECK(s->limbs >= 0 && (!s->limbs || s->limb));
                if (s->source == TAG_SRC_HOLD) CHECK((s->anim >= 1100 && s->anim <= 1104) || (s->anim >= 1110 && s->anim <= 1114));
                if (s->source == TAG_SRC_NELSON) CHECK(s->anim == 1200 || s->anim == 1210);
            }
        }
        for (k = 1; k < p->cams; k++) CHECK(p->cam[k].t >= p->cam[k - 1].t);
        for (k = 1; k < p->cues; k++) CHECK(p->cue[k].t >= p->cue[k - 1].t);
        for (k = 0; k < p->cues; k++) {
            const TagPlanCue *c = &p->cue[k];
            CHECK((c->type >= TAG_CUE_HIT && c->type <= TAG_CUE_SWAP) || c->type == TAG_CUE_CHARGE);
            if (c->type == TAG_CUE_CHARGE) CHECK(c->role >= 0 && c->t < c->t1 + ((c->flags & 1) ? 1 : 0) && c->peak > 0.0f &&
                                                 c->radius > 0.0f && c->fire >= 0 && c->fire <= 200);
            if (c->type == TAG_CUE_NELSON) CHECK(c->role >= 0 && c->role2 >= 0 && c->t < c->t1);
            if (c->type == TAG_CUE_ATTACH) CHECK(c->role >= 0 && c->role2 >= 0 && c->t < c->t1);
            if (c->type == TAG_CUE_SPHERE) CHECK(c->strength >= 1.0f && c->strength <= 4.0f);
            if (c->type == TAG_CUE_WEAPON) CHECK(c->role >= 0 && c->t < c->t1);
            if (c->type == TAG_CUE_BEAM) CHECK(c->mode <= TAG_MUZZLE_TIPS_LEFT);
            if (c->type == TAG_CUE_SPHERE) CHECK(c->paths > 0 && c->path && c->scales > 0 && c->t < c->t1);
            if (c->type == TAG_CUE_LOOK) CHECK(c->role >= 0 && c->t < c->t1);
            if (c->type == TAG_CUE_BEAM) CHECK(c->charge <= c->fire && c->fire < c->stop && c->role >= 0);
            if (c->type == TAG_CUE_HIT) CHECK(c->role >= 0 && c->role2 >= 0);
            CHECK(c->t <= p->frames);
        }
    }
    {
        int foundRelay = 0, foundGotenks = 0, foundFinal = 0, foundBlue = 0;
        for (i = 0; i < TagPlan_Count(); i++) {
            int blue = !strcmp(tagPlans[i].name, "bt4_blue_galick_kamehameha");
            if (blue || !strcmp(tagPlans[i].name, "final_kamehameha")) {
                /* the regular pair's partner (Vegeta) waits for the fire with a lent pack, in gold from the power-up
                   flash on; the Blue pair keeps its lent pack's charge and its cyan flash */
                int k, lent = 0, flash = 0;
                for (k = 0; k < tagPlans[i].cues; k++) {
                    const TagPlanCue *c = &tagPlans[i].cue[k];
                    if (c->type == TAG_CUE_BEAM && (c->flags & 8)) lent += c->role == TAG_ROLE_PARTNER ? 1 : 10;
                    if (c->type == TAG_CUE_FLASH && c->t == 68)
                        flash = blue ? c->rgb[0] == 150 && c->rgb[1] == 210 && c->rgb[2] == 255 && c->frames == 4
                                     : c->rgb[0] == 255 && c->rgb[1] == 225 && c->rgb[2] == 140 && c->frames == 4;
                }
                CHECK(lent == (blue ? 0 : 1) && flash);
                if (blue) foundBlue = 1; else foundFinal = 1;
            }
            if (!strcmp(tagPlans[i].name, "ssg_relay")) { CHECK(tagPlans[i].bt4 == 1); foundRelay = 1; }
            if (!strcmp(tagPlans[i].name, "gotenks_fusion")) {
                float p0[3], r0[3], p1[3], r1[3];
                int fl = 0;
                CHECK(tagPlans[i].fusionChara == 49);
                TagPlan_RootAt(&tagPlans[i].actor[TAG_ROLE_LEAD], 328.0f, p0, r0, &fl);
                TagPlan_RootAt(&tagPlans[i].actor[TAG_ROLE_LEAD], 334.0f, p1, r1, &fl);
                /* no back-flip: level, cut to a hover over the defusion point at t=328 */
                CHECK(near(r0[1], 0.0f, 0.5f) && near(p0[0], 20.15f, 0.1f) && near(p0[1], -8.7f, 0.1f));
                CHECK(near(p1[0], 22.22f, 0.1f)); /* cut jump to Goten landing at t=334 */
                foundGotenks = 1;
            }
        }
        CHECK(foundRelay && foundGotenks && foundFinal && foundBlue);
    }
}

/* A voice cue's possible lines: its own line and its technique calls. */
static int voice_lines(const TagPlanCue *c, int *out) {
    const unsigned char *v;
    int n = 0;
    if (c->id > 0) out[n++] = c->id;
    for (v = c->voice; v && v[0] && n < 32; v += 3) out[n++] = v[2];
    return n;
}

/* The plans' voice lines: character voice lines (a technique call only for the characters it is named for), one
   at a time (15 frames apart at least), one fighter's 45 frames apart and never the same line twice in a row (a
   fusion standing in for the lead is its own fighter). */
static void voices(void) {
    int i, k, j, m;
    for (i = 0; i < TagPlan_Count(); i++) {
        const TagPlan *p = &tagPlans[i];
        int lastT[TAG_ROLES + 1], lastN[TAG_ROLES + 1], lastLine[TAG_ROLES + 1][32], prev = -1000, swaps = 0, count = 0;
        for (k = 0; k <= TAG_ROLES; k++) { lastT[k] = -1000; lastN[k] = 0; }
        for (k = 0; k < p->cues; k++) {
            const TagPlanCue *c = &p->cue[k];
            const unsigned char *v;
            int line[32], n, who, same = 0;
            if (c->type == TAG_CUE_SWAP) swaps++;
            if (c->type != TAG_CUE_VOICE) continue;
            count++;
            CHECK(c->role >= 0 && (c->id == 0 || (c->id >= 40 && c->id <= 99 && (c->id < 83 || c->id > 92))));
            CHECK(c->id > 0 || c->voice);
            for (v = c->voice; v && v[0]; v += 3) CHECK((v[0] == 1 || v[0] == 2) && v[2] >= 83 && v[2] <= 92);
            CHECK(c->t - prev >= 15);
            prev = c->t;
            who = (c->role == TAG_ROLE_LEAD && (swaps & 1)) ? TAG_ROLES : c->role;
            n = voice_lines(c, line);
            CHECK(c->t - lastT[who] >= 45);
            for (j = 0; j < n; j++) for (m = 0; m < lastN[who]; m++) if (line[j] == lastLine[who][m]) same = 1;
            CHECK(!same);
            lastT[who] = c->t;
            lastN[who] = n;
            for (j = 0; j < n; j++) lastLine[who][j] = line[j];
        }
        CHECK(count >= 3);
    }
}

static void evaluation(void) {
    TagPlanSeg s;
    TagPlanClip clip = {34.0f, 1, {12.0f}};
    TagPlanFrame f;
    TagPlanKey keys[3];
    TagPlanActor a;
    float pos[3], rot[3], u, prev = -1;
    int floor, i;
    CHECK(near(TagPlan_Ease(0, TAG_EASE_SMOOTH), 0, 1e-6f) && near(TagPlan_Ease(1, TAG_EASE_OUT), 1, 1e-6f));
    CHECK(near(TagPlan_Ease(0.5f, TAG_EASE_SMOOTH), 0.5f, 1e-6f) && TagPlan_Ease(0.5f, TAG_EASE_OUT) > 0.5f &&
          TagPlan_Ease(0.5f, TAG_EASE_IN) < 0.5f && near(TagPlan_Ease(2, TAG_EASE_IN), 1, 1e-6f));
    /* contact warp: the clip's hit frame lands on contact_at, wind-up before, follow-through after */
    memset(&s, 0, sizeof(s));
    s.duration = 23; s.start.kind = 0; s.start.v = 0; s.end.kind = 1; s.contacts = 1; s.contact[0] = 7;
    CHECK(near(TagPlan_SourceFrame(&s, 0, &clip), 0, 1e-4f));
    CHECK(near(TagPlan_SourceFrame(&s, 7, &clip), 12, 1e-4f));
    CHECK(near(TagPlan_SourceFrame(&s, 23, &clip), 34, 1e-4f));
    CHECK(near(TagPlan_SourceFrame(&s, 3.5f, &clip), 6, 1e-4f));
    for (u = 0; u <= 23; u += 0.5f) { float v = TagPlan_SourceFrame(&s, u, &clip); CHECK(v >= prev); prev = v; }
    /* contact at 0 starts on the hit frame */
    s.contact[0] = 0;
    CHECK(near(TagPlan_SourceFrame(&s, 0, &clip), 12, 1e-4f));
    /* a clip without a hit event plays linearly */
    clip.hits = 0; s.contact[0] = 7;
    CHECK(near(TagPlan_SourceFrame(&s, 11.5f, &clip), 17, 1e-4f));
    /* frame names */
    clip.hits = 2; clip.hit[0] = 12; clip.hit[1] = 20;
    f.kind = 2; f.hit = 1; f.v = 8; CHECK(near(TagPlan_FrameRef(&f, &clip), 28, 1e-4f));
    f.v = 30; CHECK(near(TagPlan_FrameRef(&f, &clip), 34, 1e-4f));
    f.kind = 1; CHECK(near(TagPlan_FrameRef(&f, &clip), 34, 1e-4f));
    /* roots: ease, cut holds the previous key, floor flag */
    memset(keys, 0, sizeof(keys));
    keys[0].t = 0; keys[1].t = 10; keys[1].pos[2] = 10; keys[1].ease = TAG_EASE_LINEAR; keys[1].yaw = 90;
    keys[2].t = 20; keys[2].pos[2] = 50; keys[2].flags = TAG_KEY_CUT | TAG_KEY_FLOOR;
    a.seg = 0; a.segs = 0; a.key = keys; a.keys = 3; a.end = 20;
    TagPlan_RootAt(&a, 5, pos, rot, &floor); CHECK(near(pos[2], 5, 1e-4f) && near(rot[0], 45, 1e-4f) && !floor);
    TagPlan_RootAt(&a, 19.5f, pos, rot, &floor); CHECK(near(pos[2], 10, 1e-4f));
    TagPlan_RootAt(&a, 25, pos, rot, &floor); CHECK(near(pos[2], 50, 1e-4f) && floor);
    /* camera: a cut key has no blend weight */
    {
        const TagPlan *p = &tagPlans[tagPlanGeneral[0]];
        const TagPlanCam *ca, *cb;
        for (i = 1; i < p->cams; i++) if (p->cam[i].flags & TAG_CAM_CUT) {
            float w = TagPlan_CameraAt(p, (p->cam[i - 1].t + p->cam[i].t) * 0.5f, &ca, &cb);
            if (p->cam[i].t > p->cam[i - 1].t) CHECK(w == 0.0f && cb == &p->cam[i]);
            break;
        }
    }
    /* beam scale ramp */
    {
        TagPlanCue c;
        memset(&c, 0, sizeof(c));
        c.scales = 2; c.scale[0][0] = 100; c.scale[0][1] = 1; c.scale[1][0] = 200; c.scale[1][1] = 2;
        CHECK(near(TagPlan_BeamScale(&c, 150), 1.5f, 1e-5f) && near(TagPlan_BeamScale(&c, 50), 1, 1e-6f) &&
              near(TagPlan_BeamScale(&c, 300), 2, 1e-6f));
    }
    /* segments: the last one holds past its end */
    {
        const TagPlanActor *lead = &tagPlans[0].actor[TAG_ROLE_LEAD];
        int k = TagPlan_SegmentAt(lead, 1e6f, &u);
        CHECK(k == lead->segs - 1 && near(u, lead->seg[k].duration, 1e-3f));
        CHECK(TagPlan_SegmentAt(lead, 0, &u) == 0 && u == 0);
    }
}

int main(void) {
    tables();
    voices();
    evaluation();
    printf("%s: %d checks, %d failed, %d plans\n", failures ? "FAIL" : "OK", checks, failures, TagPlan_Count());
    return failures != 0;
}

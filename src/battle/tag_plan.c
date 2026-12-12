/* Tag attack plans: compiled tables and their pure evaluation (see tag_plan.h).
   Also built on the host by port/tests/tag_plan_test.c. */
#ifdef PORT
#include "common.h"
#endif
#include "battle/tag_plan.h"
#include "tag_plan_data.inc"

s32 TagPlan_Count(void) { return TAG_PLAN_COUNT; }
s32 TagPlan_PairCount(void) { return TAG_PLAN_PAIR_COUNT; }

f32 TagPlan_Ease(f32 u, s32 kind) {
    if (u < 0.0f) u = 0.0f;
    if (u > 1.0f) u = 1.0f;
    switch (kind) {
    case TAG_EASE_SMOOTH: return u * u * (3.0f - 2.0f * u);
    case TAG_EASE_OUT: { f32 v = 1.0f - u; return 1.0f - v * v * v; }
    case TAG_EASE_IN: return u * u * u;
    default: return u;
    }
}

s32 TagPlan_SegmentAt(const TagPlanActor *a, f32 t, f32 *u) {
    s32 i, k = 0;
    if (a->segs <= 0) { *u = 0.0f; return -1; }
    for (i = 0; i < a->segs; i++) if (t >= a->seg[i].t0) k = i;
    *u = t - a->seg[k].t0;
    if (*u > a->seg[k].duration) *u = a->seg[k].duration;
    if (*u < 0.0f) *u = 0.0f;
    return k;
}

static f32 clampf(f32 v, f32 lo, f32 hi) { return v < lo ? lo : v > hi ? hi : v; }

f32 TagPlan_FrameRef(const TagPlanFrame *f, const TagPlanClip *clip) {
    f32 v;
    if (f->kind == 1) return clip->length;
    if (f->kind == 2) {
        if (f->hit < clip->hits) v = clip->hit[(s32)f->hit] + f->v;
        else v = clip->length * 0.5f + f->v;   /* no such hit event: the clip's middle */
        return clampf(v, 0.0f, clip->length);
    }
    return clampf(f->v, 0.0f, clip->length);
}

f32 TagPlan_SourceFrame(const TagPlanSeg *s, f32 u, const TagPlanClip *clip) {
    f32 start = TagPlan_FrameRef(&s->start, clip), end = TagPlan_FrameRef(&s->end, clip);
    f32 xs[6], ys[6];
    s32 n = 0, i, k;
    u = clampf(u, 0.0f, (f32)s->duration);
    if (s->contacts > 0 && clip->hits > 0) {
        f32 lo = start < end ? start : end, hi = start < end ? end : start;
        xs[n] = 0.0f; ys[n] = start; n++;
        for (k = 0; k < s->contacts && k < clip->hits; k++) {
            f32 x = s->contact[k], y = clip->hit[k];
            if (y < lo || y > hi) break;       /* the hit is outside the played range: no warp from here */
            if (x <= xs[n - 1]) { xs[n - 1] = x; ys[n - 1] = y; }
            else { xs[n] = x; ys[n] = y; n++; }
        }
        if ((f32)s->duration <= xs[n - 1]) { xs[n - 1] = (f32)s->duration; ys[n - 1] = end; }
        else { xs[n] = (f32)s->duration; ys[n] = end; n++; }
        if (n >= 2) {
            if (u <= xs[0]) return ys[0];
            for (i = 1; i < n; i++) if (u <= xs[i]) {
                f32 w = (u - xs[i - 1]) / (xs[i] - xs[i - 1] > 1e-6f ? xs[i] - xs[i - 1] : 1e-6f);
                return ys[i - 1] + (ys[i] - ys[i - 1]) * w;
            }
            return ys[n - 1];
        }
    }
    return start + (end - start) * (u / (s->duration > 0 ? (f32)s->duration : 1.0f));
}

void TagPlan_RootAt(const TagPlanActor *a, f32 t, f32 *pos, f32 *rot, s32 *floor) {
    const TagPlanKey *ks = a->key, *ka, *kb;
    s32 i, n = a->keys;
    f32 u;
    if (n <= 0) { pos[0] = pos[1] = pos[2] = 0; rot[0] = rot[1] = rot[2] = 0; *floor = 0; return; }
    if (t <= ks[0].t || n == 1) { ka = kb = &ks[0]; u = 0.0f; }
    else if (t >= ks[n - 1].t) { ka = kb = &ks[n - 1]; u = 0.0f; }
    else {
        for (i = 0; i < n - 1 && !(ks[i].t <= t && t < ks[i + 1].t); i++) {}
        ka = &ks[i]; kb = &ks[i + 1];
        u = (kb->flags & TAG_KEY_CUT) ? 0.0f : TagPlan_Ease((t - ka->t) / (f32)(kb->t - ka->t), kb->ease);
    }
    for (i = 0; i < 3; i++) pos[i] = ka->pos[i] + (kb->pos[i] - ka->pos[i]) * u;
    rot[0] = ka->yaw + (kb->yaw - ka->yaw) * u;
    rot[1] = ka->pitch + (kb->pitch - ka->pitch) * u;
    rot[2] = ka->roll + (kb->roll - ka->roll) * u;
    /* "floor" holds while the key in force and the next one both sit on it (or the next is a cut). */
    *floor = (ka->flags & TAG_KEY_FLOOR) && (ka == kb || (kb->flags & (TAG_KEY_FLOOR | TAG_KEY_CUT)));
}

f32 TagPlan_CameraAt(const TagPlan *p, f32 t, const TagPlanCam **a, const TagPlanCam **b) {
    const TagPlanCam *ks = p->cam;
    s32 i, n = p->cams;
    if (n <= 0) { *a = *b = 0; return 0.0f; }
    if (t <= ks[0].t || n == 1) { *a = *b = &ks[0]; return 0.0f; }
    if (t >= ks[n - 1].t) { *a = *b = &ks[n - 1]; return 0.0f; }
    for (i = 0; i < n - 1 && !(ks[i].t <= t && t < ks[i + 1].t); i++) {}
    *a = &ks[i]; *b = &ks[i + 1];
    if (ks[i + 1].flags & TAG_CAM_CUT) return 0.0f;
    return TagPlan_Ease((t - ks[i].t) / (f32)(ks[i + 1].t - ks[i].t), ks[i + 1].ease);
}

f32 TagPlan_BeamScale(const TagPlanCue *c, f32 t) {
    s32 i, n = c->scales;
    if (n <= 0) return 1.0f;
    if (t <= c->scale[0][0] || n == 1) return c->scale[0][1];
    for (i = 1; i < n; i++) if (t <= c->scale[i][0]) {
        f32 span = c->scale[i][0] - c->scale[i - 1][0];
        f32 w = span > 0 ? (t - c->scale[i - 1][0]) / span : 1.0f;
        return c->scale[i - 1][1] + (c->scale[i][1] - c->scale[i - 1][1]) * w;
    }
    return c->scale[n - 1][1];
}

s32 TagPlan_DamageTotal(const TagPlan *p) {
    s32 i;
    f32 sum = 0.0f;
    for (i = 0; i < p->cues; i++)
        if (p->cue[i].type == TAG_CUE_HIT || p->cue[i].type == TAG_CUE_BURST) sum += p->cue[i].share;
    return (s32)(sum * 100.0f + 0.5f);
}

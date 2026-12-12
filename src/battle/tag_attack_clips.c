/* Tag attack clips that are not in a fighter's own motion table: clips of another character's bank (played
 * with the game's retarget rule: the donor's rest translation subtracted, the height ratio on y, the
 * fighter's own rest translation added), uncompressed motions of a donor's model package (Android 18's
 * helper poses), and the hold clips of the Goku + Piccolo special (the donor's matched clips 356 / 361
 * with the mod's authored full-nelson grip applied every frame). Everything is read from the game's own
 * files on first use and kept until the battle ends. */
#include "common.h"
#include "battle/bobj_a.h"
#include "battle/tag_plan.h"
#include "battle/tag_attack_clips.h"

extern void *memset(void *, s32, u32);
extern void *memcpy(void *, const void *, u32);
extern f32 sqrtf(f32);
extern void Bpe_Decode(void *src, void *dst, s32 *size);
extern void *Port_TagReadFile(s32 id, s32 *size);
extern void *Port_TagAlloc(s32 size);
extern void Port_TagFree(void *data);
extern s32 PortGame_Animation(s32), PortGame_Model(s32, s32, s32), PortGame_AnimationCapacity(void);
extern s32 PortGame_CheckAnimation(void *, s32);
extern void *PortGame_Metadata(s32, s32);
extern BobjPart *BtlObj_GetNode(BobjObj *, s32);

typedef struct HoldPose { f32 root[3]; f32 rot[33][4]; } TagHoldPose;
#include "tag_hold_data.inc"
#include "tag_nelson_data.inc"

#define FILES 8
#define SKELS 8
#define CLIPS 48
typedef struct File { s32 id, size; u8 *data; } File;
typedef struct Skel { s32 chara, ok; f32 height; u32 has[3]; f32 rest[BOBJ_NODE_MAX][3]; } Skel;
typedef struct Clip { s16 donor, source, id, pad; s32 size; u8 *data; } Clip;
static File files[FILES];
static Skel skels[SKELS];
static Clip clips[CLIPS];
static s32 fileNext, skelCount, clipCount;
static u8 *scratch;

void TagClips_RushRestore(void);
void TagClips_Reset(void) {
    s32 i;
    TagClips_RushRestore();
    for (i = 0; i < FILES; i++) Port_TagFree(files[i].data);
    for (i = 0; i < CLIPS; i++) Port_TagFree(clips[i].data);
    Port_TagFree(scratch);
    memset(files, 0, sizeof(files)); memset(clips, 0, sizeof(clips)); memset(skels, 0, sizeof(skels));
    fileNext = skelCount = clipCount = 0;
    scratch = 0;
}

static u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u16 rd16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static f32 rdf(const u8 *p) { u32 v = rd32(p); f32 f; memcpy(&f, &v, 4); return f; }

/* A game file by global id, kept (the oldest of eight is dropped). */
static u8 *file_of(s32 id, s32 *size) {
    s32 i;
    for (i = 0; i < FILES; i++) if (files[i].data && files[i].id == id) { *size = files[i].size; return files[i].data; }
    i = fileNext; fileNext = (fileNext + 1) % FILES;
    Port_TagFree(files[i].data);
    files[i].data = Port_TagReadFile(id, &files[i].size);
    files[i].id = id;
    *size = files[i].size;
    return files[i].data;
}
/* Entry `index` (1-based) of a package: count, then the entries' start offsets. */
static u8 *entry(u8 *pkg, s32 size, s32 index, s32 *len) {
    u32 count, start, end;
    if (!pkg || size < 8) return 0;
    count = rd32(pkg);
    if (count < 1 || count > 4096 || (s32)(4 * (count + 2)) > size || index < 1 || index > (s32)count) return 0;
    start = rd32(pkg + 4 * index) & ~3u; end = rd32(pkg + 4 * (index + 1)) & ~3u;
    if (start < 4 * (count + 2) || start > end || end > (u32)size) return 0;
    *len = (s32)(end - start);
    return pkg + start;
}

/* The donor's rest translations (the first record of each node) and height. */
static const Skel *skel_of(s32 chara) {
    s32 i, size, len, plen;
    u8 *pkg, *geo, *par;
    Skel *s;
    u32 off, count;
    for (i = 0; i < skelCount; i++) if (skels[i].chara == chara) return skels[i].ok ? &skels[i] : 0;
    if (skelCount >= SKELS) return 0;
    s = &skels[skelCount++];
    memset(s, 0, sizeof(*s));
    s->chara = chara;
    pkg = file_of(PortGame_Model(chara, 0, 0), &size);
    geo = entry(pkg, size, 3, &len);
    if (!geo || len < 144 || geo[0] != 'p' || geo[1] != 'm' || geo[2] != 'd' || geo[3] != 'l') return 0;
    if (PortGame_IsBT4()) {
        u8 *meta = PortGame_Metadata(chara, 0);
        par = meta ? entry(meta, 1 << 24, 2, &plen) : 0;   /* the metadata package checks its own bounds */
    } else par = entry(pkg, size, 18, &plen);
    if (!par || plen < 8) return 0;
    s->height = rdf(par + 4);
    if (!(s->height > 0.0f && s->height < 100.0f)) return 0;
    count = rd32(geo + 8);
    off = rd32(geo + 108);
    for (i = 0; i < 256 && count; i++) {
        u32 psize, bone;
        if (off + 64 > (u32)len) return 0;
        psize = rd32(geo + off);
        bone = rd16(geo + off + 10);
        if (psize < 64 || off + psize > (u32)len) return 0;
        if (bone < BOBJ_NODE_MAX && !(s->has[bone >> 5] & (1u << (bone & 31)))) {
            s->has[bone >> 5] |= 1u << (bone & 31);
            s->rest[bone][0] = rdf(geo + off + 48); s->rest[bone][1] = rdf(geo + off + 52); s->rest[bone][2] = rdf(geo + off + 56);
        }
        if (rd16(geo + off + 6)) break;
        off += psize;
    }
    s->ok = 1;
    return s;
}

static f32 height_of(BobjObj *obj) {
    if (PortGame_IsBT4()) {
        const u8 *rig = *(const u8 **)&obj->mdl;
        if (rig) return *(const f32 *)(rig + 0x74);
    }
    return obj->mdl.param ? obj->mdl.param->height : 1.0f;
}

#define TRACK(anim, i) ((BobjTrack *)((u16 *)(anim) + (anim)->track[i] * 2))

/* The game's retarget rule with a donor read from its files (BtlObjAnim_Retarget with another object): each
   translated node once. */
static void retarget(BobjAnim *anim, BobjObj *obj, const Skel *from) {
    BobjBone *bone = obj->mdl.nodes;
    u32 done[3] = {0, 0, 0};
    f32 scale = height_of(obj) / from->height;
    s32 guard = 0;
    while (bone && guard++ < 512) {
        u32 id = bone->id;
        if (id < BOBJ_NODE_MAX && anim->track[id] && !(done[id >> 5] & (1u << (id & 31))) &&
            (from->has[id >> 5] & (1u << (id & 31)))) {
            BobjTrack *trk = TRACK(anim, id);
            done[id >> 5] |= 1u << (id & 31);
            if (!BOBJ_TRACK_ROT_ONLY(trk)) {
                s32 k;
                for (k = 0; k < trk->count; k++) {
                    BobjKey *key = &trk->u.key[k];
                    key->x = key->x - from->rest[id][0] + bone->rest.x;
                    key->y = (key->y - from->rest[id][1]) * scale + bone->rest.y;
                    key->z = key->z - from->rest[id][2] + bone->rest.z;
                }
            }
        }
        if (bone->last) break;
        bone = (BobjBone *)((u8 *)bone + bone->next);
    }
}

/* The hold clips' source: the native signed -4 preroll time of leading rotation keys becomes 0. */
static void fix_preroll(BobjAnim *anim, s32 size) {
    s32 i;
    for (i = 0; i < BOBJ_NODE_MAX; i++) if (anim->track[i]) {
        BobjTrack *trk = TRACK(anim, i);
        if ((u8 *)trk + 8 > (u8 *)anim + size) continue;
        if ((trk->flags & 1) && trk->count > 1) {
            u16 *times = (u16 *)((u8 *)trk + 4 + trk->count * 8);
            if ((u8 *)(times + 2) <= (u8 *)anim + size && times[0] == 65532 && times[1] == 0) times[0] = 0;
        }
    }
}

static s32 hold_donor(void) { return PortGame_IsBT4() ? TAG_HOLD_DONOR_BT4 : TAG_HOLD_DONOR_BT3; }

/* A decoded clip in the donor's space, kept. */
static Clip *clip_of(s32 donor, s32 source, s32 id) {
    s32 i, size, len, cap = PortGame_AnimationCapacity(), out = 0;
    u8 *pkg, *src;
    Clip *c;
    for (i = 0; i < clipCount; i++)
        if (clips[i].donor == donor && clips[i].source == source && clips[i].id == id) return clips[i].data ? &clips[i] : 0;
    if (clipCount >= CLIPS) return 0;
    c = &clips[clipCount++];
    c->donor = (s16)donor; c->source = (s16)source; c->id = (s16)id; c->data = 0;
    if (source == TAG_SRC_MESH) {
        pkg = file_of(PortGame_Model(donor, 0, 0), &size);
        src = entry(pkg, size, id, &len);
        if (!src || len < 148 || len > cap) return 0;
        c->data = Port_TagAlloc(len);
        if (!c->data) return 0;
        memcpy(c->data, src, len);
        c->size = len;
        return c;
    }
    pkg = file_of(PortGame_Animation(donor), &size);
    src = entry(pkg, size, id + 1, &len);
    if (!src || len < 8 || (s32)rd32(src) < 148 || (s32)rd32(src) > cap) return 0;
    if (!scratch) scratch = Port_TagAlloc(0x10000);
    if (!scratch) return 0;
    Bpe_Decode(src, scratch, &out);
    if (out < 148 || out > cap) return 0;
    if (PortGame_IsBT4() && PortGame_CheckAnimation(scratch, out) < 0) return 0;
    c->data = Port_TagAlloc(out);
    if (!c->data) return 0;
    memcpy(c->data, scratch, out);
    c->size = out;
    if (source == TAG_SRC_HOLD) {
        fix_preroll((BobjAnim *)c->data, out);
        if (id == 356) {
            /* the holder's crop: bones 2 / 52 shifted so that the frame-24 pelvis sits on the donor's rest */
            const Skel *sk = skel_of(donor);
            BobjAnim *a = (BobjAnim *)c->data;
            if (sk && a->track[2] && !BOBJ_TRACK_ROT_ONLY(TRACK(a, 2))) {
                Vec4 pos; Quat q; u16 cur = 0;
                f32 sh[3];
                s32 b, k;
                BtlObjAnim_SamplePosRot(TRACK(a, 2), &pos, &q, &cur, 24.0f);
                sh[0] = pos.x - sk->rest[2][0]; sh[1] = pos.y - sk->rest[2][1]; sh[2] = pos.z - sk->rest[2][2];
                for (b = 2; b <= 52; b += 50) if (a->track[b] && !BOBJ_TRACK_ROT_ONLY(TRACK(a, b))) {
                    BobjTrack *t = TRACK(a, b);
                    for (k = 0; k < t->count; k++) { t->u.key[k].x -= sh[0]; t->u.key[k].y -= sh[1]; t->u.key[k].z -= sh[2]; }
                }
            }
        }
    }
    return c;
}

s32 TagClips_NelsonClass(s32 victimChara, f32 *trim) {
    s32 bt4 = PortGame_IsBT4() ? 1 : 0;
    s32 n = bt4 ? TAG_NELSON_BT4_BODIES : TAG_NELSON_BT3_BODIES;
    const TagNelsonBody *table = bt4 ? tagNelsonBodyBT4 : tagNelsonBodyBT3;
    s32 cls = 0;
    if ((u32)victimChara < (u32)n) {
        cls = table[victimChara].cls;
        if (cls < 0 || cls >= TAG_NELSON_CLASSES) cls = 0;
        if (trim) {
            trim[0] = table[victimChara].trim[0];
            trim[1] = table[victimChara].trim[1];
            trim[2] = table[victimChara].trim[2];
        }
    } else if (trim) {
        trim[0] = trim[1] = trim[2] = 0.0f;
    }
    return cls;
}

const f32 *TagClips_NelsonAttach(s32 cls, s32 tick) {
    s32 bt4 = PortGame_IsBT4() ? 1 : 0;
    s32 row = tick - TAG_NELSON_T0;
    if ((u32)cls >= TAG_NELSON_CLASSES || (u32)row >= TAG_NELSON_FRAMES) return 0;
    return tagNelsonAttach[bt4][cls][row];
}

s32 TagClips_Apply(BobjObj *obj, s32 donor, s32 source, s32 id, s32 ownChara) {
    BobjAnim *dst;
    Clip *c;
    const Skel *sk;
    s32 hold = source == TAG_SRC_HOLD;
    if (!obj || !obj->anim.layer[0].data) return 0;
    if (source == TAG_SRC_NELSON) {
        s32 bt4 = PortGame_IsBT4() ? 1 : 0;
        const TagNelsonClip *nc;
        if (id == 1210) {
            donor = TAG_NELSON_REF;
            nc = &tagNelsonVictim;
        } else {
            s32 cls = TagClips_NelsonClass(donor, 0);
            donor = TAG_NELSON_HOLDER_CHARA;
            nc = &tagNelsonHolder[bt4][cls];
        }
        if (!nc->data || nc->size > (u32)PortGame_AnimationCapacity()) return 0;
        dst = obj->anim.layer[0].data;
        memcpy(dst, nc->data, nc->size);
        obj->anim.layer[0].length = dst->length;
        memset(obj->anim.layer[0].cursor, 0, sizeof(obj->anim.layer[0].cursor));
        obj->anim.frame = obj->anim.prevFrame = 0.0f;
        if (donor != ownChara) {
            sk = skel_of(donor);
            if (!sk) return 0;
            retarget(dst, obj, sk);
        }
        return 1;
    }
    if (hold) {
        donor = hold_donor();
        id = tagHoldPhase[(id % 10) % 5][id >= 1110 ? 1 : 0];
    } else if (donor < 0) {
        donor = ownChara;
    }
    c = clip_of(donor, source, id);
    if (!c || c->size > PortGame_AnimationCapacity()) return 0;
    dst = obj->anim.layer[0].data;
    memcpy(dst, c->data, c->size);
    obj->anim.layer[0].length = dst->length;
    memset(obj->anim.layer[0].cursor, 0, sizeof(obj->anim.layer[0].cursor));
    obj->anim.frame = obj->anim.prevFrame = 0.0f;
    if (donor != ownChara || hold) {
        sk = skel_of(donor);
        if (!sk) return 0;
        retarget(dst, obj, sk);
    }
    return 1;
}

/* ---- the authored grip ---------------------------------------------------------------------------------- */

static void qnorm(f32 *q) {
    f32 n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    s32 i;
    if (n < 1e-8f) { q[0] = q[1] = q[2] = 0; q[3] = 1; return; }
    for (i = 0; i < 4; i++) q[i] /= n;
}
static void nlerp(const f32 *a, const f32 *b, f32 w, f32 *out) {
    f32 s = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0 ? -1.0f : 1.0f;
    s32 i;
    for (i = 0; i < 4; i++) out[i] = a[i] + (s * b[i] - a[i]) * w;
    qnorm(out);
}
static void qmul(const f32 *p, const f32 *q, f32 *o) {
    f32 x = p[0], y = p[1], z = p[2], w = p[3], X = q[0], Y = q[1], Z = q[2], W = q[3];
    o[0] = w * X + x * W + y * Z - z * Y; o[1] = w * Y - x * Z + y * W + z * X;
    o[2] = w * Z + x * Y - y * X + z * W; o[3] = w * W - x * X - y * Y - z * Z;
}
/* tag_rush_authored_hold.motion: the grip of `role` (0 holder, 1 held) at `elapsed` hold frames. */
static void hold_motion(f32 ratio, f32 elapsed, s32 role, f32 *root, f32 (*rot)[4]) {
    s32 first = ratio <= tagHoldRatio[1] ? 0 : 1, seg, j, i, b;
    f32 bw = (ratio - tagHoldRatio[first]) / (tagHoldRatio[first + 1] - tagHoldRatio[first]), clock;
    f32 mixRoot[2][3], mixRot[2][4];
    if (bw < 0) bw = 0;
    if (bw > 1) bw = 1;
    seg = elapsed < tagHoldKey[1] ? 0 : elapsed < tagHoldKey[2] ? 1 : 2;
    clock = (elapsed - tagHoldKey[seg]) / (tagHoldKey[seg + 1] - tagHoldKey[seg]);
    if (clock < 0) clock = 0;
    if (clock > 1) clock = 1;
    clock = clock * clock * (3.0f - 2.0f * clock);
    for (b = 0; b < 2; b++) {
        const TagHoldPose *a = &tagHoldPose[seg + b][first][role], *c = &tagHoldPose[seg + b][first + 1][role];
        for (i = 0; i < 3; i++) mixRoot[b][i] = a->root[i] + (c->root[i] - a->root[i]) * bw;
    }
    for (i = 0; i < 3; i++) root[i] = mixRoot[0][i] + (mixRoot[1][i] - mixRoot[0][i]) * clock;
    for (j = 0; j < TAG_HOLD_JOINTS; j++) {
        for (b = 0; b < 2; b++) {
            const TagHoldPose *a = &tagHoldPose[seg + b][first][role], *c = &tagHoldPose[seg + b][first + 1][role];
            nlerp(a->rot[j], c->rot[j], bw, mixRot[b]);
        }
        nlerp(mixRot[0], mixRot[1], clock, rot[j]);
    }
}
static const BobjBone *bind_of(BobjObj *obj, s32 id) {
    BobjBone *bone = obj->mdl.nodes;
    s32 guard = 0;
    while (bone && guard++ < 512) {
        if (bone->id == (u16)id) return bone;
        if (bone->last) break;
        bone = (BobjBone *)((u8 *)bone + bone->next);
    }
    return 0;
}
static f32 shoulder_span(BobjObj *obj) {
    const BobjBone *a = bind_of(obj, 33), *b = bind_of(obj, 19);
    f32 d = a && b ? a->rest.x - b->rest.x : 0.0f;
    return d < 0 ? -d : d;
}
s32 TagClips_HoldFrames(s32 clip) { return tagHoldPhase[(clip % 10) % 5][4]; }
f32 TagClips_HoldSource(s32 clip, f32 cropFrame) {
    const s16 *p = tagHoldPhase[(clip % 10) % 5];
    return p[2] + cropFrame * (f32)(p[3] - p[2]) / (f32)p[4];
}
static f32 hold_ratio(BobjObj *holder, BobjObj *held) {
    f32 hs = shoulder_span(holder), vs = shoulder_span(held);
    return hs > 0.001f && vs > 0.001f ? vs / hs : 1.0f;
}
/* The holder's matched root rotation at a hold clip's frame (node 0 of the donor clip 356). */
static void hold_b0(s32 clip, f32 cropFrame, f32 *b0) {
    Clip *src = clip_of(hold_donor(), TAG_SRC_HOLD, 356);
    b0[0] = b0[1] = b0[2] = 0; b0[3] = 1;
    if (src && ((BobjAnim *)src->data)->track[0]) {
        Vec4 pos; Quat q; u16 cur = 0;
        BobjTrack *trk = TRACK((BobjAnim *)src->data, 0);
        if (BOBJ_TRACK_ROT_ONLY(trk)) BtlObjAnim_SampleRot(trk, &q, &cur, TagClips_HoldSource(clip, cropFrame));
        else BtlObjAnim_SamplePosRot(trk, &pos, &q, &cur, TagClips_HoldSource(clip, cropFrame));
        b0[0] = q.x; b0[1] = q.y; b0[2] = q.z; b0[3] = q.w;
        qnorm(b0);
    }
}
/* The pair placement of a hold clip: the template offset turned by the holder's matched root rotation, in the
   fighter's own axes (the player adds it to the shared root; the clips' own root travel is removed). */
void TagClips_HoldOffset(s32 clip, f32 cropFrame, BobjObj *holder, BobjObj *held, f32 *out) {
    s32 k;
    f32 elapsed = cropFrame, root[3], rot[TAG_HOLD_JOINTS][4], b0[4], v[4], t[4], c[4];
    for (k = 0; k < (clip % 10) % 5; k++) elapsed += tagHoldPhase[k][4];
    hold_motion(hold_ratio(holder, held), elapsed, clip >= 1110 ? 1 : 0, root, rot);
    hold_b0(clip, cropFrame, b0);
    {   /* (experiment, env BT3_HOLD_EXP: 1 = the held fighter's offset not turned by the holder's root) */
        extern char *getenv(const char *);
        const char *e = getenv("BT3_HOLD_EXP");
        if (e && e[0] == '1' && clip >= 1110) { b0[0] = b0[1] = b0[2] = 0; b0[3] = 1; }
    }
    v[0] = root[0]; v[1] = root[1]; v[2] = root[2]; v[3] = 0;
    qmul(b0, v, t);
    c[0] = -b0[0]; c[1] = -b0[1]; c[2] = -b0[2]; c[3] = b0[3];
    qmul(t, c, v);
    out[0] = v[0]; out[1] = v[1]; out[2] = v[2];
}
/* Applied after the engine sampled the hold clip: the grip on the upper body of both fighters and node 0's
   rotation (the held fighter's is identity). `obj` plays hold clip `clip` at crop frame `cropFrame`; `holder` /
   `held` are the two fighters' objects (for the body proportions). */
void TagClips_HoldPose(BobjObj *obj, s32 clip, f32 cropFrame, BobjObj *holder, BobjObj *held) {
    s32 role = clip >= 1110 ? 1 : 0, j, k;
    f32 elapsed = cropFrame, root[3], rot[TAG_HOLD_JOINTS][4], b0[4];
    BobjPart *p0 = BtlObj_GetNode(obj, 0);
    for (k = 0; k < (clip % 10) % 5; k++) elapsed += tagHoldPhase[k][4];
    hold_motion(hold_ratio(holder, held), elapsed, role, root, rot);
    for (j = 0; j < TAG_HOLD_JOINTS; j++) {
        BobjPart *p = BtlObj_GetNode(obj, tagHoldJoint[j]);
        if (!p) continue;
        p->rot.x = rot[j][0]; p->rot.y = rot[j][1]; p->rot.z = rot[j][2]; p->rot.w = rot[j][3];
        p->flags &= ~1u;
    }
    if (!p0) return;
    hold_b0(clip, cropFrame, b0);
    {   /* (experiment, env BT3_HOLD_EXP: 2 = the holder's node 0 not turned by b0 either; 3 = both turned) */
        extern char *getenv(const char *);
        const char *e = getenv("BT3_HOLD_EXP");
        if (e && e[0] == '2') role = 1;
        if (e && e[0] == '3') role = 0;
    }
    if (role == 1) { p0->rot.x = p0->rot.y = p0->rot.z = 0; p0->rot.w = 1; }
    else { p0->rot.x = b0[0]; p0->rot.y = b0[1]; p0->rot.z = b0[2]; p0->rot.w = b0[3]; }
    p0->flags &= ~1u;
}

/* (the battle object's technique and camera tables, as btl_tech_b.h views the object) */
typedef struct RushObjView {
    /* 0x000 */ u8 unk0[0x92C];
    /* 0x92C */ void *super;    /* model file entry 24 (BtlSuperData) */
    /* 0x930 */ u8 unk930[0x8];
    /* 0x938 */ void *camera;   /* model file entry 28 */
} RushObjView;
/* ---- the rush move lent for a tag attack's dash (tag_attack.c TagAttack_RushStart) --------------------------
   Android 17's rush (the move PCSX2 lends, tag_rush_launch.py): his slot-4 technique table (BT3: model file entry
   24; BT4: the parameter block + 0x29D0) without ki cost or damage and with the catch reaction 0x22 on all four
   contact variants, his technique camera (entry 28 / + 0x2F50) and his 11 rush clips (start-up, dash, end and the
   sequence the dash measures), copied; put on the starter's object until TagClips_RushRestore. */
#define RUSH_DONOR 101
static const s16 rushAnims[11] = {329, 330, 331, 332, 335, 352, 353, 354, 355, 356, 363};
static struct { BobjObj *obj; s32 own, clipBytes; void *super, *camera, *anims[11]; u8 *table, *cam, *clips; } rushLent;
s32 TagClips_RushBorrow(BobjObj *obj, s32 ownChara) {
    s32 i, size = 0, len = 0, clen = 0, asize = 0, total = 0, at = 0, lens[11];
    u8 *pkg, *sup, *cam, *apkg, *src[11];
    if (!obj || rushLent.obj) return 0;
    if (PortGame_IsBT4()) {
        u32 *meta = PortGame_Metadata(RUSH_DONOR, 0);
        u8 *params = meta ? (u8 *)meta + (meta[2] & ~3u) : 0;
        if (!params) return 0;
        sup = params + 0x29D0; len = 0x280;
        cam = params + 0x2F50; clen = 0x180;
    } else {
        pkg = file_of(PortGame_Model(RUSH_DONOR, 0, 0), &size);
        sup = entry(pkg, size, 24, &len);
        cam = entry(pkg, size, 28, &clen);
        if (!sup || !cam || len < 0x244 || clen < 16) return 0;
    }
    apkg = file_of(PortGame_Animation(RUSH_DONOR), &asize);
    for (i = 0; i < 11; i++) {
        src[i] = entry(apkg, asize, rushAnims[i] + 1, &lens[i]);
        if (!src[i] || lens[i] < 8 || (s32)rd32(src[i]) < 148 || (s32)rd32(src[i]) > PortGame_AnimationCapacity()) return 0;
        total += (lens[i] + 15) & ~15;
    }
    rushLent.table = Port_TagAlloc(len > 0x280 ? len : 0x280);
    rushLent.cam = Port_TagAlloc(clen);
    rushLent.clips = Port_TagAlloc(total);
    if (!rushLent.table || !rushLent.cam || !rushLent.clips) {
        Port_TagFree(rushLent.table); Port_TagFree(rushLent.cam); Port_TagFree(rushLent.clips);
        rushLent.table = rushLent.cam = rushLent.clips = 0;
        return 0;
    }
    memset(rushLent.table, 0, len > 0x280 ? len : 0x280);
    memcpy(rushLent.table, sup, len);
    memcpy(rushLent.cam, cam, clen);
    {   /* the tag meter pays: no ki, no damage (slot 4 = index 2 of each array); every contact is the catch 0x22 */
        u8 *t = rushLent.table;
        memset(t + 0x184 + 8, 0, 4); memset(t + 0x190 + 8, 0, 4); memset(t + 0x19C + 8, 0, 4);
        t[0x141 + 2] = t[0x144 + 2] = t[0x147 + 2] = t[0x14A + 2] = 0x22;
    }
    rushLent.obj = obj;
    rushLent.own = ownChara;
    rushLent.clipBytes = total;
    rushLent.super = ((RushObjView *)obj)->super;
    rushLent.camera = ((RushObjView *)obj)->camera;
    ((RushObjView *)obj)->super = rushLent.table;
    ((RushObjView *)obj)->camera = rushLent.cam;
    for (i = 0; i < 11; i++) {
        memcpy(rushLent.clips + at, src[i], lens[i]);
        rushLent.anims[i] = obj->mdl.anims[rushAnims[i]];
        obj->mdl.anims[rushAnims[i]] = rushLent.clips + at;
        at += (lens[i] + 15) & ~15;
    }
    return 1;
}
void TagClips_RushRestore(void) {
    BobjObj *obj = rushLent.obj;
    s32 i;
    if (!obj) return;
    if (((RushObjView *)obj)->super == rushLent.table) ((RushObjView *)obj)->super = rushLent.super;
    if (((RushObjView *)obj)->camera == rushLent.cam) ((RushObjView *)obj)->camera = rushLent.camera;
    for (i = 0; i < 11; i++) {
        u8 *p = obj->mdl.anims[rushAnims[i]];
        if (p >= rushLent.clips && p < rushLent.clips + rushLent.clipBytes) obj->mdl.anims[rushAnims[i]] = rushLent.anims[i];
    }
    Port_TagFree(rushLent.table); Port_TagFree(rushLent.cam); Port_TagFree(rushLent.clips);
    memset(&rushLent, 0, sizeof(rushLent));
}
/* From BtlObjAnim_Play: a lent rush clip just decoded onto the starter, in Android 17's body: retargeted onto the
   starter as a donor clip is (1), unless the starter is Android 17 himself (0: the game's own rule). */
s32 TagClips_RushRetarget(BobjAnim *anim, BobjObj *obj, s32 id) {
    const Skel *sk;
    s32 i;
    if (!rushLent.obj || obj != rushLent.obj || rushLent.own == RUSH_DONOR || !anim) return 0;
    for (i = 0; i < 11 && rushAnims[i] != id; i++) {
    }
    if (i == 11) return 0;
    if (!(sk = skel_of(RUSH_DONOR))) return 0;
    retarget(anim, obj, sk);
    return 1;
}

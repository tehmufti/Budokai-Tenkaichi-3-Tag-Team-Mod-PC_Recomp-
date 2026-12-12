#ifndef BATTLE_TAG_ATTACK_CLIPS_H
#define BATTLE_TAG_ATTACK_CLIPS_H
/* Tag attack clips that are not in a fighter's own motion table (src/battle/tag_attack_clips.c). */
#include "types.h"

struct BobjObj;
/* Drops every file and clip read for the plans (battle start and end). */
void TagClips_Reset(void);
/* Replaces the motion on layer 0 of obj (already started by BtlAnim_Play) with clip `id` of `source`
   (TAG_SRC_BANK: donor bank `donor`; TAG_SRC_MESH: entry `id` of donor model `donor`; TAG_SRC_HOLD: hold clip
   1100..1114; TAG_SRC_NELSON: nelson clip 1200/1210 with `donor` = victim character), retargeted onto obj
   unless the donor is obj's own character. 0: not available. */
s32 TagClips_Apply(struct BobjObj *obj, s32 donor, s32 source, s32 id, s32 ownChara);
/* The rush move lent to a tag attack's starter for its dash (Android 17's: table, camera, clips) and back. */
s32 TagClips_RushBorrow(struct BobjObj *obj, s32 ownChara);
void TagClips_RushRestore(void);
/* Baked full-nelson body class + trim for `victimChara`, and attach row for `cls` at plan tick `tick`. */
s32 TagClips_NelsonClass(s32 victimChara, f32 *trim);
const f32 *TagClips_NelsonAttach(s32 cls, s32 tick);
/* Hold clips: frames of the clip's phase, and the donor clip frame of a phase frame. */
s32 TagClips_HoldFrames(s32 clip);
f32 TagClips_HoldSource(s32 clip, f32 cropFrame);
/* The pair placement of a hold clip in the fighter's own axes (added to the shared root), and the grip,
   applied on obj's sampled pose. */
void TagClips_HoldOffset(s32 clip, f32 cropFrame, struct BobjObj *holder, struct BobjObj *held, f32 *out);
void TagClips_HoldPose(struct BobjObj *obj, s32 clip, f32 cropFrame, struct BobjObj *holder, struct BobjObj *held);
#endif

#pragma once
#include <stdint.h>
#define LAB_MAX_BONES 256
#define LAB_MAX_ACTORS 10
#define LAB_VERSION 6
#define LAB_PROFILE 20
enum { LAB_FLOOR=1, LAB_WALL=2, LAB_QUEUE=4, LAB_TRIANGLE=8, LAB_ATTACK=16, LAB_EXHAUSTED=32 };
typedef struct { float m[4][4]; } LabMat;
typedef struct {
    int id,parent;
    float bind[4],offset[4];
    LabMat world;
} LabJoint;
typedef struct {
    int id,hp,maxHp,act,anim,number,opponent,valid;
    float scale,clock;
    float p[4],v[4],ground[4],normal[4],rot[4],visual[4];
    LabMat model;
    LabJoint joint[LAB_MAX_BONES];
    int apply,follow,block,motion,phase;
    float goal[4], hit[4];
    int react, frozen, behind, enemy;
    float direction,launch,launch2;
    int impulse,node,scene,strikeId;
    float peak,weight,level;
    float thud,landing[4];
    int rescue;
    int flags,next,tip;
    float carry[4],strain,spin,travel,pace;
    int actionLock, numSteps, numFalls, numStands, guards, status;
    int contour;
    float ledge[LAB_PROFILE],height[LAB_PROFILE];
} LabActor;
typedef struct {
    int version,tick,mode,key,mask,focus,paused,count;
    float power;
    LabActor a[LAB_MAX_ACTORS];
    int camera,view,dummy,clear,stock;
    float eye[4],aim[4];
} LabState;
/* Versioned local ABI. The host supplies the pose for this frame. The
   simulation returns bone transforms and guarded movement requests. */
typedef int (*RagdollStepFn)(LabState *, uint32_t);

/* Optional offline reaction layer. Read the original skinned pose once per
   battle tick. Never advance physics per viewport or replace gameplay roots. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "../../../include/battle/tag_options.h"
#include "../../physics/game/iface.h"
typedef uint8_t Byte;
extern int TagTeam_Active(void),TagTeam_IsAlive(int),TagNet_Active(void),TagNet_IsPractice(void);
extern int TagTeam_CinematicPaused(int),BtlCharApi_IsChanging(int),BtlClash_Opponent(int);
extern Byte *BtlMember_GetActiveGauge(Byte*);
extern void BtlAct_Request(Byte*,int),BtlCharSnd_PlayCommon(Byte*,int);
extern int BtlSeq_IsFighting(void),TagTeam_Count(void);
extern Byte *BtlChar_Get(int), *BtlChar_GetObj(Byte *), *BtlObj_GetNode(Byte *, int), *Battle_GetWork(void);
extern int BtlAct_GetRequested(Byte*), BtlAct_HasQueued(Byte*), BtlInput_IsHeld(Byte*,unsigned), BtlChar_TestFlag(Byte*,unsigned);
extern void BtlMove_SetImpulse(Byte*,float*);
static LabState state;
static Byte *nodes[LAB_MAX_ACTORS][LAB_MAX_BONES];
#define I(p,o) (*(int32_t*)((Byte*)(p)+(o)))
#define US(p,o) (*(uint16_t*)((Byte*)(p)+(o)))
#define F(p,o) (*(float*)((Byte*)(p)+(o)))
#define PT(p,o) ((Byte*)(uintptr_t)(uint32_t)I(p,o))
#define COPY4(dst,p,i) memcpy(dst,(Byte*)(p)+(i),16)

/* Addresses in the recompiled game use its original 32-bit data layout. */
static int valid(const Byte *p){return (uintptr_t)p>=0x10000 && (uintptr_t)p<0x100000000ULL;}
static Byte *models[LAB_MAX_ACTORS];
static LabMat original[LAB_MAX_ACTORS][LAB_MAX_BONES][2];
static int kept[LAB_MAX_ACTORS],changed,attempted,failed,trace;
static SDL_SharedObject *library,*dependency;
static RagdollStepFn step;

static SDL_SharedObject *openPhysics(const char *filename){
    char *path=NULL;
    const char *base=SDL_GetBasePath();
    if(!base || SDL_asprintf(&path,"%sphysics/%s",base,filename)<0)return NULL;
    SDL_SharedObject *handle=SDL_LoadObject(path);
    SDL_free(path);
    return handle;
}
static int available(void){
    if(attempted)return step!=NULL && !failed;
    attempted=1;
    trace=SDL_getenv("BT3_TAG_PHYSICS_TRACE")!=NULL;
#if defined(_WIN32)
    dependency=openPhysics("mujoco.dll");
    if(dependency)library=openPhysics("ImpactPhysics.dll");
#elif defined(__linux__)
    dependency=openPhysics("libmujoco.so.3.3.7");
    if(dependency)library=openPhysics("libImpactPhysics.so");
#endif
    if(library)step=(RagdollStepFn)SDL_LoadFunction(library,"ActiveRagdollStep");
    if(!step)SDL_Log("Active Ragdolls unavailable. Continuing with standard reactions. %s", SDL_GetError());
    return step!=NULL;
}
void Port_RagdollsReset(void){
    state.tick=state.count=changed=0;
    memset(kept,0,sizeof kept);
    memset(models,0,sizeof models);
}
/* The damage resolver doesn't populate the impact spark for many melee attacks.
   Keep the intersecting strike and hurt volume at collision time. We reuse the
   engine's contacts, including its choice of defender bone and strike order. */
extern int ColSphere_ContactObb(Byte*,Byte*,float*,float*,float*);
extern int ColObb_Overlaps(Byte*,Byte*);
extern int TagContact_Has(int,int);
extern int BtlAtk_GetId(Byte*);
extern int BtlCharApi_IsInTechnique(int), BtlCharApi_IsInRushSequence(int);
extern int TagAttack_IsPlaying(void);
extern int TagTeam_Target(int),TagTeam_IsEnemy(int,int);
/* A fighter can be hit from behind by someone other than their lock-on.
   Prefer the resolved hitter over a volume overlap over proximity. */
static int partnerOf(int i){
    if(state.count==2)return 1-i;
    int target=TagTeam_Target(i),result=-1;
    double best=-1e30;
    for(int k=0;k<state.count;k++){
        if(i==k||!state.a[k].valid||!TagTeam_IsEnemy(i,k))continue;
        LabActor *u=&state.a[i],*v=&state.a[k];
        float x=u->p[0]-v->p[0],y=u->p[1]-v->p[1],z=u->p[2]-v->p[2];
        double d2=x*x+y*y+z*z;
        double score=-(d2/(d2+2400.0));
        if(target==k)score+=1.;
        if(v->hp<=0)score-=3.;
        int touching=TagContact_Has(v->id,u->id);
        if(touching)score+=4.;
        if(v->enemy==i&&(touching||u->react!=1))score+=8.;
        if(score>best){best=score;result=k;}
    }
    return result;
}
static void readContact(int i){
    LabActor *a=&state.a[i];
    a->opponent=partnerOf(i);
    if(a->opponent<0||!state.a[a->opponent].valid){a->valid=0;return;}
    Byte *other=BtlChar_Get(a->opponent);
    Byte *def=BtlChar_GetObj(BtlChar_Get(i)), *att=BtlChar_GetObj(other);
    a->node=-1;a->scene=0;
    a->strikeId=BtlAtk_GetId(other);
    if(!valid(def)||!valid(att))return;
    const int id=I(att,0x10),target=I(def,0x10);
    a->scene=BtlCharApi_IsChanging(target)||BtlClash_Opponent(i)>=0||TagAttack_IsPlaying()||BtlCharApi_IsInTechnique(id)||BtlCharApi_IsInTechnique(target)||
      BtlCharApi_IsInRushSequence(id)||BtlCharApi_IsInRushSequence(target);
    // 0x55 is also the thrower's last attack id for their entire follow-
    // through, often long past release. Gate only the initial grab contact.
    if(a->strikeId==0x55&&(a->react==20||a->react==37))a->scene=1;
    if(!TagContact_Has(id,target))return;
    Byte *work=PT(att,0x1660),*first=PT(def,0xf50);
    if(!valid(work)||!valid(first))return;
    for(int useBox=0;useBox<=1;useBox++){
        int count=I(work,useBox?0x1a0b4:0x1a0b0);
        if(count<0||count>19)return;
        for(int k=0;k<count;k++){
            Byte *shape=work+(useBox?0x18300+k*0x190:0x180a0+k*0x20);
            for(int j=0;j<64;j++){
                Byte *part=first+j*0x1d0;
                float norm[4],p[4],depth;
                Byte *vol=part+0x40;
                if(useBox?ColObb_Overlaps(shape,vol):ColSphere_ContactObb(shape,vol,norm,p,&depth)){
                    a->node=I(part,4);
                    /* Closest point on hurtbox. Several original sphere-vs-face
                       normals repeat the x component. Project all 3 axes instead. */
                    for(int m=0;m<3;m++)a->hit[m]=F(vol,m*4);
                    for(int m=0;m<3;m++){
                        float t=0,h=fabsf(F(vol,0x10+4*m));
                        for(int q=0;q<3;q++)t+=(F(shape,4*q)-F(vol,4*q))*F(vol,0x20+16*m+4*q);
                        t=fminf(h,fmaxf(-h,t));
                        for(int q=0;q<3;q++)a->hit[q]+=t*F(vol,0x20+16*m+4*q);
                    }
                    a->hit[3]=1;return;
                }
                if(I(part,0)&1)break;
            }
        }
    }
}
static int sample(int i){
    Byte *ch=BtlChar_Get(i);
    if(!valid(ch)||!TagTeam_IsAlive(i)) return 0;
    Byte *obj=BtlChar_GetObj(ch);
    if(!valid(obj)||!valid(PT(obj,0x44)))return 0;
    LabActor *a=&state.a[i];
    a->id=I(ch,0xC);a->act=I(ch,0x948);
    Byte *gauge=BtlMember_GetActiveGauge(ch);
    if(!valid(gauge))return 0;
    a->hp=I(gauge,0);
    a->maxHp=I(gauge,4);
    a->anim=US(obj,0xB48);a->clock=F(obj,0xC78);a->scale=F(obj,0xA20);
    COPY4(a->p,ch,0x10);COPY4(a->v,ch,0x80);COPY4(a->ground,ch,0xC0);COPY4(a->normal,ch,0xD0);
    COPY4(a->rot,obj,0x960);COPY4(a->visual,obj,0x950);
    memcpy(&a->model,obj+0x9a0,64);
    a->apply=a->follow=a->block=a->motion=a->phase=a->impulse=a->actionLock=a->status=0;
    a->rescue=models[i]!=PT(obj,0x44);models[i]=PT(obj,0x44);
    a->thud=0;
    a->next=BtlAct_GetRequested(ch);
    a->flags=(BtlChar_TestFlag(ch,0xBE)?LAB_EXHAUSTED:0)|(BtlChar_TestFlag(ch,0xF)?LAB_FLOOR:0)|(BtlChar_TestFlag(ch,0x14)?LAB_WALL:0)|
        (BtlAct_HasQueued(ch)?LAB_QUEUE:0)|(BtlInput_IsHeld(ch,4)?LAB_TRIANGLE:0)|(BtlInput_IsHeld(ch,8)?LAB_ATTACK:0);
    a->tip=0;a->spin=a->travel=a->pace=a->strain=0;
    memset(a->carry,0,sizeof a->carry);
    a->numSteps=a->numFalls=a->numStands=a->guards=0;a->weight=a->level=a->peak=0;
    COPY4(a->hit,ch,0xdd0);a->react=I(ch,0xfb0);a->frozen=I(ch,0x1320);a->behind=I(ch,0xfbc);a->enemy=I(ch,0xf40);
    if(TagTeam_CinematicPaused(i))a->frozen=1;
    a->direction=F(ch,0xfcc);a->launch=F(ch,0xfd8);a->launch2=F(ch,0xfdc);
    COPY4(a->goal,ch,0x10);
    Byte *bone=PT(obj,0x44);
    int parent=-1,stack[LAB_MAX_BONES], n=0,depth=0;
    for(;;) {
        if(n>=LAB_MAX_BONES||!valid(bone))return 0;
        LabJoint *b=&a->joint[n];b->id=US(bone,10);b->parent=parent;
        if(b->id>=121)return 0;
        Byte *part=BtlObj_GetNode(obj,b->id);
        if(!valid(part)||I(part,8)!=b->id)return 0;
        nodes[i][n]=part;
        COPY4(b->bind,bone,0x10);COPY4(b->offset,bone,0x30);memcpy(&b->world,part+0x10,64);
        stack[depth++]=n++;
        if(US(bone,6))break;
        depth-=US(bone,4);
        if(depth<0 || I(bone,0)<0x40)return 0;
        parent=depth?stack[depth-1]:-1;bone+=I(bone,0);
    }
    a->number=n;
    return 1;
}

static void commitPose(int i){
    LabActor *a=&state.a[i];
    if(!a->apply||!a->valid||!a->motion||a->motion==8)return;
    Byte *ch=BtlChar_Get(i);
    // Carry the body along the floor using the movement solver, so
    // bounds, collisions and the lock-on target follow it. Never teleport.
    if(!state.paused && !a->frozen && !a->scene){
        if(a->tip && a->numFalls && a->motion==5 && !(a->flags&LAB_WALL) &&
           (a->act==0xc0||a->act==0xc1||a->act==0xcb||a->act==0xcc||a->act==0xea||a->act==11||a->act==0x43) &&
           (a->flags&LAB_FLOOR) &&
           !(a->flags&LAB_QUEUE) && (a->next==-1||a->next==11)){
            BtlAct_Request(ch,0xdb);
        }
        if((a->carry[0]||a->carry[2]) && (a->flags&LAB_FLOOR) && !(a->flags&LAB_WALL) &&
           (a->act==0xd8||(a->act>=0xdb&&a->act<=0xde)||
           (a->motion==1&&(a->act==11||a->act==0x43)&&a->next==-1&&!(a->flags&LAB_QUEUE))))
            BtlMove_SetImpulse(ch,a->carry);
        if(a->thud>0)BtlCharSnd_PlayCommon(ch,0x25);
    }

    for(int j=0;j<a->number;j++){
        LabJoint *b=&a->joint[j];
        Byte *part=nodes[i][j];
        memcpy(original[i][j],part+16,128);
        memcpy(part+16,&b->world,64);
        if(b->parent>=0)memcpy(part+80,&a->joint[b->parent].world,64);
    }
    kept[i]=a->number;
    changed=1;
}

void Port_RagdollsRestore(void){
    if(!changed)return;
    for(int i=0;i<state.count;i++){
        // Reverse order restores the original even for a repeated costume node.
        for(int j=kept[i]-1;j>=0;j--)memcpy(nodes[i][j]+16,original[i][j],128);
        kept[i]=0;
    }
    changed=0;
}

void Port_RagdollsDraw(void){
    if(!TagTeam_Active() || TagNet_Active() || TagNet_IsPractice() ||
       !Port_TagOption(TAG_OPT_ACTIVE_RAGDOLLS) || !BtlSeq_IsFighting() || !available()){
        if(state.count)Port_RagdollsReset();
        return;
    }
    int count=TagTeam_Count(),flags=I(Battle_GetWork(),0x19f0);
    if(count<2 || count>LAB_MAX_ACTORS || (flags&0xb800)){
        Port_RagdollsReset();
        return;
    }
    if(state.count!=count)Port_RagdollsReset();
    state.version=LAB_VERSION;
    state.count=count;
    state.paused=!!(flags&0x100);
    if(!state.paused)state.tick++;
    for(int i=0;i<count;i++){
        state.a[i].valid=sample(i);
        if(!state.a[i].valid)models[i]=NULL;
    }
    for(int i=0;i<count;i++)if(state.a[i].valid)readContact(i);
    if(!step(&state,sizeof state)){
        failed=1;Port_RagdollsReset();
        SDL_Log("Active Ragdolls disabled after a physics error.");
        return;
    }
    for(int i=0;i<count;i++){
        LabActor *a=&state.a[i];
        if(!a->valid)continue;
        commitPose(i);
        if(trace&&!state.paused&&(a->motion||a->impulse||a->status||state.tick<5||state.tick%120==0))
            fprintf(stderr,"ragdoll %d %d %d %d %d %d %d %d %.3f %d %d %d %d\n",
                state.tick,i,a->hp,a->act,a->react,a->flags,a->motion,a->apply,a->weight,
                a->tip,a->status,a->number,a->scene);
    }
}

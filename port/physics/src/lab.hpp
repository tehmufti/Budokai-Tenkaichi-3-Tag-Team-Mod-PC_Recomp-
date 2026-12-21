#pragma once
#include "solver.hpp"
#include "tune.hpp"
#include "roll.hpp"
namespace lab {
struct Foot {
    V p,v,w,plant,forward;
    double weight=0, sole=0, off=0;
    bool touch=false;
};
struct Step {
    int leg=-1;
    V from,to;
    double time=0,span=0,clear=0,wait=0;
    bool active() const{return leg>=0;}
    double phase()const{return active()?sat(time/span):0.;}
};
struct Load {
    int b;V off,J,rot;
    double age,span;
};
struct Drag {
    int b=0;
    V off,p,v;
    double gain=1;
};
struct Strike {
    int body=0;
    V axis,point;
    double age=10,strength=0;
};
struct Touch {
    V p,n;
    double impact,slip,load;
    int part;
};
struct Reflex {
    double pain=0,shock=0,over=0,soft=0;
};
struct Setup {
    Stage stage=Stage::Studio;
    Mode mode=Active;
    double strength=1.,tension=1.,gravity=1.;
    bool recover=true,injuries=false,protect=true;
    unsigned seed=17;
};
// Optional goals extracted from the current game pose. These express a
// muscular intention. They don't set a joint position, move the free root,
// or force a particular outcome after an impact.
struct PoseDrive {
    bool enabled=false,hover=false,catching=false;
    double bend=0.,clutch=0.,pressure=0.,fatigue=0.;
    Frame chest,skull,hips;
    V hand[2],travel;
    double arm[2]{};
    array<double,MAXV> angles{},blend{};
};
// The controller can be reset independently of the compiled constraints
// and allocations. No model, renderer or solver pointers in this state.
struct ControllerState {
    array<double,MAXV> target{},tau{},tone{},response{};
    Frame a[MAXB];
    V vel[MAXB]{},omega[MAXB]{};
    Foot feet[2];
    Step walk;
    PoseDrive drive;
    vector<Load> loads;
    Drag drag;
    Strike strike;
    Reflex reflex[MAXV]{};
    vector<Touch> events;
    double shock=0.,fold=0.,falter=0.,time=0.,upright=0.,unstable=0.,still=0.,air=0.,release=0.,tumble=0.,hold=0.;
    double yaw=0.,home=0.,blink=0.,flinch=0.,slip=0.,phase=0.,impact=0.,impactPeak=0.,speed=0.,lastH=0.;
    V com,cv,L,balance,cp,normal,hitDir,hitLocal,brace,groundCenter;
    double accel=0,tilt=0,support=0;
    array<double,MAXB> forces{},loadsZ{},bruises{},contactAge{};
    int steps=0,landed=0,swings=0,guards=0,stands=0,falls=0,fault=0,groundHits=0,stresses=0,wallStops=0;
    unsigned long long tick=0;
    int weak=0;
    double peril=0.,flightTime=0.,impactSince=10.,wallDist=20.,contactSince=10.,headGuard=0.,reachMix=0.,airPhase=0.;
    V wallN;
    double handPush[2]{}, clears[2]{};
    V desire[2]{};
    bool caught[2]{};
    int wallCount=0,overloads=0,firstContact=-1;
    double skullPeak=0.,firstGround=-1.,firstPalm=-1.,firstSkull=-1.,palmShare=0.,unload=0.;
    double riseT=0.,riseTotal=0.,riseSide=0.,riseCool=0.,riseGain=0.,riseHeading=0.,attemptDelay=0.;
    int phaseUp=-1,attempts=0,waitFeet=0;
    double push=0,ready=0;int motion=0;
    double backSign=1.,rockTimer=0.;bool rocked=false;
    bool standRequest=false;
    // A combat landing can retain speed even after a long knockback.
    // These stay zero for the stand-alone lab and for upright hit response.
    double rollIntent=0.,leadSide=0.,unwind=0.;
    array<double,MAXV> preRise{};
    double sit=0.,squat=0.,dob=0.;
    bool fighting=true,down=false,blocked=false;
    Act act=Act::Guard;
};
struct Sim : ControllerState {
    Setup opt;
    Field field;
    Body body;
    mjModel *m=nullptr;
    mjData *d=nullptr;
    Solve W{};
    int n=0;
    double mass=0,baseHeight=0;
    void fallSense();
    void reflexArms(bool balance);
    void loseFooting();
    void reachTo(int i,V world,double blend);
    void freeTorques(double gain);
    void limbStress();
    void rise();
    void riseSet(int j,double val,double w=1.);
    void riseStart();
    void getFeet();
    void grips(){
        for(int k=0;k<m->ngeom;++k){
            int b=m->geom_bodyid[k];
            if(b!=body.l[0].palm&&b!=body.l[1].palm&&b!=body.l[0].fore&&b!=body.l[1].fore)continue;
            bool place=phaseUp==11||phaseUp==12;
            m->geom_priority[k]=place?3:0;
            m->geom_friction[3*k]=place?.18:(b==body.l[0].palm||b==body.l[1].palm?1.:.76);
        }
    }
    void changePose(int mode);
    explicit Sim(Setup s={}):Sim(s,Field(s.stage)){}
    Sim(Setup s,Field surface):opt(s),field(std::move(surface)),body(field){
        char err[2048]={};
        mjVFS vfs;mj_defaultVFS(&vfs);
        mj_addBufferVFS(&vfs,"rig.xml",body.xml.data(),(int)body.xml.size());
        m=mj_loadXML("rig.xml",&vfs,err,sizeof err);mj_deleteVFS(&vfs);
        if(!m)throw std::runtime_error(err);
        body.bind(m);d=mj_makeData(m);n=(int)m->nv;
        mass=mj_getTotalmass(m);
        std::fill(contactAge.begin(),contactAge.end(),10.);
        for(auto &j:body.motor)d->qpos[j.qadr]=j.upright;
        for(int i:{LS,RS}){
            auto &k=body.l[i];double s=side(i);
            d->qpos[body.motor[k.hip].qadr]=(-12.-s*6)*rad;
            d->qpos[body.motor[k.ankle].qadr]=(-9.+s*6)*rad;
            d->qpos[body.motor[k.twist].qadr]=-17*rad;
        }
        mj_forward(m,d);sense();
        d->qpos[2]-=(feet[0].sole+feet[1].sole)*.5;
        mj_forward(m,d);sense();
        baseHeight=com.z;
        for(auto& f:feet){f.plant=f.p;f.touch=true;f.weight=mass*g*.5;}
        home=yaw=atan2(a[body.pelvis].x.y,a[body.pelvis].x.x);
        m->opt.gravity[2]=-g*opt.gravity;
        if(opt.stage==Stage::Well){
            d->qpos[2]=2.45;
            for(const auto& j:body.motor)d->qpos[j.qadr]=0;
            for(int i:{LS,RS}) d->qpos[body.motor[body.l[i].ab].qadr]=PI/2;
            m->opt.gravity[2]=0;opt.gravity=0; fighting=false;
            mj_forward(m,d);sense();
        }
    }
    // Preserve the integrator's warm start, velocities and active reflexes.
    // Capturing these once avoids settling another rig between two hits.
    struct Neutral {
        ControllerState controller;
        Setup setup;
        vector<mjtNum> state;
    };
    void capture(Neutral& dst)const{
        dst.controller=*this;dst.setup=opt;
        dst.state.resize(mj_stateSize(m,mjSTATE_INTEGRATION));
        mj_getState(m,d,dst.state.data(),mjSTATE_INTEGRATION);
    }
    void restore(const Neutral& src){
        if((int)src.state.size()!=mj_stateSize(m,mjSTATE_INTEGRATION))throw std::runtime_error("Incompatible physics state");
        static_cast<ControllerState&>(*this)=src.controller;
        opt=src.setup;
        m->opt.gravity[2]=-g*opt.gravity;grips();
        if(m->ngeom && m->geom_type[0]==mjGEOM_PLANE){
            m->geom_priority[0]=0;
            m->geom_friction[0]=.80;m->geom_solref[1]=1.;
        }
        mj_resetData(m,d);
        mj_setState(m,d,src.state.data(),mjSTATE_INTEGRATION);
        mj_forward(m,d);sense();
    }
    Sim(const Sim&)=delete;
    ~Sim(){if(d)mj_deleteData(d);if(m)mj_deleteModel(m);}
    int N()const{return (int)body.motor.size();}
    double q(int j)const{return d->qpos[body.motor[j].qadr];}
    double dq(int j)const{return d->qvel[body.motor[j].dof];}
    V pointVel(int b,V p)const{return vel[b]+cross(omega[b],p-a[b].p);}
    V head()const{return a[body.skull].point({0,0,.075});}
    V palm(int i)const{return a[body.l[i].palm].point({0,0,-.096});}
    string label(int b)const{return b>0?mj_id2name(m,mjOBJ_BODY,b):"base";}
    void sense(){
        mj_subtreeVel(m,d);
        com=V(d->subtree_com+3);cv=V(d->subtree_linvel+3);L=V(d->subtree_angmom+3);
        for(int i=1;i<m->nbody;i++){
            a[i]=Frame(d->xmat+9*i,d->xpos+3*i);
            double t[6]; mj_objectVelocity(m,d,mjOBJ_BODY,i,t,0);vel[i]=V(t+3);omega[i]=V(t);
        }
        for(int i:{LS,RS}){
            auto &f=feet[i];int b=body.l[i].foot;
            f.p=a[b].point({.025,0,-.087});f.v=pointVel(b,f.p);f.w=omega[b];f.forward=a[b].x;
            f.sole=f.p.z-.10*abs(a[b].x.z)-.055*abs(a[b].y.z);
        }
        tilt=acos(clamp(a[body.rib].z.z,-1.,1.));
    }
    void monitor(){
        std::fill(forces.begin(),forces.end(),0.);
        std::fill(loadsZ.begin(),loadsZ.end(),0.);
        impact=0.;slip=0.;
        double best[MAXB]{};
        int idx[MAXB]{};
        for(int j=0;j<d->ncon;j++){
            const auto &c=d->contact[j];
            int b0=m->geom_bodyid[c.geom[0]],b1=m->geom_bodyid[c.geom[1]],b=b0+b1;
            if(b0&&b1)continue;
            if(!b||c.efc_address<0)continue;
            double u[6];mj_contactForce(m,d,j,u);
            V nrm=V(c.frame)*(b0?-1:1);
            double vz=-dot(pointVel(b,V(c.pos)),nrm);
            forces[b]+=u[0];
            loadsZ[b]+=u[0]*max(0.,nrm.z);
            if(abs(nrm.z)<.45 && u[0]>180)blocked=true;
            if(vz>best[b]&&u[0]>15.){best[b]=vz;idx[b]=j;}
            if(u[0]>38.)slip=max(slip,(pointVel(b,V(c.pos))+vz*nrm).len());
        }
        for(int b=1;b<m->nbody;b++){
            contactAge[b]+=dt; bruises[b]*=exp(-dt*4.2);
            if(best[b]>.75&&contactAge[b]>.047 && forces[b]>70.){
                auto &c=d->contact[idx[b]];
                V nrm=V(c.frame)*(m->geom_bodyid[c.geom[0]]?-1.:1.);
                double h=best[b];events.push_back({V(c.pos),nrm,h,slip,forces[b],b});
                impact=max(impact,h);bruises[b]=max(bruises[b],sat(h*.21));
                contactAge[b]=0;groundHits++;
                if(abs(nrm.z)<.45 && (b==body.l[0].palm||b==body.l[1].palm))wallStops++;
                if(h>1.75)limbHit(b,nrm,h);
            }
        }
        impactPeak=max(impactPeak,impact);
        if(impact>1.65)impactSince=0.;
        for(auto &c:events){
            auto isPalm=[&](int i){auto &l=body.l[i];return c.part==l.palm||c.part==l.fore;};
            if(c.part==body.skull){skullPeak=max(skullPeak,c.impact);if(firstSkull<0.)firstSkull=time;}
            if((isPalm(0)||isPalm(1))&&firstPalm<0.)firstPalm=time;
            if(firstGround<0.&&c.part<body.l[0].thigh){firstGround=time;firstContact=c.part;}
        }
        for(int i:{LS,RS}){
            auto &l=body.l[i];
            double p=forces[l.palm]+forces[l.fore];
            handPush[i]=approach(handPush[i],p,40.,dt);
            if(p>82.&&reachMix>.25 && !caught[i]){caught[i]=true;guards++;}
            if(p<15. && handPush[i]<14.)caught[i]=false;
            palmShare+=p*dt;
        }
        double total=0;
        for(int i:{LS,RS}){
            auto &f=feet[i];auto &l=body.l[i];
            double z=loadsZ[l.foot]+loadsZ[l.toes];total+=z;
            f.weight=approach(f.weight,z,70,dt);
            f.off=z>12.?0:f.off+dt;
            f.touch=f.off<.026;
        }
        support=approach(support,total/(mass*g),35,dt);
    }
    void limbHit(int b,V dir,double magnitude){
        for(int j=0;j<N();j++){
            int k=body.motor[j].body;
            double w=(k==b?1.:(m->body_parentid[b]==k?.44:(m->body_parentid[k]==b?.35:0.)));
            reflex[j].pain=max(reflex[j].pain,sat(magnitude*.19)*w);
        }
    }
    void loadAt(int b,V p,V J,V torsion={},double span=.052){
        loads.push_back({b,a[b].local(p),J,torsion,0,span});
    }
    void hit(int b,V p,V J,bool spread=false);
    void trigger(Event event,double scale=1.,int flip=1);
    void external(){
        for(auto &h:loads){
            double t=(h.age+.5*dt)/h.span;
            double w=(1.-cos(2*PI*sat(t)))/h.span;
            V F=h.J*w,T=h.rot*w,p=a[h.b].point(h.off);
            mj_applyFT(m,d,F.ptr(),T.ptr(),p.ptr(),h.b,d->qfrc_applied);
            h.age+=dt;
        }
        std::erase_if(loads,[](const Load&h){return h.age>=h.span;});
        if(drag.b){
            V p=a[drag.b].point(drag.off);
            V F=((drag.p-p)*2850+(drag.v-pointVel(drag.b,p))*119).cap(1830)*drag.gain;
            mj_applyFT(m,d,F.ptr(),V{}.ptr(),p.ptr(),drag.b,d->qfrc_applied);
        }
    }
    void intent();
    void walkPlan();
    void guideMuscles();
    void standing();
    void balanceForces(double w0);
    void fallen();
    void muscles();
    void step(){
        events.clear();blocked=false;
        std::fill(d->qfrc_applied,d->qfrc_applied+n,0.);
        grips();mj_step1(m,d);sense();
        intent();
        if(fighting) standing();else fallen();
        muscles();external();
        mj_step2(m,d);
        monitor();
        tick++;time=d->time;
        if(!std::isfinite(com.z)||d->time+dt<tick*dt)fault++;
    }
};
}
#include "control.hpp"

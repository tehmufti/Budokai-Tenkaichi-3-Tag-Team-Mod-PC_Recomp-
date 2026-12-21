#pragma once
#include "retarget.hpp"

namespace motion {
constexpr double stepSeconds=1./30.;
// The controller owns launch and air travel. Reconstruct the landing in
// metres, then return only the rolling speed missing from its ground slide.
struct Flight {
    struct Sample {
        V root,hip;
        Frame body;
        V path,spin;
        int act=0,tick=0;
    } last;
    int age=0,groundAge=0,lastHeld=-999;
    bool thrown=false,grounded=false,wall=false;
    double strength=0,roll=0,exit=0;
    V velocity,aim;
    V flightLine,along;
    double approachSpeed=0,descent=0,added=0,slideCredit=0,preRoll=0,peakRun=0;
    bool buckle=false;
    void track(V path){
        const double v=path.flat().len();
        if(v>.08){
            flightLine=path.flat()/v;
            approachSpeed=max(v,.987*approachSpeed);peakRun=max(v,peakRun);
        }
        if(path.z<0)descent=max(-path.z,descent*.96);
    }
    static bool held(int a){return a==0xb8||a==0xba||a==0xbc;}
    static bool coupled(int a){return a>=0xb4&&a<=0xbc;}
    static bool sailing(int a){
        return a==0xce||a==0xd4||a==0xd5||a==0xd6||a==0xdf||a==0xd9;
    }
    static bool stagger(int a){
        return a==0xbd||(a>=0xc0&&a<=0xca)||(a>=0xcf&&a<=0xd1);
    }
    static bool down(int a){
        return a==0xcd||a==0xd2||a==0xd8||(a>=0xda&&a<=0xde)||a==0xe7;
    }
    static bool gettingUp(int a){return a==0xd7||(a>=0xe1&&a<=0xe6);}
    static bool protectedPose(int a){
        return a==0xd3||a==0xe0||coupled(a);
    }
    Sample read(Hierarchy &rig,const LabActor &a,int now){
        Sample next{};
        next.root=read3(a.p);
        next.hip=rig.pos(3);
        next.body=rig.measured(3);
        next.act=a.act;next.tick=now;
        if(last.tick&&now==last.tick+1){
            next.path=next.root-last.root;
            if(!sane(next.path)||next.path.len()>38.)next.path={};
            V turn=angleError(last.body,next.body)*30.;
            next.spin=mix(last.spin,turn.cap(12.),.52);
        }
        if(held(a.act))lastHeld=now;
        return next;
    }
    static void spinTo(Sim &s,Frame orientation,V rate){
        auto q=fromFrame(orientation);
        s.d->qpos[3]=q.w;
        V w=orientation.localDir(rate);
        for(int i=0;i<3;++i){
            s.d->qpos[4+i]=q.v[i];s.d->qvel[3+i]=w[i];
        }
        mju_normalize4(s.d->qpos+3);
    }
    static void forward(Sim &s){
        mj_forward(s.m,s.d);s.sense();
    }
    static void set(Sim &s,int joint,double angle,double pull=1.){
        auto &m=s.body.motor[joint];
        s.d->qpos[m.qadr]=mix(s.q(joint),clamp(angle,m.lo+.014,m.hi-.014),pull);
    }
    // Reconstruct the actual pose on release. Limb directions come from
    // this costume, so even a throw swung under the attacker's arm starts
    // from the correct side. Keep a small reserve before every joint limit.
    static void inherit(Sim &s,Hierarchy &rig,const Frame &system,V rate,bool tossed){
        const auto &b=s.body;
        std::fill(s.d->qvel,s.d->qvel+s.n,0.);
        s.d->qpos[0]=s.d->qpos[1]=0.;
        s.d->qpos[2]=5.;
        const Frame root=rev(system)*rig.measured(3);
        spinTo(s,root,rate);
        auto fitCore=[&](int j,int parent,int child,double w){
            auto rel=rev(rig.measured(parent))*rig.measured(child);
            set(s,j,atan2(-rel.y.x,rel.y.y),w);
            set(s,j+1,asin(clamp(rel.y.z,-1.,1.)),w);
            set(s,j+2,atan2(-rel.x.z,rel.z.z),w);
        };
        fitCore(b.ls,3,16,.74);fitCore(b.ts,16,17,.76);
        fitCore(b.cs,17,46,.51);fitCore(b.head,46,47,.45);
        for(int k:{LS,RS}){
            const auto &l=b.l[k];
            const int leg=k?9:13,arm=k?19:33;
            auto unit=[&](int i){return (rig.pos(i+1)-rig.pos(i)).unit();};
            auto arc=[&](int i){return acos(clamp(dot(unit(i),unit(i+1)),-1.,1.));};
            V thigh=rig.measured(3).localDir(unit(leg));
            V upper=rig.measured(17).localDir(unit(arm));
            auto bend=arc(arm);
            double flex=atan2(upper.x,-upper.z),ab=asin(clamp(side(k)*upper.y,-1.,1.));
            if(flex<-PI*.5){flex+=PI; ab=PI-ab;}
            if(flex>PI*.5 && ab>.55){flex-=PI; ab=PI-ab;}
            set(s,l.hip,atan2(-thigh.x,-thigh.z),.88);
            set(s,l.out,asin(clamp(side(k)*thigh.y,-1.,1.)),.84);
            set(s,l.knee,arc(leg),.92);
            set(s,l.flex,flex,.84);set(s,l.ab,ab,.82);set(s,l.bend,bend,.93);
            auto fore=rig.measured(17).localDir(unit(arm+1));
            V plane=Frame::roll(-side(k)*s.q(l.ab)).dir(Frame::pitch(s.q(l.flex)).dir(fore));
            if(bend>.22)set(s,l.twist,atan2(plane.y*side(k),plane.x),.55);
            s.d->qvel[b.motor[l.bend].dof]=(tossed?-1.:.6)*side(k);
        }
        s.opt.recover=false;
        s.m->opt.gravity[2]=0;
        if(s.fighting)s.loseFooting();
        s.air=.065;
        for(auto &f:s.feet){f.weight=0.;f.touch=false;f.off=.1;}
        std::fill(s.forces.begin(),s.forces.end(),0.);
        forward(s);
    }
    // Distance from the lowest actual collision shape to the support plane.
    // Limb axes matter here, especially when leading with an outstretched arm.
    static double clearance(const Sim &s){
        double gap=1e6;
        for(int j=0;j<s.m->ngeom;j++){
            if(!s.m->geom_bodyid[j]||!s.m->geom_contype[j])continue;
            auto r=s.d->geom_xmat+j*9;
            auto u=s.m->geom_size+j*3;
            double h=s.m->geom_type[j]==mjGEOM_BOX?
                abs(r[6])*u[0]+abs(r[7])*u[1]+abs(r[8])*u[2]:u[0]+abs(r[8])*u[1];
            gap=min(gap,s.d->geom_xpos[j*3+2]-h);
        }
        return gap;
    }
    static V route(V path){
        // Game units per tick are enormous on a super smash. The character
        // controller owns that whole translation. Saturate only the apparent
        // wind/deflection speed used in the local secondary-motion solve.
        double h=path.len();
        return path.unit()*(6.15*(1.-exp(-h/7.)));
    }
    void begin(Sim &s,Hierarchy &rig,Frame map,const Sample &now,const LabActor &a,double force,int dmg){
        age=groundAge=0;grounded=wall=false;exit=0;
        thrown=now.tick-lastHeld<=3;
        strength=clamp(.8+.24*sat(dmg/1450.)+(thrown?.09:0.),.8,1.2)*force;
        V motion=map.localDir(now.path);
        if(motion.len()<.4)motion=map.localDir(last.path);
        if(motion.len()<.4)motion=-X*6.;
        buckle=false;peakRun=preRoll=added=slideCredit=descent=approachSpeed=0;flightLine={};
        track(motion);
        velocity=route(motion);
        aim=motion.unit();
        double twist=dot(map.localDir(last.spin),Z);
        roll=abs(twist)>.4?sign(twist):((a.node==9||a.node==19||a.node==13)?-1.:1.);
        V w=thrown?map.localDir(last.spin).cap(4.3)*.54:V{};
        if(now.act==0xd6)w+=Z*(roll*5.3);
        w+=cross(Z,aim)*(thrown?.76:.25)+V(.32*roll,-.2,.34*roll);
        inherit(s,rig,map,w.cap(5.3),thrown);
        auto &b=s.body;
        V impulse=(aim+Z*.075).unit()*((thrown?53.:81.)*strength);
        V contact=s.a[b.rib].point({.10,roll*.075,.097});
        s.hit(b.rib,contact,impulse,true);
        // Apply the hand's release at the trailing leg. A blow to the torso
        // instead compresses it and leaves both shins and hands free to lag.
        if(thrown){
            auto &leg=b.l[roll>0?1:0];
            s.loadAt(leg.calf,s.a[leg.foot].p,aim*(-12.*strength),{},.095);
        }
        s.opt.seed=unsigned(now.tick*23+a.anim*71+a.node+2);
    }
    void redirect(Sim &s,Frame map,const Sample &now,const LabActor &a,int damage,double power){
        V dir=map.localDir(now.path).unit();
        if(std::isfinite(a.direction)&&std::isfinite(a.launch2)){
            double elev=clamp(-double(a.launch2),-1.37,1.37);
            V shot=map.localDir(V{sin(a.direction)*cos(elev),-sin(elev),cos(a.direction)*cos(elev)});
            dir=mix(dir,shot,.82).unit();
        }
        const Body &b=s.body;
        int id=a.node>=46&&a.node<=51?b.skull:a.node==3||a.node==16?b.lower:b.rib;
        V center=s.a[id].point({.062,roll*.068,id==b.rib?.1:.028});
        s.hit(id,center,dir*(power*clamp(19.+.038*damage,20.,82.)),true);
        aim=dir;
    }
    void driveAir(Sim &s,Frame map,const Sample &now,const LabActor &a){
        double floorDist=(a.ground[1]-a.p[1]);
        V v=map.localDir(now.path);
        if(!wall && now.act!=0xe7) track(v);
        V next=route(v);
        // Preserve relative joint velocity when the centre of mass is rebased.
        // Turns and glancing blows drive real offset impulses at the leading
        // shoulder instead of rotating a whole frozen model with the path.
        V dv=next-velocity;
        if(age>1 && dv.len()>1.1 && (v.len()>.15||a.act==0xe7)){
            int part=s.body.l[roll>0?LS:RS].shoulder;
            s.loadAt(part,s.a[part].p,dv.cap(3.7)*(6.5*strength),{},.060);
        }
        if(v.len()>.08)velocity=next;
        if(a.act==0xe7 && !wall){
            wall=true;
            s.loadAt(s.body.rib,s.a[s.body.rib].p,(-aim+Z*.22)*(48.*strength),{},.072);
        }
        V wind=mix(velocity,aim*4.,.10);
        double factor=min(1.,wind.len()/4.)*(thrown?1.:.81);
        for(int j:{LS,RS}){
            auto &l=s.body.l[j];
            auto pull=[&](int id,V point,double load){
                V rel=wind+s.pointVel(id,point)-s.cv;
                s.loadAt(id,point,rel.cap(6.)*(-load*factor*stepSeconds),{},stepSeconds);
            };
            pull(l.fore,s.palm(j),.94);pull(l.calf,s.a[l.foot].p,2.05);
        }
        V delta=velocity-s.cv;
        for(int k=0;k<3;k++)s.d->qvel[k]+=delta[k];
        // Give the protective controller a short look ahead as the real
        // floor approaches, but don't make contact until the game hits it.
        double gap=4.95;
        if((now.act==0xd9||wall)&&floorDist<90 && now.path.y>.3)
            gap=clamp((floorDist/max(1.,now.path.y))*.147+.41,.55,4.95);
        if(now.act==0xd9 && now.path.y>1. && !wall && approachSpeed>1.2){
            double remaining=floorDist/now.path.y;
            double start=smooth(12.,3.,remaining);
            s.rollIntent=start*.82;
            s.leadSide=roll;
            if(start>preRoll){
                V axis=cross(Z,flightLine);
                // A long fall is steeper than the initial knockback. A
                // trailing foot can roll over earlier than on a flat skid.
                double sweep=3.1+4.2*smooth(5.6,1.8,peakRun);
                changeVelocity(s,velocity,axis*((start-preRoll)*sweep));
                preRoll=start;
            }
        }
        s.d->qpos[2]+=gap-clearance(s);
        for(int k=0;k<2;k++)s.d->qpos[k]-=s.com[k];
        forward(s);
    }
    static void groundMaterial(Sim &s,double friction){
        if(s.m->ngeom && s.m->geom_type[0]==mjGEOM_PLANE){
            s.m->geom_priority[0]=3;
            s.m->geom_friction[0]=friction;
            s.m->geom_solref[1]=mix(.53,1.,smooth(5.,.9,s.cv.len()));
        }
    }
    static void changeVelocity(Sim &s,V translation,V spin){
        // Rotate about the COM. Applying angular speed at the pelvis alone
        // would accelerate the COM, especially with one leg extended.
        V rate=s.a[s.body.pelvis].localDir(spin);
        V delta=translation-s.cv-cross(spin,s.com-s.a[s.body.pelvis].p);
        for(int j=0;j<3;j++){s.d->qvel[j]+=delta[j];s.d->qvel[3+j]+=rate[j];}
        forward(s);
    }
    void touchDown(Sim &s,Frame map,const Sample &now,const LabActor &a){
        grounded=true;groundAge=0;
        s.m->opt.gravity[2]=-g;
        s.d->qpos[2]+=.036-clearance(s);
        forward(s);
        const V step=map.localDir(now.path);
        bool rebound=wall||a.act==0xe7;
        if(!rebound)track(step);
        along=flightLine;
        if(!along.len2())along=aim.flat().unit();
        if(!along.len2())along=-X;
        if(rebound){
            // The first frame at a wall may still be motion into it.
            V reflected=step.flat();
            if(reflected.len()>.12 && dot(reflected,along)<0)along=reflected.unit();
            else along=-along;
        }
        // A vertical spike can fold in place. Long low launches preserve
        // much more speed. At a wall use the game's deflected trajectory.
        double run=max(approachSpeed,peakRun*.84);
        double speed=12.6*(1.-exp(-run/3.15))*sqrt(strength);
        if(!rebound)speed+=min(1.,run)*smooth(1.,6.,descent)*1.4;
        if(rebound)speed=clamp(speed*.52,1.8,5.4);
        const double vertical=rebound?2.9:2.2+4.5*(1.-exp(-descent/7.8));
        V axis=cross(Z,along);
        V spin=s.omega[s.body.pelvis];
        // Turn a portion of forward momentum into a shoulder roll, biased
        // by the side that already leads, before contact takes the rest.
        double leading=dot(s.a[s.body.rib].y,along);
        s.leadSide=abs(leading)>.28?sign(leading):roll;
        double rate=speed*1.29;
        double prior=dot(spin,axis);
        V turn=axis*clamp(rate-prior*.84,0.,15.)+along*(s.leadSide*rate*.17);
        V land=along*speed-Z*vertical;
        changeVelocity(s,land,turn);
        s.rollIntent=smooth(1.5,6.,speed);
        groundMaterial(s,.59);
        s.impactSince=1.;
    }
    void carry(Sim &s,Frame map,double units,const Sample &now,LabActor &a){
        double speed=dot(s.cv.flat(),along);
        double spin=dot(s.omega[s.body.rib],cross(Z,along));
        a.spin=float(spin);a.pace=float(speed);
        a.travel=float(added);
        V line=map.dir(along);
        // Subtract last tick's surviving impulse to avoid alternately
        // overdriving and braking. Native bounce and slide keep priority.
        double native=max(0.,dot(now.path,line)-slideCredit);
        slideCredit=0;
        if(!(a.flags&LAB_FLOOR)||a.flags&LAB_WALL||exit>0||groundAge>55||
           (a.act!=0xd8&&(a.act<0xdb||a.act>0xde))||speed<.7)return;
        double desired=speed*clamp(units,7.,12.)*stepSeconds;
        double top=buckle?1.:2.95;
        double add=min(clamp(desired-native,0.,top),max(0.,(buckle?11.:64.)-added));
        if(!std::isfinite(add)||add<.05)return;
        V remaining=read3(a.v);remaining.y=0;
        if(remaining.len()>.05&&dot(remaining,line)<0.)return;
        if(remaining.len()>add)add=remaining.len();
        else write3(a.carry,line*add);
        slideCredit=add;
        added+=add;
    }
};
}

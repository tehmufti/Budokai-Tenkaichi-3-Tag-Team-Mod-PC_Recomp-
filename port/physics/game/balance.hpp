#pragma once
#include "lift.hpp"

namespace motion {
// Physical support runs through the native stagger, stomach stun and idle
// between contacts. No hit history, combo score or scheduled collapse.
struct Balance {
    bool engaged=false;
    StunLift lift;
    double exhaustion=0.,injury=0.;
    static bool broken(int act){return act==0xea;}
    static bool exhausted(const LabActor &a){return broken(a.act)||(a.flags&LAB_EXHAUSTED);}
    static double fraction(const LabActor &a){return a.maxHp>0?sat(double(a.hp)/a.maxHp):1.;}
    static double fatigue(const LabActor &a){return sat(1.-fraction(a)/.30);}
    static double response(const LabActor &a){
        // Near the threshold ease into full-body reactions. Below it,
        // carry more impulse and leave less torque in reserve, never
        // schedule a knockdown based on a counter or amount of damage.
        return exhausted(a)||fraction(a)<=.30?1.:0.;
    }
    static double vulnerability(const LabActor &a){
        return min(1.28,1.+.20*fatigue(a)+.062*smooth(.125,.68,fatigue(a))+(exhausted(a)?.11:0.));
    }
    double stagger=0.,crumple=0.,hold=0.,depart=0.;
    V planted,relative,previousRoot;
    double shield[2]{},space=0,carried=0;
    void clear(){ *this=Balance{}; }
    static bool normal(int act){return act==0xc0||act==0xc1;}
    static bool stunned(int act){return act==0xcb||act==0xcc;}
    static bool rest(int act){return act==11||act==0x43;}
    static bool standing(int act){return normal(act)||stunned(act)||broken(act)||rest(act);}
    static bool available(const LabActor &a){
        return (a.flags&LAB_FLOOR) && abs(a.ground[1]-a.p[1])<.8;
    }
    // Once the solver is actually going down, let the engine know. This
    // only changes the recovery action. It never applies a force or pose.
    bool notify(const Sim& s,const LabActor &a,const LabActor &op)const{
        if(!engaged||s.fighting||lift.rising||!available(a)||!standing(a.act)||op.scene)return false;
        if(response(a)==0. && stagger<.18 && exhaustion<.18 && crumple<.18)return false;
        if(a.frozen||op.frozen||(a.flags&LAB_QUEUE)||(op.flags&LAB_QUEUE))return false;
        if(a.next!=-1&&a.next!=11)return false;
        if((op.flags&LAB_TRIANGLE) && !stunned(a.act) && s.contactSince>.07)return false;
        if(op.act==0x44 && op.next!=11)return false;
        if(op.next!=-1 && op.next!=11 && !Flight::stagger(op.act))return false;
        if(!rest(op.act) && op.act!=0x44 && !(stunned(a.act)&&op.act==0x60) && s.contactSince>.05)return false;
        return s.a[s.body.pelvis].p.z<.62 || s.contactSince<.05;
    }
    // During an unopposed stagger, follow the motion the legs actually
    // managed, bounded to a short retreat. Leave contact timing and range
    // to the game while the attacker can still queue another move.
    void follow(Sim& s,const Frame &map,double unit,V delta,LabActor &a,const LabActor &op){
        if((response(a)<.01 && stagger<.10 && exhaustion<.10)||!rest(a.act)||!rest(op.act)||a.frozen||op.frozen||a.next!=-1||op.next!=-1||
           (a.flags&(LAB_QUEUE|LAB_WALL|LAB_TRIANGLE|LAB_ATTACK))||
           (op.flags&(LAB_QUEUE|LAB_TRIANGLE|LAB_ATTACK))||!available(a)||
           !s.fighting||s.speed<.27||carried>=unit*.81||depart>.38)return;
        V v=map.dir(s.cv.flat());
        V away=read3(a.p)-read3(op.p);away.y=0.;away=away.unit();
        double excess=dot(delta,v.unit())/unit;
        if(dot(away,v)<.06||excess<.052)return;
        V move=v.cap(1.9)*(unit*stepSeconds*smooth(.05,.16,excess));
        move=move.cap(min(.53,unit*.81-carried));
        if(move.len()<.035||move.len()<=read3(a.v).len())return;
        write3(a.carry,move);carried+=move.len();
    }
    void begin(Sim& s,V origin){
        clear();engaged=true;planted=origin;previousRoot=origin;
        s.opt.recover=false;
        injury=0.;
        s.drive.enabled=s.opt.mode==Active;
    }
    // Keep the local solver off the ground during the game's hover action.
    // Its centre is relative to the moving native root, never the stage floor.
    void contact(Sim &s,bool airborne){
        auto &d=s.drive;
        if(!d.enabled||airborne==d.hover)return;
        d.hover=airborne;d.catching=false;
        if(!airborne)for(auto &l:s.body.l)d.blend[l.hip]=d.blend[l.out]=d.blend[l.knee]=0.;
        s.walk={};s.air=0;
        s.m->opt.gravity[2]=airborne?0.:-g;
        s.d->qpos[2]+=(airborne?2.4:.015)-Flight::clearance(s);
        for(auto &foot:s.feet){foot.touch=false;foot.off=.04;foot.weight=0.;}
        Flight::forward(s);
    }
    void hover(Sim &s){
        if(!s.drive.hover)return;
        // The native root already accounts for all displacement. Preserve
        // joint momentum, with a damped restoring moment from flight control.
        V desired=angleError(s.a[s.body.pelvis],Frame::yaw(s.home)*s.drive.hips);
        V torque=(desired*184.-s.omega[s.body.pelvis]*51.).cap(185.);
        V center=s.a[s.body.pelvis].p;
        s.loadAt(s.body.pelvis,center,{},torque*stepSeconds,stepSeconds);
        V delta=s.cv*(-.30);
        for(int k=0;k<3;++k){
            s.d->qpos[k]+=V(0,0,3.4)[k]-center[k];
            s.d->qvel[k]+=delta[k];
        }
        Flight::forward(s);
    }
    // Use each motion's actual torso, head, shoulder and elbow tracks as
    // bounded joint goals. The chest target is limited so that a doubled-
    // over posture need not put the whole centre of mass beyond the toes.
    void pose(Sim& s,Hierarchy &rig,const Frame &map,const LabActor &a){
        auto &d=s.drive;
        auto &b=s.body;
        const bool stun=stunned(a.act);
        const bool recoil=normal(a.act);
        exhaustion=approach(exhaustion,exhausted(a)?1.:0.,exhausted(a)?16.:8.,stepSeconds);
        injury=approach(injury,response(a),response(a)>injury?17.:9.,stepSeconds);
        if(s.opt.mode==Active)
            s.opt.strength=clamp(1.09-.09*response(a)-.085*fatigue(a)-.048*smooth(.125,.68,fatigue(a))-.065*exhaustion,.835,1.09);
        // A short step can still catch a tired fighter. Repeated, long
        // recovery steps need force in reserve to lift and swing the free
        // leg. Fade that range in without spoiling the original stun lift.
        d.fatigue=smooth(.115,.98,fatigue(a));
        stagger=approach(stagger,stun?1.:0.,stun?16.:9.,stepSeconds);
        double fold=0;
        if(!d.enabled||!s.fighting)return;
        V root=read3(a.p);
        V path=map.localDir(root-previousRoot).flat()/(rig.units*stepSeconds);
        previousRoot=root;
        V goal=map.localDir(root-planted).flat()/rig.units;
        V seek=goal-(s.feet[0].p+s.feet[1].p).flat()*.5;
        V travel=(seek*1.63+path.cap(.62)*.71).cap(.55);
        if(dot(travel,seek)<0.)travel*=.5;
        // The native exhausted loop supplies the sway. Keep the centre
        // above the stance by shifting load or planting the free foot.
        V sway=map.localDir(rig.pos(17)-rig.pos(3)).flat()/rig.units;
        V brace=(sway*1.55).cap(.31)*exhaustion;
        d.travel=mix(d.travel,travel*stagger+brace,.38);
        double strength=stun?.96:recoil?.57:.24+exhaustion*.59;
        // The stepper has first call on the torso when angular momentum
        // starts carrying it past the base of support.
        strength*=1.-.48*d.pressure;
        auto local=[&](int i){return rev(map)*rig.measured(i);};
        auto aim=[&](Frame &dst,int id,double gain,double maxPitch){
            auto axis=local(id);
            double pitch=clamp(atan2(axis.z.x,axis.z.z),-.56,maxPitch);
            double roll=clamp(-asin(clamp(axis.z.y,-1.,1.)),-.39,.39);
            double yaw=clamp(atan2(-axis.y.x,axis.y.y),-.68,.68);
            Frame guide=Frame::yaw(yaw*gain)*Frame::roll(roll*gain)*Frame::pitch(pitch*gain);
            dst=lerpPose(dst,guide,.49);
        };
        aim(d.hips,3,stun?.36:recoil?.26:.12+.27*exhaustion,.90);
        aim(d.chest,17,stun?.67:recoil?.41:.16+.53*exhaustion,1.03);
        aim(d.skull,47,stun?.85:recoil?.47:.20+.63*exhaustion,1.28);
        auto joint=[&](int j,double goal,double blend){
            auto &m=b.motor[j];
            d.angles[j]=mix(d.angles[j],clamp(goal,m.lo+.038,m.hi-.038),.59);
            d.blend[j]=blend;
        };
        auto core=[&](int j,int parent,int child){
            auto rel=rev(rig.measured(parent))*rig.measured(child);
            joint(j,atan2(-rel.y.x,rel.y.y),strength*.57);
            joint(j+1,asin(clamp(rel.y.z,-1.,1.)),strength*.65);
            joint(j+2,atan2(-rel.x.z,rel.z.z),strength*.69);
        };
        core(b.ls,3,16);core(b.ts,16,17);core(b.cs,17,46);core(b.head,46,47);
        Frame rib=rig.measured(17);
        for(int i:{LS,RS}){
            const auto &l=b.l[i];
            if(d.hover){
                int leg=i?9:13;
                V u=rig.measured(3).localDir(rig.pos(leg+1)-rig.pos(leg)).unit();
                V v=rig.measured(3).localDir(rig.pos(leg+2)-rig.pos(leg+1)).unit();
                joint(l.hip,atan2(-u.x,-u.z),.82);
                joint(l.out,asin(clamp(side(i)*u.y,-1.,1.)),.71);
                joint(l.knee,acos(clamp(dot(u,v),-1.,1.)),.85);
            }
            int arm=i?19:33;
            V u=rib.localDir(rig.pos(arm+1)-rig.pos(arm)).unit();
            V v=rib.localDir(rig.pos(arm+2)-rig.pos(arm+1)).unit();
            double bend=acos(clamp(dot(u,v),-1.,1.));
            double flex=atan2(u.x,-u.z),ab=asin(clamp(side(i)*u.y,-1.,1.));
            if(flex<-PI*.5){flex+=PI;ab=PI-ab;}
            if(flex>PI*.5&&ab>.6){flex-=PI;ab=PI-ab;}
            V wrist=rib.localDir(rig.pos(arm+2)-rig.pos(17))/rig.units;
            // When the recorded wrist approaches the stomach, let the
            // bent elbow brace against the torso, then relinquish the hand
            // if it is needed to brace the fall.
            double cover=smooth(.65,.28,wrist.len())*stagger;
            double recoil=smooth(.24,.034,s.strike.age)*(s.weak==i?.55:.23);
            double protect=stagger*(.91-.46*d.pressure)*(1.-recoil);
            // The hand nearest the contact folds in first. Let the
            // opposite arm counterbalance the corrective step.
            double within=1.-smooth(.23,.98,s.strike.age);
            double followHand=i==s.weak?1.:1.-.31*within;
            double wrap=max(cover*.93,protect*followHand);
            shield[i]=approach(shield[i],wrap,11.,stepSeconds);
            fold=max(fold,shield[i]);
            V goal=V(.015,.21*side(i),.24)+u*.308+v*.257;
            goal=mix(goal,V(.204,side(i)*.138,i==LS?.0:.071),shield[i]);
            d.hand[i]=mix(d.hand[i],goal,.53);
            d.arm[i]=strength*(.48+.51*shield[i]);
            double follow=strength*(1.-.37*s.flinch)*(1.-.46*d.pressure);
            V plane=Frame::roll(-side(i)*ab).dir(Frame::pitch(flex).dir(v));
            joint(l.flex,flex,follow);joint(l.ab,ab,follow);
            joint(l.bend,bend,follow);
            joint(l.twist,atan2(plane.y*side(i),plane.x),follow*smooth(.14,.47,bend));
        }
        d.clutch=fold;
        double low=sat((.97+rig.pos(3).y/rig.units-a.p[1]/rig.units)*4.);
        d.bend=approach(d.bend,stagger*(.038+.022*low+.026*fold)+.034*low+.048*exhaustion,13.,stepSeconds);
    }
};
}

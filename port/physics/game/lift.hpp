#pragma once
#include "flight.hpp"
namespace motion {
// A body blow keeps the action root on the ground in both games. Its
// vertical arc lives entirely in the skeleton. Follow this costume's arc
// instead of guessing a duration from hit frames, game speed or hit stop.
struct StunLift {
    bool rising=false,tracked=false;
    double high=-100.,clearance=0.,lastClock=0.,blend=1.;
    V hip,rate;
    int frames=0;
    void arm(){*this=StunLift{};rising=true;blend=0.;}
    double weight()const{return smooth(0.,1.,blend);}
    bool sample(const Hierarchy &rig,const Frame &map,const LabActor &a,bool stun,bool struck){
        if(!rising){
            blend=min(1.,blend+(struck?.30:.127));
            return false;
        }
        if(!stun&&!tracked&&!struck&&++frames<4)return false;
        if(stun&&!struck){
            double h=(a.p[1]-rig.pos(3).y)/rig.units;
            double sole=(a.p[1]-max(rig.pos(11).y,rig.pos(15).y))/rig.units;
            clearance=clamp(sole-.117,0.,.49);
            if(tracked){
                V estimate=map.localDir(rig.pos(3)-hip)/(rig.units*stepSeconds);
                rate=mix(rate,estimate.cap(2.2),.60);
            }
            double drop=high-h;
            bool over=tracked && clearance>.085 && drop>.002 && a.clock>lastClock;
            high=max(h,high);lastClock=a.clock;hip=rig.pos(3);tracked=true;
            // If a costume has no rise, do not wait through the whole stun.
            if(!over && !(a.clock>16. && clearance<.036) && a.clock<53. && ++frames<44)
                return false;
        }
        rising=false;blend=struck?.24:.10;
        return true;
    }
    void release(Sim &s,const Frame &map,const Flight::Sample &now,double firmness){
        // Unweight the soles at their actual height. The same simulated
        // torso and arms that tracked the lift continue through the catch.
        auto &b=s.body;
        s.air=0.;s.walk={};s.drive.hover=false;s.drive.catching=true;
        for(int j=6;j<s.n;j++)s.d->qvel[j]=clamp(s.d->qvel[j]*.16,-.78,.78);
        s.m->opt.gravity[2]=-g;
        // Match the lead sole to the capture point before making ground
        // contact. A small rig travels further in leg lengths for the same
        // authored knockback and needs its hips farther behind its feet.
        Frame pelvis=lerpPose(Frame::yaw(s.home),s.a[b.pelvis],.19);
        V path=rate.flat().cap(.64)*firmness+Z*clamp(rate.z,-1.5,.12);
        V spin=map.localDir(now.spin).cap(.24);
        Flight::spinTo(s,pelvis,spin);
        for(int i:{LS,RS}){
            auto &l=b.l[i];
            for(int j:{l.turn,l.hip,l.out,l.knee,l.roll,l.ankle,l.toe}){
                double u=b.motor[j].upright;
                if(j==l.hip)u=(-12.-side(i)*6.)*rad;
                if(j==l.ankle)u=(-9.+side(i)*6.)*rad;
                Flight::set(s,j,u,.88);
                s.d->qvel[b.motor[j].dof]*=.17;
                s.drive.blend[j]=0.;
            }
            auto &f=s.feet[i];
            f.touch=false;f.off=.04;f.weight=0.;
        }
        Flight::forward(s);
        s.d->qpos[2]+=max(.012,clearance)-Flight::clearance(s);
        Flight::forward(s);
        V foot=(s.feet[0].p+s.feet[1].p)*.5;
        V miss=foot-s.com-path*.11;
        double pitch=clamp(dot(miss,fwd(s.home))*.86,-.18,.31);
        if(abs(pitch)>.012){
            Flight::spinTo(s,pelvis*Frame::pitch(pitch),spin);
            Flight::forward(s);
            s.d->qpos[2]+=max(.012,clearance)-Flight::clearance(s);
            Flight::forward(s);
        }
        Flight::changeVelocity(s,path,(-s.L*.064).cap(1.8));
        for(auto &f:s.feet)f.plant=f.p;
    }
};
}

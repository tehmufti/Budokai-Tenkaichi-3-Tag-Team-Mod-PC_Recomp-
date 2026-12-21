#pragma once
namespace lab {
inline void Sim::hit(int b,V p,V J,bool spread){
    V axis=J.unit();
    double amount=J.len();
    if(amount<.01 || b<1 || b>=m->nbody)return;
    attempts=0;standRequest=false;
    strike={b,axis,p,0,amount};
    hitDir=axis;hitLocal=a[body.rib].local(p);
    if(abs(hitLocal.y)<.01)hitLocal.y=hash01(opt.seed+unsigned(tick))<.5?-.02:.02;
    weak=hitLocal.y>0?LS:RS;
    if(opt.mode!=Active&&fighting)loseFooting();
    flinch=max(flinch,sat(amount/102.));
    bruises[b]=1.;
    shock=max(shock,sat(amount/195.));
    limbHit(b,axis,amount*.059);
    // Spread a pressure wave over exposed links, making an offset impact
    // rotate the mass. The combined impulse is kept equal to the requested J.
    if(spread){
        double pulse=hash01(opt.seed+(unsigned)tick)*.048;
        loadAt(b,p,J*.48,{},.074);
        loadAt(body.pelvis,a[body.pelvis].p,J*.228,{},.075);
        for(int i:{LS,RS}){
            auto &k=body.l[i];double s=side(i);
            loadAt(k.shoulder,a[k.fore].p,J*(.085+s*pulse),{},.046);
            loadAt(k.thigh,a[k.calf].p,J*(.061-s*pulse*.4),{},.08);
            loadAt(k.fore,palm(i),J*(-s*pulse*.6),{},.061);
        }
    }else loadAt(b,p,J,{},b==body.skull?.044:.056);
}
inline void Sim::trigger(Event e,double k,int flip){
    int i=flip<0?1:0;
    V x=fwd(home),y=left(home)*double(flip);
    auto &l=body.l[i];
    V chest=a[body.rib].point({.06,.011*flip,.18});
    switch(e){
        case Event::Push: hit(body.rib,chest,k*(x*88+Z*1.8));break;
        case Event::Light: hit(body.rib,chest,k*(-x*22+y*8));break;
        case Event::Flank: hit(body.rib,a[l.shoulder].p,k*(y*(-74)+x*12-Z*6));break;
        case Event::Hook: hit(body.skull,head()+x*.044,k*(-x*34-y*32+Z*11));break;
        case Event::Knee: hit(l.thigh,a[l.calf].p+Z*.05,k*(-x*51-y*12-Z*33));break;
        case Event::Sweep: hit(l.calf,a[l.foot].p+Z*.12,k*(-y*42-x*76+Z*33));break;
        case Event::Blast: hit(body.rib,chest-y*.066,k*(x*338+y*49+Z*318),true);break;
        case Event::Trip: hit(body.rib,chest,k*(x*189+y*16-Z*10));break;
        case Event::Upper: hit(body.lower,a[body.lower].p+x*.09,k*(-x*223+y*37+Z*367),true);break;
        case Event::Test: hit(body.rib,chest,k*(-x*95+y*6));break;
        case Event::Fall: hit(body.rib,chest,k*(x*221-y*14+Z*103),true);break;
    }
}

inline void Sim::intent(){
    std::fill(tau.begin(),tau.end(),0.);
    shock=approach(shock,0.,3.9,dt);flinch=approach(flinch,0.,4.7,dt);
    strike.age+=dt;
    speed=cv.len();
    yaw=atan2(a[body.pelvis].x.y,a[body.pelvis].x.x);
    for(int j=0;j<N();++j){
        target[j]=body.motor[j].upright;tone[j]=1.;response[j]=1.;
        auto &r=reflex[j];r.pain*=exp(-dt*3.66);
    }
    double load=0;for(auto &f:feet)load+=f.weight;
    if(load<40)air+=dt;else air=0.;
    fallSense();
    // While descending from a body blow, the free limbs can tuck and
    // steer. Wait for ground reaction before asking a foot for support.
    if(drive.catching && (!fighting || load>32. || min(feet[0].sole,feet[1].sole)<.013))
        drive.catching=false;
    if((drive.hover||drive.catching)&&fighting){
        // The game can suspend a stunned fighter in the air. There's no
        // supporting foot or floor impulse in a hover.
        act=Act::Float;
        drive.pressure=approach(drive.pressure,smooth(1.85,7.,omega[body.rib].len()),16.,dt);
        return;
    }
    if(fighting){
        dob=max(0.,dob-dt);
        if(dob<=0 && tilt<.18 && strike.age>1.4)attempts=0;
        walkPlan();
        double h=com.z-field.height(com);
        double off=tilt/(PI*.5);
        double threshold=.28+.24*opt.strength;
        unstable=(off>threshold||h<.67||air>.156||cv.flat().len()>3.5) ? unstable+dt:max(0.,unstable-2.*dt);
        double miss=(cp-balance).len();
        double lean=abs(dot(a[body.rib].z,fwd(home)));
        double danger=max(miss-.47,(com.flat()-balance).len()-.31)+.12*max(lean-.3,0.);
        peril=approach(peril,smooth(.02,.32,danger),24.,dt);
        if(drive.enabled && opt.mode==Active){
            // Keep trying to take a step even if the capture point is outside
            // the first foot's range. A bent spine alone is not a fall. Only
            // switch to protecting the body once support has actually failed.
            V pelvis=a[body.pelvis].p;
            double height=pelvis.z-field.height(pelvis);
            double fall=dot(cv.flat(),(com.flat()-balance).unit());
            double escape=(com.flat()-balance).len();
            double up=a[body.pelvis].z.z;
            double vx=abs(dot(cv.flat(),fwd(home)));
            double outside=smooth(.25,.53,escape);
            drive.pressure=approach(drive.pressure,max(peril,outside),20.,dt);
            bool toppling=height<.73 && cv.z<-.62 && escape>.31 &&
                          (fall>.47 || up<.53 || (vx>1.12 && h<.76));
            bool folded=height<.56 && cv.z<-.25 && h<.68;
            bool lostGround=air>.04 && (cv.z>1.3 || (cv.z<-.6 && up<.54));
            if(toppling||folded||lostGround||height<.44||h<.43||up<.04)loseFooting();
        }else if((unstable>.065&&dob<.25)|| tilt>(dob>.0?1.37:1.16)||h<(dob>.3?.31:.5) || (air>.015&&cv.z>1.2) ||
            (peril>.64 && (wallDist>.98 || !opt.protect) && (speed>1.84||lean>.5)) ||
            (peril>.84 && (speed>2.82||a[body.pelvis].z.z<.76)) ||
            (walk.active()&&feet[walk.leg].p.z-walk.to.z>.25&&feet[walk.leg].v.z>1.6) ||
            (opt.mode!=Active&&(drag.b||flinch>.01)))loseFooting();
    }
}
#include "planner.inc"
inline void Sim::balanceForces(double w0){
    V x=fwd(home),y=left(home);
    double ph=walk.phase();
    double h0=feet[0].p.z,h1=feet[1].p.z;
    V plane=feet[0].p*w0+feet[1].p*(1-w0);
    double h=clamp(com.z-plane.z,.47,1.15);
    V hold=(feet[0].p+feet[1].p)*.5+x*.009;
    if(walk.active())hold=mix(hold,walk.to*.58+feet[1-walk.leg].p*.42,smooth(.05,.55,ph));
    double bend=flinch*.046+.17*max(0.,(feet[1].p-feet[0].p).flat().len()-.381)+.022*(walk.active()?sin(ph*PI):0.);
    if(drive.enabled)bend+=drive.bend;
    double build=smooth(.84,.28,dob);
    double az=clamp(158.*(mix(.67,baseHeight,build)-bend-h)-20.*(cv.z-.6*sin(PI*build)),-7.,9.);
    V ades=((hold-com)*10.1-cv*6.18).flat();
    if(drive.enabled)ades+=(drive.travel*3.05).cap(1.65)*(1.-drive.pressure);
    V Ldot=(L*-5.2).cap(88.);
    V cop=com.flat()-ades*h/(g+az)+cross(Z,Ldot)/(mass*(g+az));
    // Choose a feasible split of the load between the two foot patches.
    if(!walk.active()&&feet[0].touch&&feet[1].touch){
        V span=feet[0].p-feet[1].p;
        V want=cop-feet[1].p;
        double center=.5,err=1.e6;
        for(int t=1;t<32;t++){
            double w=t/32.;
            V u=want-w*span;
            double sx=dot(x,u),sy=dot(y,u);
            double cost=sq(sx-clamp(sx,-.088,.118))+sq(sy-clamp(sy,-.046,.046))+.00048*sq(w-w0);
            if(cost<err){center=w;err=cost;}
        }
        w0=center;plane=feet[0].p*w0+feet[1].p*(1-w0);
    }
    // Never command a centre of pressure outside the stance rectangle.
    V off=cop-plane;
    V ground=plane+x*clamp(dot(x,off),-.086,.117)+y*clamp(dot(y,off),-.046,.046);
    V force=((com-ground)*(mass*(g+az)/h)+cross(Z,Ldot)/h);
    force=force.flat().cap(.77*mass*(g+az))+Z*(mass*(g+az));
    double ztorque=clamp(-L.z*5.2-wrap(yaw-home)*61.-cross(ground-com,force).z,-18.,18.);
    // Use opposing shear forces for yaw support on two loaded feet.
    // On one sole, friction can supply only a small torsional moment.
    V span=(feet[0].p-feet[1].p).flat();
    double couple=ztorque*sat(min(w0,1.-w0)*5.);
    V shear=(cross(Z,span)*(couple/max(.015,span.len2()))).cap(.67*force.z*min(w0,1.-w0));
    ztorque=clamp(ztorque-cross(span,shear).z,-7.,7.);
    for(int i:{LS,RS}){
        double w=i==0?w0:1-w0;
        V p=feet[i].p+(ground-plane);
        W.support(body.l[i].foot,p,force*w+side(i)*shear,Z*(w*ztorque));
    }
    groundCenter=ground;
}

inline void Sim::guideMuscles(){
    // Joint springs track parent-space animation. A strike, a step or a
    // protective reach can still pull a hand away from its authored target.
    double shelter=1.-max(reachMix,headGuard);
    for(int j=0;j<N();++j)
        target[j]=mix(target[j],drive.angles[j],drive.blend[j]*shelter);
    for(int i:{LS,RS}){
        double k=drive.arm[i]*shelter*(1.-.7*drive.pressure);
        if(k<.001)continue;
        const auto &l=body.l[i];
        V hand=a[l.palm].p, wanted=a[body.rib].point(drive.hand[i]);
        if(drive.clutch>.001)
            reachTo(i,wanted,k*drive.clutch);
        V speed=pointVel(body.rib,wanted)-vel[l.palm];
        V correction=((wanted-hand)*420.+speed*32.).cap(70.);
        W.goal(l.palm,hand,correction,{},V(1.,1.,1.)*(k*1.05),{});
    }
}
inline void Sim::standing(){
    W.start(m,d);
    if(drive.hover||drive.catching){
        // Recoil in the free joints, with no balance torque from the feet.
        guideMuscles();
        for(int k=0;k<6;k++)W.joint(k,0.,.09);
        for(int j=0;j<N();j++){
            const auto& a=body.motor[j];
            const double rate=a.frequency*.76;
            double acc=sq(rate)*(target[j]-q(j))-rate*1.72*dq(j);
            W.joint(a.dof,clamp(acc,-270.,270.),.21);
        }
        W.finish(tau.data());
        return;
    }
    const V x=fwd(home),y=left(home);
    V sep=(feet[0].p-feet[1].p).flat();
    double w0=clamp(dot((cp*.69+com.flat()*.31)-feet[1].p,sep)/max(1e-5,sep.len2()),.032,.968);
    if(walk.active()){
        double w=smooth(0.,.14,walk.phase())*(1.-smooth(.84,1.,walk.phase()));
        w0=mix(w0,walk.leg==0?0.:1.,w);
    }
    if(!feet[0].touch && feet[1].touch&&feet[0].sole>.017)w0=0.;
    if(!feet[1].touch && feet[0].touch&&feet[1].sole>.017)w0=1.;
    if(air<.022)balanceForces(w0);
    double load=(1.-.26*shock);
    auto flex=[&](int j,double amount){target[j]+=amount*rad;};
    double inv=dot(hitDir,x),across=dot(hitDir,y);
    double twist=cross(hitLocal,{inv,across,hitDir.z}).z;
    for(int t:{body.ls,body.ts}){
        flex(t+2,flinch*(6+18*inv));flex(t+1,-13*flinch*across);flex(t,flinch*clamp(64.*twist,-19.,19.));
        tone[t]=tone[t+1]=tone[t+2]=1.-.57*shock;
    }
    flex(body.cs+2,flinch*(14.-9.*inv)+sin(time*2.3)*1.38);
    flex(body.head+2,3.*flinch-1.);
    for(int i:{LS,RS}){
        auto &k=body.l[i];double s=side(i);
        double grab=flinch*(weak==i?1.:.57);
        flex(k.flex,7.*s+grab*(-36*inv+12.)+sin(3.1*time+s)*1.6);
        flex(k.bend,grab*18+sin(2.*time+s)*2.34);
        flex(k.ab,grab*(32+27*s*across));
        flex(k.reach,5.);
        if(walk.active()){
            flex(k.ab,26*smooth(0.,.28,walk.phase())*(1.-smooth(.72,1.,walk.phase())));
            flex(k.flex,-s*side(walk.leg)*36*sin(walk.phase()*PI));
        }
        flex(k.hip,-6.*s);flex(k.ankle,6.*s);
        for(int j=k.reach;j<=k.wrist;j++)tone[j]=1.-.54*grab;
        // If a hand slipped behind the waist, free it laterally before
        // returning to guard. Directly curling it would lock it to the hip.
        V wrist=a[body.rib].local(palm(i)),elbow=a[body.rib].local(a[k.fore].p);
        if((wrist.x<.13 && s*wrist.y<.234 && wrist.z<.18) || (elbow.x<-.042 && s*elbow.y<.192) ||
           (q(k.flex)<-.41 && q(k.ab)<.19))clears[i]=.36;
        else clears[i]=max(0.,clears[i]-dt);
        double out=smooth(0.,.27,clears[i]);
        if(out>0.){
            target[k.ab]=mix(target[k.ab],1.14,out);
            target[k.bend]=mix(target[k.bend],.436,out);
            target[k.flex]=mix(target[k.flex],.36,out);
            target[k.reach]=mix(target[k.reach],-.13,out);
            target[k.twist]=mix(target[k.twist],.16,out);
            tone[k.ab]*=1.+out*.37;
        }
    }
    if(dob>0.){
        act=Act::Rise;
        for(int i=0;i<N();i++)target[i]=mix(preRise[i],target[i],smooth(.84,.16,dob));
    }
    if(drive.enabled)guideMuscles();
    reflexArms(true);
    for(int i=0;i<3;i++){W.joint(i,0.,.13);W.joint(i+3,0.,.09);}
    for(int j=0;j<N();j++){
        auto &p=body.motor[j];
        const bool leg=p.body>=body.l[LS].thigh;
        const double freq=(leg?14.:p.frequency*.83)*tone[j];
        double av=clamp(sq(freq)*(target[j]-q(j))-1.69*freq*dq(j),-330.,330.);
        double w=leg?.056:(p.body>=body.l[0].clav?.20:.25);
        W.joint(p.dof,av,w);
    }
    Frame tgt=Frame::yaw(home);
    auto orient=[&](int b,Frame frame,double gains,double importance){
        V rot=angleError(a[b],frame);
        V seek=(rot*sq(gains)-omega[b]*1.85*gains).cap(156.);
        W.goal(b,a[b].p,{},seek,{},V(1.,1.,.71)*importance);
    };
    Frame hip=tgt, chest=tgt*Frame::pitch(rad*(3.+7.*inv*flinch+smooth(.31,.84,dob)*34.));
    Frame skull=tgt*Frame::pitch(rad*(6.+flinch*8.));
    if(drive.enabled){
        hip=hip*drive.hips;
        chest=chest*drive.chest;
        skull=skull*drive.skull;
    }
    orient(body.pelvis,hip,17.,1.);
    orient(body.rib,chest,16.*load,.61*load);
    orient(body.skull,skull,18.,.104);
    for(int i:{LS,RS}){
        auto &f=feet[i];int b=body.l[i].foot;
        V goal=f.p.flat()+Z*field.height(f.p),v{},acc{};
        Frame want=Frame::yaw(walk.leg==i||!f.touch?home+side(i)*.074:atan2(f.forward.y,f.forward.x));
        bool swing=walk.leg==i;
        if(swing){
            double t=sat((walk.phase()-.09)/.91),k=1./(.91*walk.span);
            V dist=walk.to-walk.from;
            double phase2=2*PI*t;
            goal=walk.from+dist*(t-sin(phase2)/(2*PI))+Z*(walk.clear*.5*(1.-cos(phase2)));
            v=(dist*(1.-cos(phase2))+Z*(walk.clear*PI*sin(phase2)))*k;
            if(t>0 && t<1)acc=(dist*(2*PI*sin(phase2))+Z*(2*walk.clear*PI*PI*cos(phase2)))*k*k;
        }
        if(swing&&walk.phase()>.88)goal.z-=.029*smooth(.88,1.,walk.phase());
        if(!swing&&!f.touch)goal.z-=.029;
        V des=(acc+(goal-f.p)*sq(swing?36.:28.)+(v-f.v)*(swing?62.:48.)).cap(swing?95.:70.);
        V ang=(angleError(a[b],want)*sq(32.)-f.w*54.).cap(260.);
        W.goal(b,f.p,des,ang,V(1,1,1)*(swing?2.1:4.2),V(1.,1.,swing?.61:.14)*(swing?.52:1.22));
    }
    W.finish(tau.data());
}
#include "protection.inc"
#include "rise.inc"

inline void Sim::muscles(){
    if(opt.injuries)limbStress();
    for(int j=0;j<N();j++){
        auto &p=body.motor[j];int k=p.dof;
        double u=q(j),v=dq(j),t=0;
        const double inertia=max(p.twist,min(.69,d->qM[m->dof_Madr[k]]));
        const double width=p.buffer;
        double along=0;
        if(u>p.hi-width)along=sat(1.-(p.hi-u)/width);
        if(u<p.lo+width)along=-sat(1.-(u-p.lo)/width);
        // Progressive braking only while moving outwards, plus low, nonlinear
        // residual tone. The passive pose relaxes under the limb's own weight.
        double damp=-2.3*sqrt(p.effort*inertia*width)*sq(along)*v*(v*along>0.?1.:0.);
        double ligament=-.26*p.effort*along*along*along;
        double rest=(p.rest-u)*(.0395*p.effort)-.72*sqrt(.04*p.effort*inertia)*v;
        if(fighting){
            double bound=p.effort*opt.strength*(1.-.76*reflex[j].soft);
            t=clamp(tau[k],-bound,bound)+clamp(damp+ligament*.22,-p.effort,p.effort);
        }else{
            double passive=opt.mode==Loose?0:opt.tension;
            t=passive*(rest+ligament+damp)+tau[k]*(1.-.76*reflex[j].soft);
        }
        d->qfrc_applied[k]=clamp(t,-p.effort*1.47,p.effort*1.47);
    }
}
}

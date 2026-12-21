inline void Sim::loseFooting(){
    fighting=false;down=true;falls++;walk={};tumble=0.;still=0.;release=0.;airPhase=0;flightTime=0;
    unload=0;
}

inline void Sim::limbStress(){
    // Optional overload experiment. A strained joint yields for a few
    // seconds. Keep the same safety stops to avoid injecting spring energy.
    for(int i=0;i<N();i++){
        auto &mtr=body.motor[i];auto &r=reflex[i];
        if(mtr.body<body.l[0].clav)continue;
        double a0=q(i),speed=dq(i);
        double room=speed>0?mtr.hi-a0:a0-mtr.lo;
        double hit=smooth(7.,21.,abs(speed))*smooth(10.*rad,1.*rad,room);
        double shock=abs(d->qfrc_constraint[mtr.dof])/mtr.effort;
        r.over*=exp(-dt*18.);
        r.over+=dt*hit*55.+dt*sat(shock-1.2)*smooth(.15,0.,room)*40.;
        if(r.over>.30 && r.soft<.22){
            stresses++;r.soft=1.; r.over=0;
        }
        r.soft=max(0.,r.soft-dt*.25);
    }
}

inline void Sim::fallSense(){
    impactSince+=dt;
    double z=field.height(com);
    V h=head(),shoulders=a[body.rib].point({0,0,.235});
    wallDist=20.;wallN={};
    // Extrapolate the head and shoulder arc, including falling angular velocity.
    // A sample goes against actual collision boxes, not a particular scene ID.
    for(const auto& b:field.boxes){
        V p=shoulders-b.mid;
        if(abs(p.y)>b.r.y+.18||p.z>b.r.z+.04||p.z<-b.r.z)continue;
        double D=abs(p.x)-b.r.x;
        if(D<wallDist && D>-.06){
            wallDist=D; wallN=X*sign(p.x);
        }
    }
    V hv=pointVel(body.skull,h);
    double closing=-dot(wallN,mix(hv,cv,.61));
    double lead=clamp(.56+closing*.25,.59,1.56);
    double wall=smooth(lead,lead-.39,wallDist)*smooth(.03,.65,closing);
    if(wallDist<.62&&dot(wallN,a[body.rib].x)<-.1)wall=max(wall,.82);
    double gap=0;V up=field.normal(h,gap);
    double v=dot(up,hv);
    double near=smooth(1.08,.38,gap)*smooth(-.27,1.29,-v);
    double t=.36;
    double earliest=10.;
    V surf=Z;
    for(double u:{.026,.053,.079,.116,.16,.208,.264,.325,.391,.46}){
        V p=h+mix(hv,cv,.28)*u-Z*(4.905*u*u);
        double sep;V n=field.normal(p,sep);
        if(sep<.23){surf=n;earliest=u;break;}
    }
    if(wall>.12 && (earliest>wallDist/max(.1,closing)-.1||wallDist<.74))surf=wallN;
    double touch=0;
    for(int i=1;i<m->nbody;i++)if(i<body.l[0].thigh)touch+=forces[i];
    contactSince=touch>35.?0.:contactSince+dt;
    double urgency=(!fighting)?max(near,smooth(.46,.23,earliest)):0.;
    if(!fighting&&tilt>.59&&hv.z<-.32&&contactSince>.18)urgency=max(urgency,smooth(1.39,.67,h.z-z));
    urgency=max(urgency,wall);
    if(!opt.protect||opt.mode!=Active||opt.gravity<.01)urgency=0.;
    double front=-dot(a[body.rib].x,surf);
    double overhead=-dot(a[body.rib].z,surf);
    double reach=smooth(-.59,.63,front)*urgency*(1.-smooth(.61,.98,overhead));
    if(!fighting && (forces[body.skull]>1.||forces[body.rib]>1.||tilt>1.96))reach*=.43;
    if(contactSince<.10 && (handPush[0]+handPush[1])>30. && front>.65 && opt.protect && opt.mode==Active)
        reach=max(reach,smooth(.06,.53,gap));
    // Get the hands into position before the trunk tips horizontal.
    if(!fighting && opt.protect && opt.mode==Active && opt.gravity>.01 && contactSince>.09){
        double forward=dot(a[body.rib].x,cv.flat());
        reach=max(reach,smooth(1.8,1.05,h.z-z)*smooth(.28,1.7,forward)*smooth(.0,.27,tilt));
    }
    double tuck=max(.53*urgency,urgency*(1.-reach*.8));
    if(!fighting&&opt.protect&&opt.mode==Active&&opt.gravity>.01){
        double sp=max(vel[body.skull].len(),speed);
        if((contactSince<.23 || h.z-z<.61) && sp>1.4)tuck=max(tuck,smooth(.72,2.1,sp));
    }
    normal=surf;
    reachMix=approach(reachMix,reach,reach>reachMix?26.:10.,dt);
    headGuard=approach(headGuard,tuck,tuck>headGuard?18.:7.,dt);
}
inline void Sim::reachTo(int i,V p,double strength){
    // Solve shoulder flexion/abduction, axial twist and elbow flexion
    // from an anatomic pole. This sets effort targets, never bone positions.
    auto &k=body.l[i];double s=side(i);
    auto &root=a[k.clav];
    V goal=root.localDir(p-a[k.shoulder].p);
    V d=goal.unit();
    double r=clamp(goal.len(),.175,.632),u=.308,v=.349;
    V pole=V(-.25,s*.86,-.71);
    pole=(pole-d*dot(pole,d)).unit();
    double along=clamp((u*u+r*r-v*v)/(2*u*r),.01,1.);
    V upper=d*along+pole*sqrt(max(0.,1.-along*along));
    double pitch=atan2(upper.x,-upper.z);
    if(pitch<-PI*.62)pitch+=2.*PI;
    double abd=asin(clamp(upper.y*s,-1.,1.));
    Frame ax=Frame::pitch(-pitch)*Frame::roll(s*abd);
    V arm=ax.localDir((d*r-upper*u).unit());
    double twist=s*atan2(arm.y,arm.x);
    double elbow=acos(clamp(-arm.z,-1.,1.));
    auto set=[&](int j,double val){auto &m=body.motor[j];target[j]=mix(target[j],clamp(val,m.lo+.035,m.hi-.035),strength);};
    set(k.flex,pitch);set(k.ab,abd);set(k.twist,clamp(twist,-1.43,1.22));
    set(k.bend,clamp(elbow,.26,2.36));set(k.wrist,.0);set(k.cock,-s*.16);
    desire[i]=p;
}
inline void Sim::reflexArms(bool balance){
    if(!opt.protect||opt.mode!=Active||opt.gravity<.01)return;
    double recoil=smooth(.04,.3,impactSince);
    V x=a[body.rib].x,y=a[body.rib].y,z=a[body.rib].z;
    for(int i:{LS,RS}){
        auto &k=body.l[i];double s=side(i);
        double front=dot(normal,y*s);
        double hand=sat(reachMix*(front<.05?1.22:.81));
        if(!balance&&tilt>.45&&normal.z>.85)hand=max(hand,smooth(-.03,-.54,front)*headGuard*.75);
        if(normal.z>.5&&a[k.shoulder].p.z<field.height(a[k.shoulder].p)+.29)
            hand*=smooth(.105,.29,a[k.shoulder].p.z-field.height(a[k.shoulder].p));
        double cover=sat(headGuard*(1.-hand)*(front>.04?1.23:1.));
        double response=sat(cover+hand);
        if(response<.005)continue;
        target[k.lift]=mix(target[k.lift],.28,response);
        target[k.reach]=mix(target[k.reach],.31,response);
        target[k.flex]=mix(target[k.flex],1.11,cover);
        target[k.bend]=mix(target[k.bend],2.26,cover);
        target[k.ab]=mix(target[k.ab],.57+.1*sin(airPhase+s),cover);
        target[k.twist]=mix(target[k.twist],-1.08,cover);
        if(hand>.005){
            V shoulder=a[k.shoulder].p;
            V where=shoulder-normal*(.614-.051*sat(handPush[i]/680.));
            V sideOut=(y-normal*dot(y,normal)).unit()*s*(.076+.05*s);
            V travel=cv-normal*dot(cv,normal);
            where+=sideOut*.68+travel.cap(2.)*.109+x*.075;
            if(normal.z>.5){
                double floor=field.height(where);
                if(floor>shoulder.z+.08)floor=field.height(shoulder);
                where.z=max(where.z,floor-.042);
                where+=z*.133;
            }else where.z-=.033;
            reachTo(i,where,hand);
            if(tilt<1.47)target[k.flex]=max(target[k.flex],hand*(1.22+.24*min(tilt,1.)));
        }
        for(int j=k.reach;j<=k.wrist;j++)tone[j]=mix(tone[j],balance?1.21:1.53+1.64*hand,response);
    }
    double fold=sat(headGuard+reachMix);
    target[body.cs+2]=mix(target[body.cs+2],.36,fold);
    target[body.head+2]=mix(target[body.head+2],.23,fold);
}
inline void Sim::freeTorques(double gain){
    for(int j=0;j<N();j++){
        auto &k=body.motor[j];
        int v=k.dof;
        double e=clamp(target[j]-q(j),-1.25,1.25);
        double strength=gain*tone[j];
        // Continuous activation. At high speed the muscle yields before the
        // limit spring. A joint hit unloads that link before the catch.
        strength*=opt.strength*(1.-reflex[j].pain*.41);
        double inertia=max(k.twist,min(.60,d->qM[m->dof_Madr[v]]));
        double K=k.effort*strength;
        double B=1.18*sqrt(inertia*K);
        double a=clamp(K*e-B*dq(j),-k.effort*min(.88,strength),k.effort*min(.88,strength));
        tau[v]=a;
    }
}
inline void Sim::fallen(){
    tumble+=dt;
    bool gravity=opt.gravity>.01;
    act=gravity?Act::Rest:Act::Float;
    for(int j=0;j<N();j++)target[j]=body.motor[j].rest;
    riseCool=max(0.,riseCool-dt);
    if(opt.mode!=Active||!gravity){phaseUp=-1;return;}
    if(phaseUp>=0){
        if(strike.age<.05||drag.b){phaseUp=-1;still=0;release=0.;riseCool=.53;}
        else {rise();return;}
    }
    V p=a[body.pelvis].p;
    double h=com.z-field.height(com);
    double spin=omega[body.rib].len();
    double velocity=max(speed,spin*.28);
    if(max(velocity,.33*omega[body.pelvis].len())<.38 && h<.63)still+=dt;
    else still=max(0.,still-2.55*dt);
    if(still>.25)release+=dt;
    // Don't repeatedly try to rock to the feet across several stair risers.
    double floor=field.height(com);
    bool supportPatch=abs(com.z-floor)<.42 && abs(field.height(head())-floor)<.10;
    for(auto &f:feet)supportPatch &=abs(field.height(f.p)-floor)<.10;
    if(((opt.recover&&supportPatch)||standRequest)&&phaseUp<0&&still>(standRequest?.11:1.10)&& !drag.b && riseCool<=0. && attempts<2){
        riseStart();rise();return;
    }
    if(velocity>1.21 && release>.04){release=0.;tumble=0.;}
    double aware=(1.-smooth(.07,.73,release))*(.43+.57*smooth(.0,.081,tumble));
    double ground=smooth(.10,0.,contactSince);
    double gain=(.57-.17*ground)*aware;
    bool fly=air>.052&&h>.34&&contactSince>.08;
    airPhase+=dt*mix(5.1,14.,smooth(-3.15,3.2,cv.z));
    if(fly)flightTime+=dt;else flightTime=0.;
    double trail=dot(a[body.rib].x,cv.flat().unit());
    double flutter=sin(airPhase+hash01(opt.seed)*2.);
    double gather=max(headGuard,.54*reachMix);
    double dazed=smooth(.0,.17,tumble)*smooth(.64,.04,tumble);
    double recoil=1.-smooth(.027,.26,impactSince);
    bool dropping=tilt>.23&&speed>.45&&h>.44;
    if(fly)act=Act::Flight;
    else if(dropping)act=Act::Trip;
    if(aware>.1){
        if(headGuard>.4)act=Act::Roll;
        if(reachMix>.46)act=Act::Brace;
        if(impactSince<.18&&ground>.1)act=Act::Roll;
    }
    for(int i:{LS,RS}){
        auto &k=body.l[i];double s=side(i);
        double lag=s*sin(airPhase*.88+.44*(1-i)+hash01(opt.seed)*6.);
        double sideHit=weak==i?1.:-1.;
        double hurt=sat(dazed+flinch*.8);
        target[k.reach]=.21+.12*lag;
        target[k.flex]=(.36-.85*trail)*dazed+.47+.28*lag-.25*sideHit*hurt;
        target[k.ab]=.45+.48*dazed+.22*lag+.28*sideHit*hurt;
        target[k.twist]=-.18-.26*lag+.34*hurt;
        target[k.bend]=1.11-.63*hurt+.32*lag+.12*recoil;
        target[k.cock]=-.25*s*lag;
        target[k.hip]=-.56+.32*lag-.32*gather-.37*trail*dazed-.27*recoil;
        target[k.out]=.23+.16*sideHit*hurt-.1*lag;
        target[k.turn]=.206+.16*lag;
        target[k.knee]=.78+.59*lag+.43*gather+.22*recoil-.21*dazed;
        target[k.ankle]=.32-.23*lag;
        target[k.toe]=-.16;
        for(int j=k.turn;j<=k.toe;j++)tone[j]=.48+.13*gather;
        for(int j=k.reach;j<=k.wrist;j++)tone[j]=.54;
    }
    target[body.ls+2]=.131+.22*gather-.07*flutter;
    target[body.ts+2]=.19+.18*gather+.05*flutter;
    target[body.ts]=.13*flutter;
    target[body.ts+1]=.12*flutter;
    target[body.cs+2]=.21+.09*flutter;
    target[body.head+2]=.17-.08*flutter;
    reflexArms(false);
    // A moving roll tightens around the shoulder that is about to land.
    // Ease the outside leg out as the body loses energy. Bracing hands
    // still catch a face-first fall, rather than being forced into the tuck.
    if(rollIntent>0.){
        double energy=max(cv.flat().len(),.31*spin);
        double t=rollIntent*smooth(1.1,4.9,energy)*aware;
        auto draw=[&](int j,double pos,double blend){
            target[j]=mix(target[j],pos,t*blend);
            tone[j]=mix(tone[j],1.,t*.8);
        };
        for(int i:{LS,RS}){
            auto &k=body.l[i];
            double lead=side(i)*leadSide;
            draw(k.hip,-1.53-.31*lead,.86);
            draw(k.knee,1.95+.31*lead,.95);
            draw(k.out,.18-.03*lead,.7);
            draw(k.ab,.22+.16*lead,.9-.8*reachMix);
            draw(k.flex,1.11+.22*lead,.95-.75*reachMix);
            draw(k.bend,1.68-.34*lead,.91-.81*reachMix);
        }
        draw(body.ls+2,.46,1.);
        draw(body.ts+2,.44,1.);
        draw(body.ts+1,.14*leadSide,.86);
        draw(body.ts,-.17*leadSide,.64);
        draw(body.cs+2,.40,.95);
        draw(body.head+2,.31,.95);
        gain=mix(gain,.85,t);
    }
    // Let the outside leg and elbow fall away after a tumble. This
    // continues to use effort-limited muscle targets, so they cannot
    // drive themselves through the ground or a supporting hand.
    if(unwind>0.){
        double relax=unwind*(1.-smooth(.05,.31,release));
        for(int i:{LS,RS}){
            auto &k=body.l[i];double lead=side(i)*leadSide;
            double soft=relax*(lead>0?.81:.97);
            target[k.hip]=mix(target[k.hip],-.20-.18*lead,soft);
            target[k.knee]=mix(target[k.knee],.54+.28*lead,soft);
            target[k.ab]=mix(target[k.ab],.64+.19*lead,soft);
            target[k.flex]=mix(target[k.flex],.43+.32*lead,soft);
            target[k.bend]=mix(target[k.bend],.93+.27*lead,soft);
        }
        gain*=1.-.79*unwind;
    }
    freeTorques(gain);
}

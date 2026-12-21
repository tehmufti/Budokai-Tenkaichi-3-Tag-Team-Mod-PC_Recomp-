    Flight flight;
    int damageAt=0,damage=0;
    bool light=false,blendRelease=false;
    int previousMotion=0,releaseAge=0;

    void stopLayer(){
        sim=nullptr;light=false;balance.clear();
        blendRelease=false;previousMotion=releaseAge=0;
        envelope=0;flight.age=0;flight.grounded=false;
        rescue=0;turnOff=false;fade=0.;
    }
    void balanceBody(Sim &s,V live,LabActor &a,const LabActor &other,Tissue &t,bool tick,bool chainEnd){
        V pelvis=s.a[s.body.pelvis].p;
        if(s.drive.hover){
            origin=rig.pos(3)-frame.dir(pelvis)*rig.units;
            t={0.,.38,.62,.35,.48,.46,0.};
            t.inertia=.91;
            t.plane=a.ground[1];
            envelope=smooth(0.,3.,age)*(.64+.30*balance.stagger);
            for(int i:{LS,RS})t.brace[i]=balance.shield[i]*envelope;
            a.motion=Balance::stunned(a.act)?6:Balance::exhausted(a)?7:1;
            return;
        }
        V toward=horizontal(read3(other.p)-live);
        double separation=toward.len();
        toward=toward.unit();
        // A change of reference must not add forces to the body. Let
        // planted feet stay still as the root shifts within combat reach.
        V desired=balance.planted+frame.dir(pelvis.flat())*rig.units;
        V slip=horizontal(desired-live);
        V offset=slip.cap((.22+.165*balance.stagger)*rig.units);
        double overlap=smooth(1.51,.88,separation/rig.units);
        if(tick) balance.space=approach(balance.space,overlap,19.,stepSeconds);
        // Keep retreating with the hit if stepping forward would crowd
        // the fighter who dealt it. Do not move the combat collision root.
        double advance=max(0.,dot(toward,offset)+.11*rig.units*balance.stagger);
        offset-=toward*(balance.space*advance);
        if(tick)balance.planted+=offset-slip;
        V hip=live+offset;
        hip.y=a.ground[1]-pelvis.z*rig.units;
        origin=hip-frame.dir(pelvis)*rig.units;
        double stun=balance.stagger;
        double stress=max(s.drive.pressure,
            smooth(.27,.86,angleError(s.a[s.body.rib],Frame::yaw(s.home)*s.drive.chest).len()));
        if(tick&&!chainEnd)balance.follow(s,frame,rig.units,slip,a,other);
        double contact=1.-smooth(1.,9.,since);
        double step=s.walk.active()?sin(PI*s.walk.phase()):0.;
        if(tick){
            balance.crumple=approach(balance.crumple,s.fighting?0.:1.,14.,stepSeconds);
            balance.hold=approach(balance.hold,max(max(stun,stress),max(step,contact)),17.,stepSeconds);
        }
        const bool tipping=tick&&!chainEnd&&balance.notify(s,a,other);
        // If a special follow-up is underway, let its native contact
        // finish before giving up the attacker's target.
        double lost=balance.crumple;
        if(!tipping&&!Balance::rest(other.act)&&!Balance::stunned(a.act))lost*=.54;
        double vulnerability=max(balance.injury,max(stun,balance.exhaustion));
        double weight=(.46+.50*balance.hold)*mix(.17,1.,vulnerability);
        weight=max(weight,.75*balance.exhaustion);
        envelope=smooth(0.,3.,age)*mix(weight,1.,lost)*(1.-smooth(.0,1.,balance.depart));
        double arms=.74-.54*stun+.13*stress;
        t={mix(.81,1.,stun),.53+.34*stun,.62-.26*stun,arms,.72+.28*stun,.71-.33*stun,.93};
        t.hips=mix(t.hips,.96,stress);t.spine=mix(t.spine,.87,stress);
        t.legs=mix(t.legs,.97,stress);
        for(auto q:{&t.anchor,&t.hips,&t.spine,&t.arms,&t.legs,&t.head})
            *q=mix(*q,1.,lost);
        t.plane=a.ground[1];
        t.inertia=(1.-lost)*smooth(.03,.5,envelope);
        t.soles=envelope*(.52+.47*stun)*(1.-lost);
        double protection=1.-max(s.reachMix,s.headGuard);
        for(int i:{LS,RS})t.brace[i]=balance.shield[i]*.97*protection*(1.-lost)*envelope;
        if(!s.fighting&&s.contactSince<.04)t.ik*=.55;
        a.strain=float(stress);a.spin=float(s.tilt);a.pace=float(s.cv.flat().len());
        a.travel=float(balance.carried);
        a.motion=Balance::stunned(a.act)?6:Balance::exhausted(a)?7:1;
        if(tipping){
            // Hand off this exact body to the existing contact / get-up
            // path. No snap, velocity change, leg yank or second impact.
            flight={};flight.buckle=flight.grounded=true;
            flight.age=9;
            flight.along=s.cv.flat().unit();
            if(!flight.along.len2())flight.along=s.hitDir.flat().unit();
            s.drive={};
            a.tip=1;a.motion=5;light=false;
            balance.relative=offset;
        }
    }
    void report(LabActor &a,Sim &s){
        a.apply=1;previousMotion=a.motion;
        a.weight=float(envelope);a.level=float(s.com.z);a.peak=float(s.impactPeak);
        a.numSteps=s.steps;a.numFalls=s.falls;a.numStands=s.stands;a.guards=s.guards;
        a.phase=int(s.act)+1;
    }
    // Preserve authored actions for the attack, the flight and the recovery.
    void combat(LabState &w,LabActor &a,LabActor &other,int lost,bool locked){
        const auto now=flight.read(rig,a,w.tick);
        const V live=now.root;
        const bool outOfGrip=w.tick-flight.lastHeld<=3 || (sim&&!light&&flight.thrown);
        const bool slide=outOfGrip&&(a.act==0xcf||a.act==0xd0);
        const bool slam=outOfGrip&&a.act==0xde;
        const bool sail=Flight::sailing(a.act)||slide;
        const bool falling=Flight::down(a.act);
        const bool recovering=Flight::gettingUp(a.act);
        const bool wasFlying=sim&&!light;
        const bool hit=lost>0 && (a.react!=1||a.node>=0);
        const bool stun=Balance::stunned(a.act);
        const bool broken=Balance::broken(a.act)||(Balance::rest(a.act)&&Balance::exhausted(a));
        const bool bodyStun=hit&&(a.react==12||a.react==13);
        const bool recoil=Flight::stagger(a.act)||stun||broken;
        // The hurt action becomes current on the next tick. The first
        // contact can arrive during movement, counter-attack or guard.
        const bool receiving=hit&&(a.react==3||a.react==12||a.react==13);
        const bool supported=Balance::available(a);
        const bool hovering=!supported&&w.mode==Active&&
            (stun||broken||(bodyStun&&!sail&&!falling&&!recovering));
        const bool support=hovering||(supported&&((receiving&&!sail&&!falling&&!recovering)||
            (Balance::standing(a.act)&&(stun||broken||balance.engaged))));
        const bool releasing=light&&balance.engaged&&rig.cached&&!hit&&
            a.act<0xb4&&(!support||releaseAge>0);
        const bool chainEnd=hit;
        bool tick=!w.paused && a.frozen<=0;
        if(!w.paused && lost>0){damage=lost;damageAt=w.tick;}
        if(!sane(live)||locked||Flight::protectedPose(a.act)||
           (!sail&&!recoil&&!falling&&!recovering&&!hit&&!support&&!releasing)||
           (!sail && !slam && !wasFlying && (recovering||falling))||
           (flight.last.tick>0 && (live-flight.last.root).len()>90.)){
            stopLayer();
            if(!w.paused)flight.last=now;
            return;
        }
        if(!w.paused){
            if(!releasing)releaseAge=0;
            if((sail||slam)&&(!wasFlying||(!slam&&flight.grounded)||flight.exit>0)){
                // Preserve the last supported pose as a short inertial
                // transition into the launch. Never delay the actual flight.
                const bool link=light&&sim&&rig.cached;
                stopLayer();start(w.mode);
                blendRelease=rig.cached=link;
                flight.begin(*sim,rig,frame,now,a,w.power,w.tick-damageAt<8?damage:0);
                if(!a.impulse)a.impulse=lost;
            }else if(sail&&lost>0&&wasFlying&&a.react!=1&&flight.age>2){
                // Keep angular velocity on a second hit in the air.
                flight.redirect(*sim,frame,now,a,lost,w.power);
                a.impulse=lost;
            }else if(hit&&falling&&wasFlying&&flight.grounded&&a.react==14){
                // Ground strikes have their own lower damage and hit timings.
                // Transfer their impulse at the exposed link as well.
                Sim &s=*sim;
                V dir=frame.localDir(horizontal(live-read3(other.p)).unit());
                int part=a.node>=46?s.body.skull:a.node==3?s.body.pelvis:s.body.rib;
                V point=s.a[part].p+(frame.localDir(read3(a.hit)-origin)/rig.units-s.a[part].p).cap(.14);
                if(!sane(point))point=s.a[part].p;
                s.hit(part,point,(dir+Z*.55).unit()*clamp(lost*.23,13.,50.)*w.power);
                s.unwind*=.3;
                a.impulse=lost;
            }else if(hit&&!sail&&!falling&&!recovering){
                if(wasFlying)stopLayer();
                if(!sim)start(w.mode);
                light=true;
                if(support&&!balance.engaged)balance.begin(*sim,origin);
                if(support&&sim->drive.enabled&&bodyStun&&sim->fighting)
                    balance.lift.arm();
                bool airborne=hovering||balance.lift.rising;
                if(support&&sim->drive.enabled&&sim->drive.hover!=airborne){
                    balance.contact(*sim,airborne);
                    origin=rig.pos(3)-frame.dir(sim->a[sim->body.pelvis].p)*rig.units;
                    balance.planted=origin;
                }
                impact(other,lost,w.power);
            }else if((stun||broken)&&!balance.engaged&&support){
                if(!sim||!light)start(w.mode);
                light=true;balance.begin(*sim,origin);
                if(stun&&sim->drive.enabled&&a.clock<12.)balance.lift.arm();
            }else if(light&&!recoil&&!support&&!releasing)stopLayer();
            if(light&&balance.engaged&&!support&&!releasing){
                // Yield immediately to the native launcher or turnaround.
                // Only a small local shoulder/neck response is left over.
                if(sim->drive.hover)balance.contact(*sim,false);
                balance.clear();sim->drive={};since=0;
            }
        }
        if(!w.paused)flight.last=now;
        if(!sim)return;
        Sim &s=*sim;
        if(!tick&&rig.cached&&previousMotion){
            rig.hold();
            a.motion=light?(stun?6:broken?7:1):previousMotion;
            report(a,s);return;
        }
        Tissue tissue;
        if(releasing){
            // Give back guard, movement and attacks immediately in gameplay.
            // Keep the remaining joint displacement for a few rendered frames.
            if(tick)++releaseAge;
            if(releaseAge>4){stopLayer();return;}
            tissue.inertia=smooth(5.,1.,releaseAge);
            if(supported)tissue.plane=a.ground[1];
            envelope=0.;
            a.motion=1;
        }else if(light){
            const bool guided=balance.engaged;
            if(tick){
                age++;since++;
                if(guided){
                    bool caught=balance.lift.sample(rig,frame,a,stun,hit&&!bodyStun);
                    bool air=hovering||balance.lift.rising;
                    if(caught&&!air&&s.drive.hover && s.fighting){
                        balance.lift.release(s,frame,now,1.+.13*Balance::fatigue(a));
                        balance.planted=live-frame.dir(s.a[s.body.pelvis].p.flat())*rig.units;
                        balance.previousRoot=live;
                    }else if(s.drive.hover!=air){
                        balance.contact(s,air);
                        balance.planted=live-frame.dir(s.a[s.body.pelvis].p.flat())*rig.units;
                        balance.previousRoot=live;
                    }
                    balance.pose(s,rig,frame,a);
                    if(air)balance.hover(s);
                }
                for(int k=0;k<16;k++)s.step();
                Flight::forward(s);
            }
            if(guided){
                if(tick){
                    bool stopping=Balance::rest(a.act)&&!hit&&!Balance::exhausted(a)&&!balance.lift.rising;
                    bool stable=s.fighting&&!s.walk.active()&&s.speed<.42&&s.drive.pressure<.14&&
                        s.tilt<.48&&s.omega[s.body.pelvis].len()<2.3;
                    // Once the stun has ended, never let an invisible
                    // balance correction knock over a healthy idle fighter.
                    if(stopping&&s.fighting&&!Balance::response(a)&&balance.stagger<.24)stable=true;
                    if(stopping&&stable)balance.depart=min(1.,balance.depart+.11);
                    else balance.depart=max(0.,balance.depart-.25);
                    if(balance.depart>=1.){stopLayer();return;}
                }
                balanceBody(s,live,a,other,tissue,tick,chainEnd);
                double catchUp=balance.lift.weight();
                if(catchUp<1.){
                    envelope*=catchUp;
                    tissue.soles*=catchUp;tissue.inertia*=catchUp;
                    for(auto &guard:tissue.brace)guard*=catchUp;
                }
            }else{
                if(since>12){stopLayer();return;}
                // Non-standing reactions (including a turnaround) keep the
                // native root and timing. Transfer the recoil in parent space.
                origin=rig.pos(3)-frame.dir(s.a[s.body.pelvis].p)*rig.units;
                tissue={0.,0.,.83,.96,0.,.95,0.};
                envelope=.29*smooth(0.,2.45,age)*(1.-smooth(4.,13.,since));
                tissue.inertia=smooth(5.,1.,since);
                if(abs(a.ground[1]-live.y)<.9)tissue.plane=a.ground[1];
                a.motion=1;
            }
        }else{
            const bool onSurface=falling&&((a.flags&LAB_FLOOR)||abs(a.ground[1]-a.p[1])<.48)
                                  &&abs(a.ground[1]-a.p[1])<.28*rig.units;
            if(tick){
                if(recovering){
                    // A mash-out is especially quick. The roll or counter
                    // starts on the very first frame of the native recovery.
                    flight.exit+=a.act==0xd7?.38:.105;
                    if(flight.exit>=1.){stopLayer();return;}
                }
                if(onSurface&&!flight.grounded)flight.touchDown(s,frame,now,a);
                if(!flight.grounded)flight.driveAir(s,frame,now,a);
                flight.age++;
                if(flight.grounded){
                    flight.groundAge++;
                    s.rollIntent*=1.-smooth(10.,27.,flight.groundAge)*.29;
                    double relax=smooth(20.,51.,flight.groundAge)*smooth(3.5,.75,s.cv.len());
                    s.unwind=approach(s.unwind,relax,6.,stepSeconds);
                    Flight::groundMaterial(s,mix(.59,.80,smooth(4.6,.7,s.cv.flat().len())));
                }
                if(landingDelay)landingDelay--;
                double impact=0.;
                for(int k=0;k<16;k++){
                    s.step();
                    if(flight.grounded && flight.groundAge>7 && !landingDelay)
                        for(auto &e:s.events)if(e.part<s.body.l[0].thigh)
                            impact=max(impact,e.impact*clamp(e.load/2200.,.28,1.));
                }
                if(impact>3.9){a.thud=float(impact);landingDelay=15;}
                Flight::forward(s);
                if(flight.grounded)flight.carry(s,frame,rig.units,now,a);
            }
            if(s.fault||!sane(s.com)||s.com.len()>42.){
                stopLayer();a.status=-2;return;
            }
            // The motion-captured handoff leads. Physics picks up the
            // limbs progressively. Keep the torso on the same route as
            // the authored hit and remain close to the real hurt volumes.
            bool thrown=flight.thrown;
            double wAir=smooth(0.,thrown?5.:6.,double(flight.age));
            double landing=smooth(0.,3.,double(flight.groundAge));
            double exit=smooth(0.,1.,flight.exit);
            double drive=flight.buckle?smooth(0.,5.,flight.groundAge):1.;
            tissue.fromHit=flight.buckle&&drive<1.;
            if(blendRelease&&!flight.grounded)tissue.inertia=smooth(5.,1.,flight.age);
            double previous=envelope;
            envelope=wAir*drive*(1.-exit);
            // Give back the difference from the previous visible pose
            // in parent space. A rotating recovery can't switch arcs.
            if(!tissue.fromHit&&envelope<previous&&previous>.001)
                tissue.residual=clamp(envelope/previous,0.,1.);
            V pelvis=s.a[s.body.pelvis].p;
            V anchor=rig.pos(3);
            double h=anchor.y;
            if(!flight.grounded){
                // Free translation in the solver is a moving reference
                // frame. Hide it, preserving rotation and internal momentum.
                double clearance=Flight::clearance(s);
                double top=(pelvis.z-clearance)*rig.units;
                if(a.ground[1]-live.y>=-.7)
                    h=min(h,a.ground[1]-min(.97*rig.units,top));
                h=max(h,anchor.y-.30*rig.units);
            }else{
                double resting=a.ground[1]-pelvis.z*rig.units;
                // Follow the actual collision and rebound, including
                // secondary contacts. Never replay the authored bounce.
                h=flight.buckle?resting:mix(min(anchor.y,resting),resting,landing);
            }
            if(flight.buckle){
                anchor=live+balance.relative*(1.-smooth(1.,10.,flight.groundAge));
            }
            anchor.y=h;
            origin=anchor-frame.dir(pelvis)*rig.units;
            tissue.anchor=1.;
            tissue.legs=.93;tissue.arms=.98;tissue.head=.91;tissue.spine=.88;
            tissue.hips=1.;tissue.ik=.36*landing*smooth(2.,.3,s.speed);
            if(flight.grounded)tissue.legs=tissue.arms=tissue.head=tissue.spine=1.;
            // A fast knockback can skim uphill while the game still reports flight.
            const double skim=(a.flags&LAB_FLOOR)?smooth(.40,.025,abs(a.ground[1]-live.y)/rig.units):0.;
            tissue.landed=max(landing,skim);
            if(a.ground[1]-live.y>-.7)tissue.plane=a.ground[1];
            a.motion=flight.buckle?5:flight.grounded?4:(thrown?3:2);
        }
        if(!std::isfinite(envelope)||s.fault||!sane(s.com)||!rig.transfer(s,frame,origin,envelope,{},0.,&tissue)){
            stopLayer();a.status=-3;return;
        }
        report(a,s);
    }

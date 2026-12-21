inline void Sim::walkPlan(){
    const V x=fwd(home),y=left(home);
    double h=clamp(com.z-(feet[0].p.z+feet[1].p.z)*.5,.55,1.11);
    double wo=sqrt(g/h);
    V v=cv.flat(),center=(feet[0].p+feet[1].p)*.5;
    balance=center.flat()+x*.009;
    cp=com.flat()+v/wo-cross(Z,L)/(mass*h*wo)*.73;
    V miss=cp-balance;
    // Follow a moving fighting stance by choosing the next plant. This
    // never drags an ankle that's carrying weight or pushes the pelvis.
    const V route=drive.enabled?drive.travel*(1.-drive.pressure):V{};
    V reach=miss+route*.14;
    double along=dot(x,reach), across=dot(y,reach);
    V sep=(feet[0].p-feet[1].p).flat();
    V pivot=feet[1].p.flat()+sep*sat(dot(cp-feet[1].p,sep)/max(1.e-6,sep.len2()));
    V edge=cp-pivot;
    double need=hypot(dot(x,edge)/.142,dot(y,edge)/.083);
    bool lateral=abs(across)>.102 && abs(across)>.57*abs(along);
    double gap=abs(dot(y,sep));
    auto planStep=[&](int i,double span){
        // Linear inverted pendulum preview about the stance foot's inside edge.
        double s=side(i);
        V plant=feet[1-i].p;
        V gap=cp-plant.flat();
        V cop=x*clamp(dot(gap,x),-.077,.096)+y*clamp(dot(gap,y),-.043,.043);
        V forecast=cop+(gap-cop)*exp(wo*(span-.041))+route*span*.61;
        double dx=clamp(dot(forecast,x)+.042*sign(along),-.535,.626);
        double dy=s*clamp(s*dot(forecast,y)+.069,.175,.667);
        if(drive.enabled && drive.fatigue>0.){
            double reach=1.-.18*drive.fatigue;
            dx=clamp(dx,-.535*reach,.626*reach);
            dy=clamp(dy,-.667*reach,.667*reach);
        }
        V dst=plant+dx*x+dy*y;
        dst.z=field.height(dst);
        return dst;
    };
    if(walk.active()){
        walk.time+=dt; auto &f=feet[walk.leg];
        if(walk.time<walk.span*.423){
            V forecast=planStep(walk.leg,walk.span-walk.time);
            if(abs(forecast.z-walk.to.z)<.25) walk.to+=(forecast-walk.to).cap(4.1*dt);
        }
        if((walk.time>.72*walk.span && f.weight>42.) || walk.time>=walk.span+.062){
            walk.leg=-1;walk.wait=.018;landed++;
            f.plant=f.p;
        }
    }
    walk.wait=max(0.,walk.wait-dt);
    // Let a new support receive the load before releasing the trailing leg.
    if(!walk.active() && walk.wait<=0 && time>.10 && air<.021 && (need>1.05||miss.len()>.251||(route.len()>.16 && reach.len()>.20))){
        int i=dot(reach,sep)>.0?1:0;
        if(lateral)i=across>0?0:1;
        if(lateral&&gap>.456 && abs(along)<.25)i=across>0?1:0;
        if(abs(along)>.135 && abs(across)<.21){
            if(abs(dot(sep,x))>.204 || abs(across)<.08)i=dot(sep,x)*along>0?1:0;
            else if(abs(dot(sep,x))<.1)i=across>0?0:1;
        }
        if(!feet[1-i].touch && feet[i].touch)i=1-i;
        V from=feet[i].p,plant=feet[1-i].p;
        double span=lateral?.209+.049*(planStep(i,.245)-from).len():.226+clamp((planStep(i,.26)-from).len()*.07,0.,.056);
        // Preserve short correction steps. A fighter with little energy
        // needs longer to put the free leg down under heavy load.
        if(drive.enabled && drive.fatigue>0.)
            span+=.045*drive.fatigue*smooth(.20,.54,(planStep(i,span)-from).flat().len());
        V dst=planStep(i,span);
        if(feet[1-i].touch && (dst-from).flat().len()>.085 && dst.z<plant.z+.25&&dst.z>plant.z-.36){
            walk={i,from,dst,0,span,(lateral?.05:.078)+.036*sat(route.len()*2.)+clamp(abs(dst.z-from.z),0.,.142),0.};
            steps++;
        }
    }
    act=walk.active()?Act::Step:flinch>.14?Act::Reel:Act::Guard;
    upright+=dt;
}

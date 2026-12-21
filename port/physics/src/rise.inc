inline void Sim::riseStart(){
    riseT=riseTotal=0;attempts++;ready=0;
    Frame &p=a[body.pelvis];
    phaseUp=p.x.z>.96 && a[body.rib].x.z>.94?10:0;
    waitFeet=0;
    riseSide=p.y.z>0?1.:-1.;
    if(abs(p.y.z)<.08)riseSide=side(weak);
    riseHeading=atan2(p.z.y,p.z.x);
    for(int j=0;j<N();++j)preRise[j]=q(j);
}
inline void Sim::riseSet(int j,double val,double w){target[j]=mix(target[j],val*rad,w);}
inline void Sim::rise(){
    act=Act::Rise;riseT+=dt;riseTotal+=dt;
    auto startPhase=[&](int i){
        riseT=0.;ready=0;phaseUp=i;
        for(int j=0;j<N();j++)preRise[j]=q(j);
    };
    auto &p=a[body.pelvis];
    auto &ch=a[body.rib];
    double dz=com.z-field.height(com);
    double angle=atan2(-p.x.z,p.z.z)/rad;
    double pitch=atan2(-ch.x.z,ch.z.z)/rad;
    double ph=riseT, blendIn=.32;
    double gain=1.;
    for(int j=0;j<N();j++)target[j]=body.motor[j].rest;
    auto shoulders=[&](int i,double flex,double out,double twist,double bend,double lift=1.,double reach=6.){
        auto &l=body.l[i];
        riseSet(l.reach,reach);riseSet(l.lift,lift);riseSet(l.flex,flex);riseSet(l.ab,out);riseSet(l.twist,twist);riseSet(l.bend,bend);
        riseSet(l.spin,-11);riseSet(l.wrist,4);riseSet(l.cock,-14*side(i));
    };
    auto legs=[&](int i,double hip,double knee,double pitch,double spread,double yaw,double roll=0.){
        auto &l=body.l[i];riseSet(l.turn,yaw);riseSet(l.out,spread);riseSet(l.hip,hip);riseSet(l.knee,knee);riseSet(l.ankle,pitch);riseSet(l.roll,roll);riseSet(l.toe,-5.);
    };
    auto curl=[&](double lo,double hi,double chin,double twist=0.,double sideBend=0.){
        riseSet(body.ls+2,lo);riseSet(body.ts+2,hi);riseSet(body.cs+2,.7*chin);riseSet(body.head+2,.3*chin);
        riseSet(body.ls,twist*.33);riseSet(body.ts,twist*.67);riseSet(body.ls+1,sideBend*.47);riseSet(body.ts+1,sideBend*.53);
    };
    double length=.5;
    // Effort goals for a side roll. Order is chosen from contact orientation.
    // Durations, lumbar, thoracic, chin, axial and lateral curvature,
    // lower and upper arms, lower and upper legs, scapular elevations.
    static const Roll sideRoll={ {
        {0.461561830024, 11.3228935065, 19.0481126098, 1.44270232637, 46.778794039, 13.4931603964, 141.521137989, -9.67025419112, 54.202958439, 30.7227565854, 32.2960223232, -5.8774719208, -21.4261137917, 129.748686967, -31.5455838702, 37.4262306812, -13.5114896376, 8.50428489449, -7.15992750219, 137.471084756, -15.7463540588, 8.05930144422, 21.3298558753, -2.15112887788},
        {0.415764333304, -8.46195074182, -11.5974483495, -1.75979336119, 12.3879456002, 29.2251616652, 118.173308528, 4.0144748788, 9.73024842447, 41.835146346, 85.1421855153, 70.6183842543, 3.16698819298, 29.0056199183, -38.4842677564, 20.5905631284, 18.7700711319, 7.83497102858, -47.1787507417, 114.17295116, 15.7652853662, 36.8864022125, 9.32398961365, 17.0734265372},
        {0.527598055426, -14.4905669027, 7.62569292445, 22.3360672258, -1.87721822599, -1.24427000845, 27.9721249119, 32.8788739189, 42.8688474312, 6.95784153789, 12.5926366466, 82.6579824221, 9.66958136142, 61.3510597581, -54.0593978682, 132.051301568, 3.94760228106, -19.904218113, -37.4758150065, 131.542422676, -6.66271602067, -5.46740119118, 8.20343431439, -2.27338356393},
    },3 };
    const Roll &turn=bridge.rows?bridge:sideRoll;
    if(phaseUp==3){
        length=.65;blendIn=.40;
        curl(6,-4,8);
        for(int i:{LS,RS}){
            shoulders(i,22,39,-26,84,1,-7);
            legs(i,-35,58,27,6,22);
        }
    }
    if(phaseUp>=0&&phaseUp<turn.rows){
        const double *r=turn.x[phaseUp];
        length=r[0];blendIn=max(.16,length*.83);
        curl(r[1],r[2],r[3],riseSide*r[4],riseSide*r[5]);
        for(int i:{LS,RS}){
            bool upper=side(i)*riseSide>0;
            int j=upper?10:6;
            shoulders(i,r[j],r[j+1],r[j+2],r[j+3],r[upper?23:22],upper?12:17);
            j=upper?18:14;
            legs(i,r[j],r[j+1],12,r[j+2],r[j+3]);
        }
    }
    static const Keys back={ {
        {0.268877808699, 10.8999976202, -1.44017781521, 9.57572749364, 56.9724084573, 26.3241782842, 10.9317609233, 57.4070610543, 5.61858065976, -2.67929523312, -35.8084383866, 121.50801504, 29.0322404679, 8.69807867999},
        {0.459160323482, 1.91698236383, 23.6193200475, 20.3076949567, 123.279256707, 21.4631272231, 27.4938596972, 9.4963216145, 19.5088118254, 9.13892171303, -125.414772714, 88.2155778116, -0.299603791866, 3.9268681459},
        {0.176752410169, 24.2658935459, 7.54336326575, -4.76499775225, 133.72390117, 50.4286926795, -30.8881646028, 81.5345346228, 17.6915243157, -1.90149188556, -61.50908619, 120.719470457, 20.0652791335, 12.0701030447},
        {0.484761655353, 31.0474651872, 21.4449509859, 26.5147044307, 1.03113571619, 3.74676156817, 5.42739292227, 8.2222132228, 7.50045675215, 7.68594205506, -21.1502457264, 95.3182425466, 37.3913494193, 3.23031024089},
        {0.345272355253, 33.0290491236, 27.4430640733, 18.9703688326, 90.9222028045, -9.72241339393, 13.9837744973, 23.2723305988, -7.63428538163, 13.522852468, -124.974447791, 139.249878725, 9.66522978062, 27.249370583},
        {0.676199429751, 15.5025005488, -12.5387817635, -20.4138727604, 126.225265626, 18.2651246476, 34.6703191101, 37.3587438815, 21.9857426328, 15.8760807784, -94.2465623559, 107.091482183, -32, 10.9902663167},
    }, 6 };
    const Keys &clip=config.rows?config:back;
    if(phaseUp>=10&&phaseUp<10+clip.rows){
        const double *r=clip.x[phaseUp-10];
        length=clamp(r[0],.13,.74);blendIn=max(.135,length*.86);
        curl(r[1],r[2],r[3]);
        for(int i:{LS,RS}){
            shoulders(i,r[4],r[5],r[6],r[7],r[8],r[9]);
            legs(i,r[10],r[11],r[12],r[13],6.);
        }
    }
    for(int j=0;j<N();j++){
        target[j]=mix(preRise[j],target[j],smooth(0.,blendIn,ph));
        tone[j]=1.;
    }
    gain=smooth(0.,.16,riseTotal)*2.82;
    for(int i:{LS,RS})for(int j=body.l[i].turn;j<=body.l[i].toe;j++)tone[j]=.78;
    freeTorques(gain);
    V footC=.5*(feet[0].p+feet[1].p);
    double elevation=com.z-footC.z;
    if(phaseUp>=14&&p.p.z-footC.z>.36 && elevation>.50 && ch.z.z>.54&&p.z.z>.54&&(com-footC).flat().len()<.257&&
       std::min(feet[0].p.z,feet[1].p.z)-field.height(footC)<.115 && (feet[0].weight+feet[1].weight>80.||air<.013)){
        getFeet();return;
    }
    if(phaseUp<turn.rows){if(ph>length)startPhase(phaseUp+1);return;}
    if(phaseUp==3&&ph>length){
        if((p.x.z<.84||ch.x.z<.68) && waitFeet++<1){
            // Try from the other shoulder if the floor or a pinned arm blocked the first roll.
            riseSide=-riseSide;startPhase(0);
        }else if(p.x.z<.72 || ch.x.z<.5){
            phaseUp=-1;still=release=0.;riseCool=.7;
        }else startPhase(10);
    }
    else if(phaseUp<max(14,9+clip.rows)&&ph>length)startPhase(phaseUp+1);
    else if(phaseUp==max(14,9+clip.rows)&&ph>length){phaseUp=-1;still=0.;release=0.;riseCool=.3;}
}

inline void Sim::getFeet(){
    phaseUp=-1;fighting=true;down=false;walk={};walk.wait=.14;
    air=unstable=peril=0.;flinch=shock=0.;tumble=release=still=0.;
    strike.age=3.;headGuard=reachMix=0.;
    V x=cross(a[body.pelvis].y,Z).unit();
    home=atan2(x.y,x.x);
    dob=.84;stands++;standRequest=false;
    for(int j=0;j<N();j++)preRise[j]=q(j);
}

#define _CRT_SECURE_NO_WARNINGS
#include "balance.hpp"
namespace motion{
constexpr V UP{0,-1,0};
inline V horizontal(V x){return {x.x,0,x.z};}
struct Player{
    Hierarchy rig;
    Balance balance;
    // One model per player for the whole session, even through rapid
    // combo restarts. The active pointer never owns a second simulation.
    std::unique_ptr<Sim> body;
    Sim::Neutral ready;
    Sim *sim=nullptr;
    Frame frame;
    V origin,neutral,oldPos;double floor=0;
    int landingDelay=0,rescue=0;
    int health=-1,age=0,since=0,quiet=0;
    bool turnOff=false;
    double envelope=0.,fade=0.;
    LabActor *p=nullptr;
    void prepare(int dtick){
        if(!ready.state.empty())return;
        if(!body){body=std::make_unique<Sim>();body->loads.reserve(18);body->events.reserve(24);}
        for(int k=0;k<dtick&&body->tick<480;k++)body->step();
        if(body->tick>=480||dtick==0)body->capture(ready);
    }
    int identity=-1, boneCount=0;
    void reset(){
        identity=-1;boneCount=0;rig.cached=false;
        stopLayer();flight={};damage=damageAt=0;since=quiet=landingDelay=0;health=-1;
    }
    V toWorld(V v)const{return origin+frame.dir(v)*rig.units;}
    void start(int mode){
        prepare(0);
        sim=body.get();
        sim->restore(ready);
        rig.cached=false;
        sim->opt.mode=Mode(clamp(mode,0,2));
        V face{sin(p->rot[1]),0,cos(p->rot[1])};
        frame={face,cross(UP,face),UP,{}};
        floor=p->p[1];if(abs(p->ground[1]-floor)<2)floor=p->ground[1];
        neutral=sim->a[sim->body.pelvis].p.flat();
        origin=read3(p->p)-frame.dir(neutral)*rig.units;origin.y=floor;
        since=age=quiet=0;envelope=0;turnOff=false;fade=0;
        oldPos=read3(p->p);rescue=landingDelay=0;
    }
    void impact(LabActor &op,int dmg,double power){
        Sim &s=*sim;
        const Body &b=s.body;
        V away=horizontal(read3(p->p)-read3(op.p)).unit();
        V gameHit=read3(p->hit),modelHit=frame.localDir(gameHit-origin)/rig.units;
        V dir=frame.localDir(away);
        if(p->react>1 && std::isfinite(p->direction)){
            V force{sin(p->direction),0,cos(p->direction)};
            if(dot(away,force)>.32)dir=frame.localDir(force);
        }
        if(!sane(modelHit)||(modelHit-s.com).len()>1.45||modelHit.z<.03)modelHit=s.a[b.rib].point({.122,0,.15});
        // Closest articulated volume to the actual hit spark.
        double best=9.;int body=b.rib;V near;
        auto test=[&](int id,V a,V t,double radius){
            V d=t-a;V at=a+d*sat(dot(modelHit-a,d)/max(.0001,d.len2()));
            double score=(modelHit-at).len()-radius;
            if(score<best){best=score;body=id;near=at+(modelHit-at).cap(radius);}
        };
        test(b.skull,s.a[b.skull].p,s.head(),.122);
        test(b.rib,s.a[b.rib].p,s.a[b.neck].p,.155);
        test(b.lower,s.a[b.pelvis].p,s.a[b.rib].p,.147);
        for(int k:{LS,RS}){
            auto &l=b.l[k];
            test(l.thigh,s.a[l.thigh].p,s.a[l.calf].p,.087);
            test(l.calf,s.a[l.calf].p,s.a[l.foot].p,.067);
            test(l.shoulder,s.a[l.shoulder].p,s.a[l.fore].p,.073);
            test(l.fore,s.a[l.fore].p,s.palm(k),.057);
        }
        // Body part indices come from a hit against an actual native hurtbox.
        if(p->node>=0){
            int node=p->node;
            if(node>=46&&node<=51)body=b.skull;
            else if(node==17)body=b.rib;
            else if(node==16||node==3)body=b.lower;
            else for(int j:{LS,RS}){
                auto &l=b.l[j];int k=j?9:13, ar=j?19:33;
                if(node==k)body=l.thigh;else if(node==k+1||node==k+2)body=l.calf;
                if(node==ar)body=l.shoulder;else if(node==ar+1||node==ar+2)body=l.fore;
            }
            V start=s.a[body].p;
            near=start+(modelHit-start).cap(body==b.skull?.138:body==b.rib?.245:.235);
        }
        // Repeating hits transfer momentum into the *same* body as it
        // moves. Identical blows produce the same impulse regardless of order.
        double thrust=clamp(19.+sqrt((double)dmg)*.88+max(0,dmg-380)*.081,18.,255.);
        double vertical=.08+(body==b.skull?.1:0.);
        double curve=clamp((modelHit-s.com).y,-.22,.22);
        if(dmg>740)vertical+=.34;
        if(abs(p->launch2)>.05&&abs(p->launch2)<1.65){
            vertical+=clamp(-sin(p->launch2)*1.45,-1.,1.4);
            thrust=max(thrust,128.);
        }
        V nativeV=frame.localDir(read3(p->v));
        if(nativeV.len()>.25&&sane(nativeV)){
            dir=mix(dir,nativeV.unit(),.51).unit();
            thrust*=1.+.35*sat(nativeV.len()/5.);
        }
        if(dmg<125)thrust*=.47;
        if(body==b.skull)thrust*=.86;
        // Keep the impact localized. The following action, never the
        // damage number, decides whether to enter a true flight reaction.
        // The rush's native root already supplies part of the push. Its
        // secondary impulse acts at the contact point, with no root spring.
        if(balance.engaged){
            if(p->react==12||p->react==13){
                thrust=clamp(31.+sqrt(double(dmg))*.57,32.,57.);
                vertical=.14;
            }else{
                double body=max(Balance::response(*p),max(balance.stagger,balance.exhaustion));
                thrust*=.77*mix(.37,1.,body)*Balance::vulnerability(*p);
            }
        }
        V J=(dir+Z*vertical+left(s.home)*curve*.85).unit()*(power*min(thrust,80.));
        if(!s.fighting)J*=.78;
        s.hit(body,near,J,body!=b.skull&&dmg>500);
        p->impulse=dmg;
        rescue=0;since=0;fade=0.;turnOff=false;quiet=0;
    }
#include "combat.inc"
    void react(LabState& world,int i,Sim::Neutral &neutralPose,bool &warm){
        LabActor &a=world.a[i];
        if(!a.valid||a.opponent<0||a.opponent>=world.count||!world.a[a.opponent].valid){
            reset();return;
        }
        LabActor &other=world.a[a.opponent];
        if(identity!=a.id||boneCount!=a.number||a.rescue){
            reset();identity=a.id;boneCount=a.number;
        }
        p=&a;
        bool good=rig.parse(a);

        if(!good||world.clear||world.stock||a.hp<=0||world.tick<4){
            reset();health=a.hp;if(!good)a.status=-1;return;
        }
        if(!world.paused && ready.state.empty()){
            // Settle one reference pose and reuse it for every slot. Building
            // ten identical neutral states on the first exchange causes a hitch.
            if(!neutralPose.state.empty() && warm){ prepare(0);ready=neutralPose;warm=false; }
            else if(warm){prepare(16);warm=false;if(!ready.state.empty())neutralPose=ready;}
        }
        int lost=health>0?health-a.hp:0;
        health=a.hp;
        // Some throwers spend up to thirty more frames in their follow-
        // through after the victim has already entered ordinary knockback.
        bool released=world.tick-flight.lastHeld<=3||(!light&&sim&&flight.thrown);
        bool held=Flight::coupled(a.act)||(Flight::coupled(other.act)&&!released);
        bool locked=held||a.scene;
        combat(world,a,other,lost,locked);
    }
};
struct Match{
    Player people[LAB_MAX_ACTORS];
    Sim::Neutral neutral;
    int count=0;
    void update(LabState& w){
        if(count!=w.count||w.tick<=1||w.clear){
            for(int i=0;i<max(count,w.count);i++)people[i].reset();
            count=w.count;
        }
        bool warm=true;
        for(int i=0;i<count;i++)people[i].react(w,i,neutral,warm);
    }
};
}
#ifdef _WIN32
#define AR_EXPORT __declspec(dllexport)
#else
#define AR_EXPORT __attribute__((visibility("default")))
#endif
extern "C" AR_EXPORT int ActiveRagdollStep(LabState *world,uint32_t size){
    if(!world || size!=sizeof(LabState)||world->version!=LAB_VERSION||
       world->count<2||world->count>LAB_MAX_ACTORS)return 0;
    try{
        static motion::Match match;
        world->mode=lab::Active;world->power=1.f;
        match.update(*world);
        return 1;
    }catch(const std::exception& e){
        fprintf(stderr,"Active ragdolls: %s\n",e.what());
    }catch(...){}
    for(auto& a:world->a){a.apply=0;a.status=-6;}
    return 0;
}
#include "pcsx2.inc"

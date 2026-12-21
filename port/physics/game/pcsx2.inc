/* TTM EE mailbox v6. The adapter owns copies only. All memory access to the
   game is handled by the launcher and the verified guest program. */
namespace ee {
using u32=uint32_t;
constexpr size_t inSize=0x4000,outSize=0x5000,limit=121;
struct Mesh {
    int id,pop;
    u32 node,reserved;
    float bind[4],rest[4];
    LabMat pose;
};
struct Source {
    u32 actor,model,skeleton;
    int action,id,hp,maxHp,flags,target;
    u32 contacts;
    int next,react,frozen,behind,enemy;
    float direction,launch,launch2;
    int anim;
    float clock,scale;
    int team,count,reserved;
    float pos[4],v[4],ground[4],normal[4],rot[4],visual[4];
    LabMat matrix;
    float hit[4];
    u32 pad[12];
    Mesh bones[limit];
};
struct Result {
    u32 actor,model,skeleton;
    int action,count,anim,next,commands;
    float root[4],carry[4];
    struct Pair { LabMat world,parent; } pose[limit];
};
static_assert(sizeof(Mesh)==112 && sizeof(Source)==0x140+limit*112 && sizeof(Source)<inSize);
static_assert(sizeof(Result)==0x40+limit*128 && sizeof(Result)<outSize);
struct Slot { u32 actor,model,skeleton; int hp; };
struct Session{
    LabState world{};
    Slot last[LAB_MAX_ACTORS]{};

    bool sample(int i, const Source& s){
        auto& a=world.a[i];
        if(!s.actor||!s.model||!s.skeleton||s.count<=0||s.count>int(limit)||
           s.id<0||s.id>=12||s.hp<=0||s.hp>10000000||s.maxHp<=0||
           s.team<0||s.team>=LAB_MAX_ACTORS)return false;
        const Slot& prior=last[i];
        a.rescue=prior.actor!=s.actor||prior.model!=s.model||prior.skeleton!=s.skeleton;
        a.id=s.id;a.hp=s.hp;a.maxHp=s.maxHp;a.act=s.action;a.anim=s.anim;
        a.flags=s.flags;a.scale=s.scale;a.clock=s.clock;
        a.next=s.next;a.react=s.react;a.frozen=s.frozen;a.behind=s.behind;a.enemy=s.enemy;
        a.direction=s.direction;a.launch=s.launch;a.launch2=s.launch2;
        a.apply=a.follow=a.block=a.motion=a.phase=a.impulse=a.actionLock=a.status=0;
        a.tip=a.numSteps=a.numFalls=a.numStands=a.guards=0;
        a.strain=a.spin=a.travel=a.pace=a.peak=a.weight=a.level=a.thud=0;
        a.node=-1;a.scene=0;a.opponent=-1;a.number=s.count;
        memset(a.carry,0,sizeof a.carry);
        memcpy(a.p,s.pos,16);memcpy(a.v,s.v,16);memcpy(a.normal,s.normal,16);
        memcpy(a.ground,s.ground,16);memcpy(a.rot,s.rot,16);memcpy(a.visual,s.visual,16);
        memcpy(a.hit,s.hit,16);memcpy(a.goal,a.p,16);
        a.model=s.matrix;
        for(auto v:{a.p,a.v,a.normal,a.ground,a.rot,a.visual})
            if(!motion::sane(motion::read3(v)))return false;
        if(!std::isfinite(s.clock)||!std::isfinite(s.scale))return false;
        int stack[limit],depth=0;
        for(int j=0;j<s.count;j++){
            const auto& b=s.bones[j];
            if(!b.node||b.id<0||b.id>=int(limit)||b.pop<0)return false;
            auto& q=a.joint[j];
            q.parent=depth?stack[depth-1]:-1;q.id=b.id;
            q.world=b.pose;memcpy(q.bind,b.bind,16);memcpy(q.offset,b.rest,16);
            stack[depth++]=j;
            if(j+1<s.count){
                if(b.pop>depth)return false;
                depth-=b.pop;
            }
        }
        return true;
    }
    static bool scripted(int act){
        return (act>=0xec&&act<=0xf8)||act==0xfa||act==0xfc||
               (act>=0x103&&act<=0x132)||(act>=0x139&&act<=0x13b);
    }
    void contact(int i,const unsigned char* packet){
        auto src=[&](int k)->const Source& {return *reinterpret_cast<const Source*>(packet+k*inSize);};
        const Source& u=src(i);
        auto &a=world.a[i];
        double best=-1e30;
        for(int k=0;k<world.count;k++){
            auto& v=world.a[k];
            if(k==i||!v.valid||src(k).team==u.team)continue;
            double d2=(motion::read3(a.p)-motion::read3(v.p)).len2();
            double score=(k==u.target?1.:0.)-d2/(d2+2400.);
            bool touching=(src(k).contacts>>u.id)&1;
            if(touching)score+=4;
            if(v.enemy==i&&(touching||a.react!=1))score+=8;
            if(score>best){a.opponent=k;best=score;}
        }
        if(a.opponent<0){a.valid=0;return;}
        const Source& b=src(a.opponent);
        a.scene=scripted(a.act)||scripted(b.action);
        // Score the closest visible body part to the spark. If a punch has no
        // spark, use the nearest striking hand/foot to the defender's torso.
        if(a.rescue||last[i].hp<=a.hp)return;
        lab::V origin=motion::read3(a.p);
        lab::V pt=motion::read3(a.hit);
        bool spark=motion::sane(pt)&&pt.len2()>.0001&&(pt-origin).len2()<28.*28.;
        if(!spark && !((b.contacts>>u.id)&1))return;
        double near=1e6;
        for(int n=0;n<a.number;n++){
            int id=a.joint[n].id;
            if(id!=3&&id!=16&&id!=17&&id!=47&&id!=10&&id!=14&&id!=19&&id!=33)continue;
            auto at=motion::read3(a.joint[n].world.m[3]);
            auto check=[&](lab::V p){
                double d=(at-p).len2();
                if(d<near){near=d;a.node=id;motion::write3(a.hit,p);}
            };
            if(spark)check(pt);
            else for(int j=0;j<b.count;j++){
                int part=b.bones[j].id;
                if(part==21||part==35||part==11||part==15)check(motion::read3(b.bones[j].pose.m[3]));
            }
        }
    }
    static int publish(const Source& s,const LabActor &a,Result& out){
        out.actor=0;
        if(!a.valid||!a.apply||!a.motion||a.motion==8||a.scene)return 0;
        out.model=s.model;out.skeleton=s.skeleton;out.action=s.action;
        out.count=s.count;out.anim=s.anim;out.next=s.next;
        out.commands=0;
        memcpy(out.root,s.pos,16);memset(out.carry,0,16);
        if(!a.frozen && (a.flags&(LAB_FLOOR|LAB_WALL|LAB_QUEUE))==LAB_FLOOR){
            if(a.motion==5 && a.tip&&a.numFalls)out.commands|=1;
            if((s.action==0xd8||(s.action>=0xdb&&s.action<=0xde)||
                (a.motion==1&&(s.action==11||s.action==0x43)&&a.next==-1))&&
                (a.carry[0]||a.carry[2])){
                out.commands|=2;
                out.carry[0]=a.carry[0];out.carry[2]=a.carry[2];
            }
            if(a.thud>0)out.commands|=4;
        }
        for(int j=0;j<a.number;j++){
            auto& bone=a.joint[j];auto &p=out.pose[j];
            p.world=bone.world;
            p.parent=(bone.parent>=0)?a.joint[bone.parent].world:a.model;
            for(auto& row:p.world.m)for(float v:row)if(!std::isfinite(v))return 0;
        }
        out.actor=s.actor;
        return 1;
    }
    int tick(int n,int now,const unsigned char* packet,unsigned char* output,u32* metrics){
        if(now<=1||world.count!=n)memset(last,0,sizeof last);
        world.tick=now;world.version=LAB_VERSION;world.count=n;
        for(int i=0;i<n;i++)
            world.a[i].valid=sample(i,*reinterpret_cast<const Source*>(packet+i*inSize));
        for(int i=0;i<n;i++)if(world.a[i].valid)contact(i,packet);
        if(!ActiveRagdollStep(&world,sizeof world))return -1;
        int mask=0;
        for(int i=0;i<n;i++){
            auto &s=*reinterpret_cast<const Source*>(packet+i*inSize);
            auto &a=world.a[i];
            last[i]=a.valid ? Slot{s.actor,s.model,s.skeleton,s.hp}:Slot{};
            auto& result=*reinterpret_cast<Result*>(output+i*outSize);
            if(publish(s,a,result))mask|=1<<i;
            if(metrics)metrics[i]=a.valid ? (a.motion&255)|((a.status&255)<<8)|
                ((a.flags&255)<<16)|((result.actor?result.commands:0)<<24):0;
        }
        return mask;
    }
};
}
extern "C" AR_EXPORT int ActiveRagdollEE(unsigned version,int n,int tick,
    const unsigned char* packet,unsigned length,unsigned char *out,unsigned capacity,uint32_t *metrics){
    if(version!=LAB_VERSION||n<2||n>LAB_MAX_ACTORS||tick<1||!packet||!out||
       length!=n*ee::inSize||capacity!=n*ee::outSize)return -1;
    static ee::Session session;
    return session.tick(n,tick,packet,out,metrics);
}

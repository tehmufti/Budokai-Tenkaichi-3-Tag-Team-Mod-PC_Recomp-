#pragma once
#include "iface.h"
#include "../src/lab.hpp"
#include <memory>
namespace motion{
using namespace lab;
inline V read3(const float *t){return {t[0],t[1],t[2]};}
inline void write3(float *p,V q){p[0]=(float)q.x;p[1]=(float)q.y;p[2]=(float)q.z;}
inline Frame pose(const LabMat& m){
    return {read3(m.m[0]).unit(),read3(m.m[1]).unit(),read3(m.m[2]).unit(),read3(m.m[3])};
}
inline Frame rev(Frame f){
    Frame v{f.localDir(X),f.localDir(Y),f.localDir(Z),f.local({})};return v;
}
inline Frame rot(Frame f){f.p={};return f;}
inline Frame align(V a,V b){
    a=a.unit();b=b.unit();
    V c=cross(a,b);double d=1+dot(a,b);
    if(d<.00001)return Frame::roll(PI);
    auto r=[&](V u){return u+cross(c,u)+cross(c,cross(c,u))/d;};
    return {r(X),r(Y),r(Z),{}};
}
struct Quat{
    double w;V v;
    Quat operator*(double d)const{return {w*d,v*d};}
    Quat operator+(Quat b)const{return {w+b.w,v+b.v};}
    Frame asFrame() const{
        double k=2./(w*w+dot(v,v));
        auto f=[&](V a){return a+cross(v,cross(v,a)+a*w)*k;};
        return {f(X),f(Y),f(Z),{}};
    }
};
inline Quat fromFrame(const Frame& a){
    double sum=a.x.x+a.y.y+a.z.z;
    if(sum>0){double w=sqrt(1.+sum)*.5;return {w,V{a.y.z-a.z.y,a.z.x-a.x.z,a.x.y-a.y.x}/(4*w)};}
    if(a.x.x>a.y.y&&a.x.x>a.z.z){
        double h=.5*sqrt(1+a.x.x-a.y.y-a.z.z);
        return {(a.y.z-a.z.y)/(4*h),{h,(a.y.x+a.x.y)/(4*h),(a.z.x+a.x.z)/(4*h)}};
    }
    if(a.y.y>a.z.z){
        double h=.5*sqrt(1+a.y.y-a.x.x-a.z.z);
        return {(a.z.x-a.x.z)/(4*h),{(a.x.y+a.y.x)/(4*h),h,(a.z.y+a.y.z)/(4*h)}};
    }
    double h=.5*sqrt(1+a.z.z-a.x.x-a.y.y);
    return {(a.x.y-a.y.x)/(4*h),{(a.x.z+a.z.x)/(4*h),(a.y.z+a.z.y)/(4*h),h}};
}
inline Frame lerpPose(Frame a,Frame b,double t){
    if(t>.99999)return b;
    if(t<.00001)return a;
    Quat p=fromFrame(a),q=fromFrame(b);
    double signQ=p.w*q.w+dot(p.v,q.v)<0?-1:1;
    Frame f=(p*(1-t)+q*(signQ*t)).asFrame();f.p=mix(a.p,b.p,t);
    return f;
}
inline bool sane(V p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&p.len2()<1.e10;}
// BTL model axes are left/down/back. Physical link frames are forward/left/up.
// Rest transforms come from the loaded costume instead of canonical limb lengths.
const Frame bindBasis{Y,-Z,-X,{}};
// Per-region blend. In combat the engine owns travel and timing. For a light
// hit we can yield at a shoulder without moving either planted foot.
struct Tissue{
    double anchor=1.,hips=1.,spine=1.,arms=1.,legs=1.,head=1.,ik=1.;
    double plane=1e6,residual=0,landed=0;
    double inertia=0,brace[2]{},soles=0;
    bool fromHit=false;
    double amount(int id)const{
        if(id==2)return anchor;
        if(id==3)return hips;
        if(id>=8&&id<=15)return legs;
        if(id==16||id==17)return spine;
        if(id==46||id==47)return head;
        return arms;
    }
};
struct Hierarchy{
    int index[LAB_MAX_BONES];
    Frame placed[LAB_MAX_BONES],animated[LAB_MAX_BONES],previous[LAB_MAX_BONES];
    // World rotations of the last visible pose for angular slew limiting.
    // Store positions relative to the true root so ordinary motion isn't
    // delayed by a frame, even when the camera changes sides.
    Frame visible[LAB_MAX_BONES];
    bool cached=false;
    LabActor *data;
    V rest(int id)const{return read3(data->joint[index[id]].offset);}
    V bind(int id)const{return read3(data->joint[index[id]].bind);}
    V pos(int id)const{return animated[index[id]].p;}
    double scale=1,units=10;
    bool parse(LabActor &a){
        if(a.number<1||a.number>LAB_MAX_BONES)return false;
        data=&a;
        std::fill_n(index,LAB_MAX_BONES,-1);
        for(int i=0;i<a.number;i++){
            LabJoint &b=a.joint[i];
            if(b.parent < -1||b.parent>=i||b.id<0||b.id>=LAB_MAX_BONES)return false;
            // Some BT4 costumes have several mesh records sharing a node.
            // Match the engine: the final occurrence owns the world matrix.
            index[b.id]=i;
            animated[i]=pose(b.world);
            if(!sane(animated[i].p))return false;
        }
        for(int id:{0,1,2,3,8,9,10,11,12,13,14,15,16,17,18,19,20,21,32,33,34,35,46,47})
            if(index[id]<0)return false;
        scale=read3(a.model.m[0]).len();
        units=(rest(10).len()+rest(11).len()+rest(14).len()+rest(15).len())*scale/(.888*2);
        // Short fighters can have a normal torso and very short legs. Keep
        // the leg measure for floor reach. Verify the torso separately so a
        // missing joint or a giant cannot slip through the short-rig path.
        const double head=abs(bind(47).y)*scale;
        return units>2.5 && units<17 && scale>.3 && scale<2.
            && head>4 && head<29 && head/units>.9 && head/units<3.2;
    }
    // Solve the two-bone chain against a pressure-sensing sole. The real costume
    // determines both radii. The knee plane comes from the physics hinge.
    void alignLimb(int start,V to,V bend,double weight){
        const int j0=index[start],j1=index[start+1],j2=index[start+2];
        Frame& b=placed[j0];Frame& c=placed[j1];Frame& e=placed[j2];
        V u=c.p-b.p, v=e.p-c.p;
        double x=u.len(),y=v.len(),d=clamp((to-b.p).len(),abs(x-y)+.015,x+y-.004);
        if(x<.05||y<.05||!sane(to))return;
        V z=(to-b.p).unit();
        if(z.len2()<.9)return;
        // Project into the plane around the new limb axis. A tiny contact
        // weight must not rotate the knee a half turn when IK switches on.
        auto plane=[&](V q){return q-dot(q,z)*z;};
        auto twist=[&](V axis,V dst,double t,double limit){
            if(axis.len()<.002)return dst.unit();
            if(dst.len()<.002)return axis.unit();
            V a=axis.unit(),b=cross(z,a);
            double arc=atan2(dot(b,dst),dot(a,dst));
            double q=clamp(arc*t,-limit,limit);
            return a*cos(q)+b*sin(q);
        };
        V w=twist(plane(u),plane(bend),sat(weight),PI);
        if(w.len()<.002)return;
        double f=(x*x-y*y+d*d)/(2*d);
        double radius=sqrt(max(0.,x*x-f*f));
        if(cached && radius>.04*units){
            V from=visible[j1].p-visible[j0].p;
            V chord=visible[j2].p-visible[j0].p;
            // Carry the old hinge direction to this frame without twisting.
            // Near a tucked foot the pole and limb can become parallel.
            V pole=align(chord,z).dir(from);
            double limit=mix(1.24,.51,smooth(.05,.28,radius/units));
            w=twist(plane(pole),w,1.,limit);
        }
        V k=z*f+w*radius, t=z*d-k;
        Frame p=align(u,k)*rot(b);p.p=b.p;
        Frame q=align(v,t)*rot(c);q.p=b.p+k;
        b=p;c=q;e.p=q.p+t;
    }
    // Segment axes are defined once for both directions of the conversion.
    Frame correct(int id){
        auto ray=[&](int child){return bindBasis.dir(rest(child));};
        if(id==9||id==10||id==13||id==14)return align(ray(id+1),-Z);
        if((id>=19&&id<=21)||(id>=33&&id<=35)){
            Frame ab=Frame::roll((id<30?1.:-1.)*PI*.5);
            return id==21||id==35?ab:align(ab.dir(ray(id+1)),-Z)*ab;
        }
        return {};
    }
    Frame measured(int id) {
        return rot(animated[index[id]])*rev(bindBasis)*rev(correct(id));
    }
    static void writePose(LabMat &m,const Frame &f,V lift={}){
        write3(m.m[0],f.x*read3(m.m[0]).len());write3(m.m[1],f.y*read3(m.m[1]).len());
        write3(m.m[2],f.z*read3(m.m[2]).len());write3(m.m[3],f.p+lift);
    }
    void hold(){
        // A freeze can be rendered repeatedly. Reapplying the arm solve or
        // damping the same target again would move it through hit stop.
        for(int j=0;j<data->number;j++){
            Frame &f=placed[j];
            f=visible[j];f.p+=read3(data->p);
            writePose(data->joint[j].world,f);
        }
    }
    bool transfer(Sim &s,Frame map,V base,double alpha,V gameScroll,double lift=0,const Tissue *mask=nullptr){
        const Body& b=s.body;
        auto P=[&](V u){return base+map.dir(u)*units;};
        auto position=[&](int id){return P(s.a[id].p);};
        auto basis=[&](int k,Frame correction={}){
            return map*rot(s.a[k])*correction*bindBasis;
        };
        V pelvis=position(b.pelvis);
        Frame link[60]{};
        bool fixed[60]{};
        auto set=[&](int id,Frame f){link[id]=f;fixed[id]=true;};
        set(2,rot(pose(data->model)));set(3,basis(b.pelvis));
        set(16,basis(b.lower));set(17,basis(b.rib));set(46,basis(b.neck));set(47,basis(b.skull));
        for(int sideId:{0,1}){
            const Limb &l=b.l[sideId];const int k=sideId?9:13;const int a=sideId?19:33;
            set(k-1,basis(b.pelvis));set(k,basis(l.thigh,correct(k)));
            set(k+1,basis(l.calf,correct(k+1)));set(k+2,basis(l.foot));
            set(a-1,basis(l.clav));set(a,basis(l.shoulder,correct(a)));
            set(a+1,basis(l.fore,correct(a+1)));set(a+2,basis(l.palm,correct(a+2)));
        }
        bool leaving=mask&&mask->residual>0&&cached;
        bool entering=mask&&mask->fromHit&&cached;
        for(int i=0;i<data->number;i++){
            LabJoint &node=data->joint[i];int id=node.id,p=node.parent;
            Frame live=animated[i];live.p+=gameScroll;
            Frame next=live;
            if(p>=0){
                auto &par=placed[p];Frame rel=rev(animated[p])*animated[i];
                if(id<60&&fixed[id]){
                    double t=alpha*(mask?mask->amount(id):1.);
                    int parentId=data->joint[p].id;
                    // Blend in the parent frame so a 180-degree recovery turn
                    // cannot unwind the neck, shoulders and feet in opposite directions.
                    if(id>3 && parentId<60 && fixed[parentId]){
                        Frame goal=rev(rot(link[parentId]))*rot(link[id]);
                        Frame local=leaving?lerpPose(rel,previous[i],mask->residual):
                            lerpPose(entering?previous[i]:rel,goal,t);
                        next=rot(par)*rot(local);
                    }else if(id==3&&leaving)next=lerpPose(live,previous[i],mask->residual);
                    else next=lerpPose(entering?previous[i]:live,link[id],t);
                    // The down action starts with a lying frame. During an
                    // unplanned fall blend from the last upright pose instead.
                    V from=entering?previous[i].p+read3(data->p):live.p;
                    next.p=id==2?mix(from,pelvis,t):par.point(mix(entering&&id>3?previous[i].p:rel.p,rest(id)*scale,t));
                }else next=par*rel;
                if(id>=2 && id<60 && fixed[id] && mask && mask->inertia>.001 && cached){
                    const Frame &old=visible[i];
                    double limit=(id==3||id==16||id==17)?.315:(id==46||id==47)?.42:.55;
                    double diff=angleError(old,next).len();
                    double ratio=min(.70,limit/max(.001,diff));
                    Frame slewed=lerpPose(rot(old),rot(next),mix(1.,ratio,mask->inertia));
                    slewed.p=next.p;
                    if(id==2){
                        V start=old.p+read3(data->p);
                        V change=((next.p-start)*.68).cap(.129*units);
                        slewed.p=mix(next.p,start+change,mask->inertia);
                    }
                    next=slewed;
                }
            }
            placed[i]=next;
        }
        double ik=leaving?0.:mask?mask->ik:1.;
        // Both hand and ankle endpoints are corrected at contact. Outside of
        // contact they retain the costume's unique proportions, down to fingers.
        for(int j:{0,1}){
            auto &l=b.l[j];int k=j?9:13;int a=j?19:33;
            Frame &foot=placed[index[k+2]];
            double on=ik*alpha*smooth(.155,.022,s.feet[j].sole);
            if(mask&&mask->soles>0.)on=max(on,mask->soles);
            if(on>.001){
                double height=clamp(abs(bind(k+2).y)*scale,units*.069,units*.14);
                V t=position(l.foot)+map.z*(height-units*.087);
                alignLimb(k,mix(foot.p,t,on),map.dir(s.a[l.thigh].x),on);
            }
            double lean=ik*alpha*smooth(.32,.075,s.palm(j).z);
            double guard=mask?mask->brace[j]:0.;
            if(lean>.001||guard>.001){
                Frame hand=placed[index[a+2]];
                V target=mix(hand.p,position(l.palm),lean);
                V pole=map.dir(-s.a[l.shoulder].x);
                if(guard>.001){
                    // Two arms cover opposite halves of the solar plexus.
                    // Use the posed thorax as a moving reference. Avoid
                    // threading the forearm through the fighter's stomach.
                    Frame rib=rot(placed[index[17]])*rev(bindBasis);
                    V pad=V(.234,side(j)*.133,j==LS?.0:.073);
                    V hold=placed[index[17]].p+rib.dir(pad)*units;
                    target=mix(target,hold,guard);
                    V elbow=placed[index[a+1]].p-placed[index[a]].p;
                    V bend=rib.dir(V(-.23,side(j)*.71,-.76));
                    pole=mix(elbow.unit(),bend,guard);
                }
                alignLimb(a,target,pole,max(guard,lean));
                for(int i=index[a+2]+1;i<data->number;i++){
                    int p=data->joint[i].parent;
                    if(p<index[a+2])break;
                    placed[i].p+=placed[index[a+2]].p-hand.p;
                }
            }
        }
        // Animation may carry the fighter inches above an uneven floor. Keep
        // loose elbows, boots and skull clear without changing the fighter root.
        if(mask&&mask->plane<1e5){
            // The game is Y-down. Its ground sample is a point on the
            // current triangle plus a normal. Let a tumbling body lie along
            // that triangle without tilting the actor root or its hitboxes.
            const V pivot{data->p[0],mask->plane,data->p[2]};
            const V up{0.,-1.,0.};
            V n=read3(data->normal);
            if(!(data->flags&LAB_FLOOR)||!sane(n)||n.len2()<.5||abs(n.y)<.62)n=up;
            else n=(n.y>0?-n:n).unit();
            const double roll=mask->landed*alpha;
            V support=mix(up,n,roll).unit();
            if(roll>0. && dot(up,support)<.999998){
                const Frame turn=align(up,support);
                for(int j=0;j<data->number;j++)if(data->joint[j].id>=2){
                    Frame &f=placed[j];
                    f=turn*f;
                    f.p+=pivot-turn.dir(pivot);
                }
            }
            double correction=0;
            auto stop=[&](int id,double radius){
                auto j=index[id];
                if(j<0)return;
                const double skin=radius*units;
                const double limit=mask->plane+clamp(dot(placed[j].p-pivot,V{support.x,0,support.z})/-support.y,
                                                     -.75*units,.75*units);
                const double stock=max(limit,animated[j].p.y+skin);
                correction=max(correction,placed[j].p.y+skin-mix(stock,limit,roll));
            };
            stop(3,.124);stop(17,.137);stop(47,.155+.048*roll);
            for(int k:{9,13}){stop(k+1,.080);stop(k+2,.088);}
            for(int k:{19,33}){stop(k+1,.062);stop(k+2,.082);}
            if(correction>0)for(int j=0;j<data->number;j++)if(data->joint[j].id>=2)placed[j].p.y-=correction;
        }
        for(int j=0;j<data->number;j++){
            auto& bone=data->joint[j];
            Frame f=placed[j];auto &m=bone.world;
            if(mask&&bone.parent>=0&&bone.id<60&&fixed[bone.id]&&!entering)
                previous[j]=bone.id>3?rev(placed[bone.parent])*f:Frame(f.x,f.y,f.z,f.p-read3(data->p));
            if(!sane(f.p)||!sane(f.x)||!sane(f.y)||!sane(f.z)||(f.p-read3(data->p)).len()>200)return false;
            if(mask){visible[j]=f;visible[j].p-=read3(data->p);}
            writePose(m,f,map.z*lift);
        }
        cached=mask!=nullptr;
        return true;
    }
};
}

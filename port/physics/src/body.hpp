#pragma once
#include "common.hpp"

namespace lab {
// Local +X is forward, +Y is left. Kilograms, metres, Newtons, seconds.
// Independent axes at each pivot keep anatomical twist and bend limits separate.
struct Motor {
    string name;
    double lo,hi,rest,upright,twist,frequency,effort,buffer;
    int body=-1,dof=-1,qadr=-1;
};
struct Limb {
    int clav, shoulder,fore,palm, thigh,calf,foot,toes;
    int lift,reach,ab,flex,twist,bend,spin,cock,wrist;
    int turn,out,hip,knee,roll,ankle,toe;
};
struct Body {
    string xml;
    vector<Motor> motor;
    int pelvis,lower,rib,neck,skull;
    int ls,ts,cs,head;
    Limb l[2]{};
    int id=0;
    void part(const string& name,V pos){
        xml+="<body name='"+name+"' pos='"+fmt(pos)+"'>";
    }
    void endpart(){xml+="</body>";}
    // Damping here is the small amount of joint viscosity that exists even
    // with all control disabled. The limit constraint is a final stop.
    int joint(string name,V ax,double lo,double hi,double rest,double up,double inertia,double visc,double hz,double effort,double band=16.){
        int n=(int)motor.size();
        motor.push_back({name,lo*rad,hi*rad,rest*rad,up*rad,inertia,hz,effort,band*rad});
        xml+="<joint type='hinge' name='"+name+"' axis='"+fmt(ax)+"' range='"+std::to_string(lo)+" "+std::to_string(hi)+"' armature='"+std::to_string(inertia)+"' damping='"+std::to_string(visc)+"'/>";
        return n;
    }
    void cap(double r,V a,V b,double mass,string attr=""){
        xml+="<geom type='capsule' size='"+std::to_string(r)+"' fromto='"+fmt(a)+" "+fmt(b)+"' mass='"+std::to_string(mass)+"' "+attr+"/>";
    }
    void box(V size,V mid,double mass,string attr=""){
        xml+="<geom type='box' size='"+fmt(size)+"' pos='"+fmt(mid)+"' mass='"+std::to_string(mass)+"' "+attr+"/>";
    }
    int spine(string s, V limits, V normal, double st, double force, double inert, double damping){
        int k=joint(s+"Yaw",Z,-limits.z,limits.z,0,0,inert,damping,st,force*.75,12);
        joint(s+"Lean",X,-limits.x,limits.x,0,0,inert,damping,st,force*.82,12);
        joint(s+"Flex",Y,-normal.z,limits.y,normal.x,normal.y,inert,damping,st,force,12);
        return k;
    }
    explicit Body(const Field& f){
        xml="<mujoco model='Impact Lab'>"
        "<compiler angle='degree' autolimits='true' inertiafromgeom='true'/>"
        "<option timestep='0.0020833333333333333' gravity='0 0 -9.81' integrator='implicitfast' cone='elliptic' impratio='10' solver='Newton' iterations='20' tolerance='1e-9'><flag multiccd='enable'/></option>"
        "<default><geom group='1' contype='1' conaffinity='3' condim='3' friction='0.76 .006 .0004' solref='.009 1' solimp='.92 .997 .0015' margin='.0006'/>"
        "<joint solreflimit='.012 1.04' solimplimit='.94 .999 .025' limited='true' /></default>"
        "<worldbody><geom name='base' type='plane' group='0' pos='"+fmt(Z*f.floor)+"' size='0 0 .1' contype='2' conaffinity='1' friction='.80 .004 .0003'/>";
        for(const auto& b:f.boxes)box(b.r,b.mid,0,"group='0' contype='2' conaffinity='1'");
        part("hips",{0,0,.975});
        xml+="<freejoint name='float'/>";
        cap(.108,{0,-.083,.027},{0,.083,.027},11.45);
        part("waist",{0,0,.10});ls=spine("lumb",{25,37,18},{6,3,26},32,204,.085,1.1);
        cap(.093, {-.004,-.051,.078},{-.004,.051,.078},6.45);
        part("thorax",{0,0,.146});ts=spine("chest",{23,32,36},{8,-1,24},34,166,.063,1.06);
        cap(.117,{.009,-.072,.117},{.009,.072,.117},11.65);
        cap(.089,{-.002,-.106,.222},{-.002,.106,.222},5.2);
        part("neck",{-.012,0,.275});cs=spine("cerv",{22,34,40},{12,-4,30},27,40,.019,.31);
        cap(.054,{0,0,.013},{.013,0,.074},.93);
        part("head",{.015,0,.079});head=spine("head",{27,40,45},{10,2,43},34,34,.015,.27);
        cap(.101, {0,0,.028},{-.009,0,.107},4.6);
        cap(.066,{.049,0,.006},{.060,0,.055},.29);
        endpart();endpart();
        for(int i:{LS,RS}){
            auto &a=l[i];double s=side(i);string n=lr(i);
            part(n+"blade",{0,s*.073,.239});
            a.reach=joint(n+"ScapPro",-s*Z,-20,32,9,8,.018,.25,29,42,9);
            a.lift=joint(n+"ScapUp",s*X,-18,29,0,3,.018,.27,31,51,10);
            cap(.052,{0,s*.024,0},{0,s*.115,.002},.74,"contype='0' conaffinity='0'");
            part(n+"upper",{0,s*.138,.001});
            a.flex=joint(n+"ShoulderF",-Y,-72,171,31,22,.017,.259,23,92,22);
            a.ab=joint(n+"ShoulderA",s*X,-47,131,19,18,.017,.238,24,81,22);
            a.twist=joint(n+"ShoulderT",s*Z,-87,81,-12,-24,.012,.166,22,54,20);
            cap(.061,{0,0,-.012},{0,0,-.112},1.04);
            cap(.055,{0,0,-.126},{0,0,-.288},1.17);
            part(n+"lower",{0,0,-.308});
            a.bend=joint(n+"Elbow",-Y,-1,147,72,85,.012,.15,26,65,22);
            a.spin=joint(n+"ElbowT",s*Z,-95,82,-19,-15,.003,.063,20,14,14);
            cap(.048,{0,0,-.019},{0,0,-.146},.84);
            cap(.037,{0,0,-.149},{0,0,-.247},.49);
            part(n+"palm",{0,0,-.257});
            a.cock=joint(n+"Wrist",X,-67,68,0,0,.0025,.052,23,14,14);
            a.wrist=joint(n+"Hand",Y,-26,40,6,-3,.003,.051,22,11,9);
            cap(.043,{0,0,-.018},{0,0,-.112},.52,"friction='1 .005 .001'");
            endpart();endpart();endpart();endpart();
        }
        endpart();endpart();
        for(int i:{LS,RS}){
            auto &a=l[i];double s=side(i);string n=lr(i);
            part(n+"thigh",{0,s*.097,0});
            a.turn=joint(n+"HipT",s*Z,-40,54,8,4,.053,.71,30,118,16);
            a.out=joint(n+"HipA",s*X,-30,61,8,4,.068,.85,31,196,14);
            a.hip=joint(n+"Hip",Y,-132,36,-39,-12,.084,.87,33,244,20);
            cap(.083,{0,0,-.047},{0,0,-.19},4.6);
            cap(.068,{0,0,-.201},{0,0,-.387},3.12);
            part(n+"shin",{0,0,-.447});
            a.knee=joint(n+"Knee",Y,-.5,148,47,21,.052,.57,38,238,20);
            cap(.063,{0,0,.014},{-.013,0,-.185},2.34);
            cap(.045,{-.009,0,-.202},{0,0,-.386},1.32);
            part(n+"foot",{0,0,-.441});
            a.ankle=joint(n+"Pitch",Y,-34,50,17,-9,.022,.236,36,148,13);
            a.roll=joint(n+"Ankle",s*X,-28,25,1,-4,.018,.217,35,90,12);
            box({.104,.055,.041},{.025,0,-.046},.902,"priority='2' condim='4' friction='1.08 .016 .0007' solref='.008 1'");
            part(n+"toe",{.124,0,-.060});
            a.toe=joint(n+"Toe",Y,-60,12,-6,0,.0045,.085,38,35,9);
            box({.04,.055,.027},{.04,0,0},.307,"priority='2' condim='4' friction='1.05 .013 .0006' solref='.008 1'");
            endpart();endpart();endpart();endpart();
        }
        endpart();xml+="</worldbody><contact>";
        auto skip=[&](string a,string b){xml+="<exclude body1='"+a+"' body2='"+b+"'/>";};
        for(int i:{LS,RS}){
            string n=lr(i);
            skip("thorax",n+"upper");skip("waist",n+"thigh");
            skip(n+"shin",n+"toe");
        }
        skip("hips","thorax");skip("head","thorax");xml+="</contact></mujoco>";
    }
    void bind(mjModel *m){
        auto index=[&](string name){int i=mj_name2id(m,mjOBJ_BODY,name.c_str());if(i<1)throw std::runtime_error("Missing "+name);return i;};
        pelvis=index("hips");lower=index("waist");rib=index("thorax");neck=index("neck");skull=index("head");
        for(int i:{LS,RS}){
            string n=lr(i);auto &a=l[i];
            a.clav=index(n+"blade");a.shoulder=index(n+"upper");a.fore=index(n+"lower");a.palm=index(n+"palm");
            a.thigh=index(n+"thigh");a.calf=index(n+"shin");a.foot=index(n+"foot");a.toes=index(n+"toe");
        }
        for(auto &a:motor){
            int j=mj_name2id(m,mjOBJ_JOINT,a.name.c_str());
            a.dof=m->jnt_dofadr[j];a.qadr=m->jnt_qposadr[j];a.body=m->jnt_bodyid[j];
        }
        if(m->nv>MAXV||m->nbody>MAXB||m->nv!=motor.size()+6)throw std::runtime_error("Bad articulation");
    }
};
}

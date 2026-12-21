#pragma once
#include <mujoco/mujoco.h>
#include <algorithm>
#include <array>
#include <memory>
#include <utility>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <iomanip>

namespace lab {
using std::min, std::max, std::clamp, std::abs, std::array, std::vector, std::string;
constexpr double PI=3.141592653589793, rad=PI/180., g=9.81;
inline double sat(double x){return clamp(x,0.,1.);}
inline double mix(double a,double b,double t){return a+(b-a)*t;}
inline double sq(double a){return a*a;}
inline double smooth(double a,double b,double x){double t=sat((x-a)/(b-a));return t*t*(3-2*t);}
inline double wrap(double x){return atan2(sin(x),cos(x));}
inline double approach(double val,double to,double gain,double dt){return mix(val,to,1-exp(-dt*gain));}
inline double sign(double x){return x<0?-1.:1.;}
struct V {
    double x=0,y=0,z=0;
    constexpr V()=default;
    constexpr V(double a,double b,double c=0):x(a),y(b),z(c){}
    explicit V(const double*p):x(p[0]),y(p[1]),z(p[2]){}
    double* ptr(){return &x;}
    const double* ptr() const {return &x;}
    double &operator[](int i) {return (&x)[i];}
    double operator[](int i) const {return (&x)[i];}
    V operator-()const{return {-x,-y,-z};}
    V operator+(V a)const{return {x+a.x,y+a.y,z+a.z};}
    V operator-(V a)const{return {x-a.x,y-a.y,z-a.z};}
    V operator*(double f)const{return {x*f,y*f,z*f};}
    V operator/(double f)const{return (*this)*(1/f);}
    V& operator+=(V a){return *this=*this+a;}
    V& operator-=(V a){return *this=*this-a;}
    V& operator*=(double a){return *this=*this*a;}
    double len2()const{return x*x+y*y+z*z;}
    double len()const{return sqrt(len2());}
    V flat()const{return {x,y,0};}
    V unit()const{double d=len();return d>1e-10?(*this)*(1./d):V();}
    V cap(double v)const{double d=len2();return d>v*v?(*this)*(v/sqrt(d)):(*this);}
};
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
inline double dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline V mix(V a,V b,double t){return a+(b-a)*t;}
inline V operator*(double a,V b){return b*a;}
inline V fwd(double angle){return V(cos(angle),sin(angle));}
inline V left(double angle){return V(-sin(angle),cos(angle));}
inline V rotZ(V v,double angle){return fwd(angle)*v.x+left(angle)*v.y+Z*v.z;}
struct Frame {
    V x=X,y=Y,z=Z,p;
    Frame()=default;
    Frame(V a,V b,V c,V d):x(a),y(b),z(c),p(d){}
    Frame(const double* r,const double* t):x(r[0],r[3],r[6]),y(r[1],r[4],r[7]),z(r[2],r[5],r[8]),p(t){}
    V dir(V v)const{return x*v.x+y*v.y+z*v.z;}
    V point(V v)const{return dir(v)+p;}
    V localDir(V v)const{return {dot(x,v),dot(y,v),dot(z,v)};}
    V local(V v)const{return localDir(v-p);}
    Frame operator*(const Frame& b)const{return {dir(b.x),dir(b.y),dir(b.z),point(b.p)};}
    static Frame yaw(double a, V pos={}){return {fwd(a),left(a),Z,pos};}
    static Frame pitch(double a,V pos={}){return {{cos(a),0,-sin(a)},Y,{sin(a),0,cos(a)},pos};}
    static Frame roll(double a,V pos={}){return {X,{0,cos(a),sin(a)},{0,-sin(a),cos(a)},pos};}
};
inline V angleError(const Frame &a, const Frame &b) {
    V v=(cross(a.x,b.x)+cross(a.y,b.y)+cross(a.z,b.z))*.5;
    double angle=atan2(v.len(),(dot(a.x,b.x)+dot(a.y,b.y)+dot(a.z,b.z)-1.)*.5);
    return v.unit()*angle;
}
inline string fmt(V v){
    char a[80];snprintf(a,sizeof a,"%.7g %.7g %.7g",v.x,v.y,v.z);return a;
}
inline double hash01(unsigned s){
    s ^= s>>16; s *= 0x7feb352du; s ^= s>>15; s*=0x846ca68bu;s^=s>>16;return s/4294967296.;
}
constexpr double dt=1./480.;
constexpr int MAXV=72;
constexpr int MAXB=40;
constexpr int LS=0, RS=1;
constexpr int side(int j){return 1-2*j;}
constexpr const char* lr(int i){return i==LS?"L":"R";}
inline string sided(int i,const char* part){return string(lr(i))+part;}
enum Mode {Active,Tone,Loose};
enum class Stage {Studio,Wall,Stairs,Curb,Beam,Well};
enum class Act {Guard,Reel,Step,Trip,Flight,Brace,Roll,Rest,Rise,Float};
constexpr const char* acts[]={"Balanced","Absorbing","Recovery step","Stumbling","Airborne","Bracing","Protecting","Settling","Standing up","Suspended"};
enum class Event {Push,Hook,Blast,Sweep,Trip,Upper,Flank,Knee,Test,Fall,Light};
struct Box {
    V mid,r;
    int type;
    V top()const{return mid+Z*r.z;}
};
struct Field {
    vector<Box> boxes;
    Stage stage=Stage::Studio;
    double floor=0;
    double height(V p)const{
        double h=floor;
        for(const auto& b:boxes)if(abs(p.x-b.mid.x)<b.r.x+.001 && abs(p.y-b.mid.y)<b.r.y+.001)h=max(h,b.mid.z+b.r.z);
        return h;
    }
    V normal(V p, double &gap)const{
        gap=p.z-floor;
        V n=Z;
        for(const auto& b:boxes){
            V t=p-b.mid;
            V d=t-V(clamp(t.x,-b.r.x,b.r.x),clamp(t.y,-b.r.y,b.r.y),clamp(t.z,-b.r.z,b.r.z));
            double v=d.len();
            if(v>1.e-6 && v<gap){gap=v;n=d/v;}
        }
        return n;
    }
    explicit Field(Stage s=Stage::Studio):stage(s){
        if(s==Stage::Wall) boxes.push_back({V(1.22,0,1.4),V(.095,2.45,1.4),2});
        if(s==Stage::Stairs){
            const int n=11;
            floor=-.188*n;
            boxes.push_back({V(-3.65,0,floor/2-.05),V(4.,2.75,.05-floor/2),1});
            for(int i=1;i<n;i++){
                double h=-.188*i;
                boxes.push_back({V(.35+.293*(i-.5),0,(h+floor)*.5-.05),V(.1465,2.75,(h-floor)*.5+.05),1});
            }
        }
        if(s==Stage::Curb)boxes.push_back({V(.73,0,.242),V(.127,2.3,.242),3});
        if(s==Stage::Beam){
            floor=-1.70;
            boxes.push_back({V(-.22,0,-.86),V(1.18,.48,.86),1});
        }
    }
};
}

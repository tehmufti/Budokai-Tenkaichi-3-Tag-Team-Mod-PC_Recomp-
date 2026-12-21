#pragma once
#include "body.hpp"
namespace lab {
// Weighted acceleration-space control. The six unactuated equations are
// enforced by a Schur complement. Only the joint torques are ever sent to
// the body. The solver cannot throw the character or create ground forces.
struct Solve {
    int n=0;
    double H[MAXV*MAXV], r[MAXV], y[MAXV], bias[MAXV];
    double M[MAXV*MAXV], F[MAXV], B[6*MAXV];
    mjModel* m;
    mjData* d;
    void start(mjModel* model, mjData* data){
        m=model;d=data;n=(int)m->nv;
        mj_fullM(m,M,d->qM);
        std::fill(H,H+n*n,0.);
        std::fill(r,r+n,0.);
        std::fill(F,F+n,0.);
        for(int i=0;i<n;++i)bias[i]=d->qfrc_bias[i]-d->qfrc_passive[i];
    }
    void task(const double* a,double v,double w){
        const double k=w*w;
        for(int i=0;i<n;++i) if(a[i]){
            double f=a[i]*k;
            r[i]+=f*v;
            double* q=H+i*n;
            for(int j=0;j<=i;++j) q[j]+=f*a[j];
        }
    }
    void joint(int i,double v,double w){H[i*n+i]+=w*w;r[i]+=v*w*w;}
    // Linear and angular tasks in world coordinates, with Jdot v bias.
    void goal(int b,V p,V a,V wa,V weights,V aw){
        double j[3*MAXV],k[3*MAXV],dj[3*MAXV],dk[3*MAXV];
        mj_jac(m,d,j,k,p.ptr(),b);
        mj_jacDot(m,d,dj,dk,p.ptr(),b);
        for(int i=0;i<3;++i){
            if(weights[i])task(j+i*n,a[i]-mju_dot(dj+i*n,d->qvel,n),weights[i]);
            if(aw[i])task(k+i*n,wa[i]-mju_dot(dk+i*n,d->qvel,n),aw[i]);
        }
    }
    void support(int b,V p,V f,V torque={}){
        mj_applyFT(m,d,f.ptr(),torque.ptr(),p.ptr(),b,F);
    }
    void finish(double* tau){
        // Solve H a = r, then project accelerations onto M_root a = f - bias.
        double D[36],u[6],lambda[6];
        mju_cholFactor(H,n,1e-8);
        mju_cholSolve(y,H,r,n);
        for(int i=0;i<6;i++){
            mju_cholSolve(B+n*i,H,M+n*i,n);
            u[i]=F[i]-bias[i]-mju_dot(M+n*i,y,n);
            for(int j=0;j<=i;j++)D[i*6+j]=mju_dot(M+n*i,B+n*j,n);
        }
        mju_cholFactor(D,6,1e-8);
        mju_cholSolve(lambda,D,u,6);
        for(int i=0;i<6;i++)for(int j=0;j<n;j++)y[j]+=B[n*i+j]*lambda[i];
        mju_mulMatVec(tau,M,y,n,n);
        for(int j=0;j<n;j++)tau[j]=tau[j]+bias[j]-F[j];
    }
};
}

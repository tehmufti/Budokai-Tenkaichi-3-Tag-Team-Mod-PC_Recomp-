#pragma once
namespace lab {
struct Roll {
    static constexpr int fields=24;
    static constexpr int kMax=6;
    double x[kMax][fields]={};
    int rows=0;
    inline static constexpr double noise[fields]={.06,9,11,13,19,13,22,22,21,24,19,21,20,20,20,20,14,18,19,18,15,17,8,8};
};
inline thread_local Roll bridge;
}

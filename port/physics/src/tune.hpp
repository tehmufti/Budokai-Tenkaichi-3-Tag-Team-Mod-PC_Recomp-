#pragma once
#include <array>
namespace lab{
struct Keys {
    static constexpr int fields=14;
    static constexpr int kMax=12;
    double x[kMax][fields]={};
    int rows=0;
    inline static constexpr double noise[fields]={.065,8.,8.,14.,24.,17.,24.,20.,8.,9.,20.,20.,13.,11.};
};
inline thread_local Keys config;
}

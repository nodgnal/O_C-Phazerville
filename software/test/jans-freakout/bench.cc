#include <cstdio>
#include <chrono>
#include "JF_Engine.h"
using namespace jf;
int main(){ Engine e; e.Init();
 // worst case: all lanes SINE with den 3 (generic 64-bit modulo path)
 for(int l=0;l<kLanes;++l){ e.lane[l].shape=SHAPE_SINE; e.SetRatio(l, FindRatio(1,3)); }
 auto t0=std::chrono::steady_clock::now(); volatile int32_t sink=0; const int N=2000000;
 for(int i=0;i<N;++i){ e.Tick(); sink+=e.out[0]; }
 auto t1=std::chrono::steady_clock::now();
 double ns=std::chrono::duration<double,std::nano>(t1-t0).count()/N;
 printf("%.0f ns per tick on this PC (budget on module: 60000 ns)\n",ns); }

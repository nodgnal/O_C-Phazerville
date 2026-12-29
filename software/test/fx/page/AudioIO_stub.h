#pragma once
#include <cstdio>
#include <cstdint>
#include <cstdarg>
#define FLASHMEM
inline uint32_t millis(){return 0;}
struct G { void setPrintPos(int,int){} void print(const char*){} void printf(const char*,...){} void invertRect(int,int,int,int){} void drawFrame(int,int,int,int){} void drawRect(int,int,int,int){} };
inline G graphics;
namespace fx { struct AudioFx; }
namespace OC { namespace AudioIO { fx::AudioFx *Fx(); inline void SelectFx(bool){} inline void OutputStream(){} } }

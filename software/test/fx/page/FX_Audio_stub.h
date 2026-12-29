#pragma once
#include "FX_DSP.h"
namespace fx { struct AudioFx { Core core; Params params; bool mem = true; bool has_memory() const { return mem; } void SetParams(const Params &p){params=p;} void SetLive(bool,bool,float){} }; }

#pragma once
#include "FX_DSP.h"
namespace fx { struct AudioFx { Core core; Params params; bool mem = true; bool has_memory() const { return mem; } bool has_reverb() const { return core.has_reverb(); } void SetParams(const Params &p){params=p;} void SetLive(bool,bool,float){} }; }

#include "src/fx/FX_Page.h"
#include <vector>
#include <string>
static fx::AudioFx g_fx; fx::AudioFx *OC::AudioIO::Fx(){ return &g_fx; }
static int bad=0; static void C(bool ok,const char*w,const char*got=""){ printf("%-4s %s %s\n",ok?"ok":"FAIL",w,got); if(!ok)++bad; }
int main(){
  std::vector<int16_t> rep((int)(48000*2.0f)*2); g_fx.core.Init(48000); g_fx.core.SetBuffers(nullptr,0,rep.data(),rep.size()/2);
  fx::Page p; char t[16];
  p.Tick(false,false,0.5f);
  p.MorphSwitch(); // Glitch
  for(int i=0;i<8;++i) p.MorphTurn(1);
  p.MorphValue(t,sizeof t); C(!strcmp(t,"R1BAR 100%"),"R1 bar with PSRAM at 120",t);
  p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"R1/2 88%"),"R1/2",t);
  p.Tick(false,false,0.6f); p.MorphTurn(1); p.MorphValue(t,sizeof t); C(!strcmp(t,"R1/2 100%"),"a bar at 100 BPM plays as 1/2",t);
  std::vector<int16_t> small((int)(48000*0.52f)*2); g_fx.core.SetBuffers(nullptr,0,small.data(),small.size()/2);
  p.Tick(false,false,0.5f); p.MorphValue(t,sizeof t); C(!strcmp(t,"R1/4 100%"),"no PSRAM: a bar plays as 1/4",t);
  p.Tick(false,false,0.55f); for(int i=0;i<2;++i) p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"R1/8 75%"),"no PSRAM, 109 BPM: R1/4 plays as 1/8",t);
  g_fx.core.SetBuffers(nullptr,0,rep.data(),rep.size()/2); p.Tick(false,false,0.5f);
  for(int i=0;i<2;++i) p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"1/32 50%"),"forward 1/32",t);
  C(g_fx.params.stutter==0.125f,"sound follows");
  p.MorphSwitch(); C(!strcmp(p.MorphName(),"Chop FX"),"third set: Chop FX");
  p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"PONG ON"),"PONG on STUTTER",t);
  C(g_fx.params.chop_pong==1 && g_fx.params.stutter==0.125f,"stacked");
  p.MorphSwitch(); p.MorphSwitch(); p.MorphDrop(); // to Glitch? check
  C(g_fx.params.stutter==0.f && g_fx.params.chop_pong==0,"Y drops all three");
  p.MorphDrop(); C(g_fx.params.chop_pong==1 && g_fx.params.stutter==0.125f,"Y again brings all three back");
  while(p.morph_set()!=fx::Page::SET_GLITCH) p.MorphSwitch(); for(int i=0;i<4;++i) p.MorphTurn(-1);
  C(g_fx.params.stutter==0.f,"Glitch to clean");
  while(p.morph_set()!=fx::Page::SET_CHOP) p.MorphSwitch();
  for(int z=1;z<=4;++z){ if(z>1) p.MorphTurn(-1); p.MorphValue(t,sizeof t); static const char*w[5]={"","PONG 1/4","PONG 1/8","PONG 1/16","PONG 1/32"}; C(!strcmp(t,w[z]),"PONG alone",t); }
  for(int i=0;i<5;++i) p.MorphTurn(1); p.MorphValue(t,sizeof t); C(!strcmp(t,"JUMP 25%"),"JUMP",t);
  C(p.morph_other(0)==0 && p.morph_other(1)==0,"other sets clean");
  p.MorphRandom(5); C(p.random_on() && g_fx.params.chop_seed!=1,"random: new dice"); p.MorphPlain(); C(!p.random_on() && g_fx.params.chop_seed==1,"plain");
  p.MorphLock(); p.MorphTurn(1); p.MorphValue(t,sizeof t); C(!strcmp(t,"JUMP 25%"),"locked",t);
  C(!strcmp(p.Title(),"CHOP"),"title CHOP");
  puts(bad?"FAILED":"ALL PASSED"); return bad; }

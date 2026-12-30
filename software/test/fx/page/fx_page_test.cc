#include "src/fx/FX_Page.h"
#include <vector>
#include <string>
static fx::AudioFx g_fx; fx::AudioFx *OC::AudioIO::Fx(){ return &g_fx; }
static int bad=0; static void C(bool ok,const char*w,const char*got=""){ printf("%-4s %s %s\n",ok?"ok":"FAIL",w,got); if(!ok)++bad; }
static void To(fx::Page &p, int set) { while (p.morph_set() != set) p.MorphSwitch(); }
int main(){
  std::vector<int16_t> rep((int)(48000*2.0f)*2); g_fx.core.Init(48000); g_fx.core.SetBuffers(nullptr,0,rep.data(),rep.size()/2);
  fx::Page p; char t[16];
  p.Tick(false,false,0.5f);
  // ---- Glitch names (unchanged from v8.2)
  To(p, fx::Page::SET_GLITCH);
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
  // ---- v8.3 Chop: PONG over STUTTER turns every 1..16, PONG alone 1BAR..1/16, JUMP bands
  p.MorphSwitch(); C(!strcmp(p.MorphName(),"Chop FX"),"third set: Chop FX");
  { static const char *w[6] = { "", "PONG /1", "PONG /2", "PONG /4", "PONG /8", "PONG /16" };
    for (int z = 1; z <= 5; ++z) { p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,w[z]),"PONG over STUTTER",t); } }
  C(g_fx.params.chop_pong==5 && g_fx.params.stutter==0.125f,"stacked");
  // ---- v8.3 Y: short = the set showing, hold = all three
  p.MorphClear(false); C(g_fx.params.chop_pong==0 && g_fx.params.stutter==0.125f,"short Y: only Chop to clean");
  p.MorphClear(false); C(g_fx.params.chop_pong==5,"short Y again: Chop back");
  To(p, fx::Page::SET_MORPH); p.MorphTurn(-1);
  p.MorphClear(true); C(g_fx.params.stutter==0.f && g_fx.params.chop_pong==0 && g_fx.params.dark==0 && p.morph()==0,"hold Y: all three clean");
  p.MorphClear(true); C(g_fx.params.chop_pong==5 && g_fx.params.stutter==0.125f && g_fx.params.dark>0,"hold Y again: all three back");
  To(p, fx::Page::SET_CHOP); p.MorphClear(false); To(p, fx::Page::SET_MORPH);
  p.MorphClear(true); C(g_fx.params.dark==0 && g_fx.params.stutter==0.f && g_fx.params.chop_pong==0,"hold Y: the other two clean too");
  p.MorphClear(true);
  C(g_fx.params.dark>0 && g_fx.params.stutter==0.125f && g_fx.params.chop_pong==5,"hold Y again brings every set back, one cleared by a short Y too");
  To(p, fx::Page::SET_CHOP); p.MorphTurn(1); C(g_fx.params.chop_pong==4,"a turn works from where it is");
  p.MorphClear(false); p.MorphTurn(-1); p.MorphClear(false); p.MorphClear(false); C(g_fx.params.chop_pong==1,"a turn after a short Y forgets what Y would bring back");
  To(p, fx::Page::SET_MORPH); while(p.morph()!=0) p.MorphTurn(1);
  To(p, fx::Page::SET_GLITCH); for(int i=0;i<4;++i) p.MorphTurn(-1);
  C(g_fx.params.stutter==0.f,"Glitch to clean");
  To(p, fx::Page::SET_CHOP);
  while (p.morph() < 0) p.MorphTurn(1);
  { static const char *w[6] = { "", "PONG 1BAR", "PONG 1/2", "PONG 1/4", "PONG 1/8", "PONG 1/16" };
    for (int z = 1; z <= 5; ++z) { p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,w[z]),"PONG alone",t); } }
  for(int i=0;i<5;++i) p.MorphTurn(1);
  { static const char *w[7] = { "", "JUMP 32-16", "JUMP 16-8", "JUMP 8-4", "JUMP 4-2", "JUMP 2-1", "JUMP ANY" };
    for (int z = 1; z <= 6; ++z) { p.MorphTurn(1); p.MorphValue(t,sizeof t); C(!strcmp(t,w[z]),"JUMP band",t); } }
  C(g_fx.params.chop_jump==6,"JUMP ANY plays step 6");
  C(p.morph_other(0)==0 && p.morph_other(1)==0,"other sets clean");
  p.MorphRandom(5); C(p.random_on() && g_fx.params.chop_seed!=1,"random: new dice"); p.MorphPlain(); C(!p.random_on() && g_fx.params.chop_seed==1,"plain");
  p.MorphLock(); p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"JUMP ANY"),"locked",t);
  C(!strcmp(p.Title(),"CHOP"),"title CHOP");
  p.MorphLock();
  // ---- v8.3 CV on the sets: Morph at once, Glitch and Chop on the beat, nearest step
  { float u[3] = { 0.2f, 0.f, 0.f };
    To(p, fx::Page::SET_MORPH);
    p.CvUpdate(u, 1, false); C(p.morph()==40 && p.cv_moves(),"CV +0.2 on Morph: 0 -> +40 at once");
    C(g_fx.params.filter > 0,"... and plays LIFT");
    p.MorphValue(t,sizeof t); C(!strcmp(t,"LIFT 40%"),"Morph value shows what plays",t);
    C(p.set_knob(0)==0 && p.set_pos(0)==40,"knob 0, plays 40");
    u[0] = 0.2f + 0.002f; p.CvUpdate(u, 1, false); C(p.morph()==40,"no flicker on a small wobble");
    u[1] = 0.14f; p.CvUpdate(u, 3, false); C(p.morph_other(0)==0,"Glitch waits for the beat");
    p.CvUpdate(u, 3, true); C(p.morph_other(0)==25,"on the beat: +28 -> the nearest STUTTER step, 25");
    u[2] = -0.16f; p.CvUpdate(u, 7, true);
    C(p.set_knob(2)==100 && p.set_pos(2)==67,"Chop: knob JUMP ANY (100) - 32 = 68 -> the nearest JUMP step, 67");
    To(p, fx::Page::SET_CHOP); p.MorphValue(t,sizeof t); C(!strcmp(t,"JUMP 4-2") && p.cv_moves(),"Chop value shows what plays",t);
    C(g_fx.params.chop_jump==4 && g_fx.params.stutter==0.5f,"and it plays: JUMP step 4 over STUTTER 1/8");
    p.CvUpdate(u, 0, false); C(p.set_pos(0)==0 && p.set_pos(1)==25,"CV off: Morph back at once, Glitch on the beat");
    p.CvUpdate(u, 0, true); C(p.set_pos(1)==0 && p.set_pos(2)==p.set_knob(2) && !p.cv_moves(),"... back on the beat"); }
  // ---- v8.3 Clean kick on the FX page (the last row)
  for (int i = 0; i < 20; ++i) p.TurnLeft(1);
  p.PressLeft(); p.TurnRight(1); C(g_fx.params.clean_kick,"Clean kick ON");
  p.HoldLeft(); C(!g_fx.params.clean_kick,"hold left: back to OFF");
  puts(bad?"FAILED":"ALL PASSED"); return bad; }

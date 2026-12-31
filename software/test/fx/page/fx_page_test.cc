#define private public
#include "src/fx/FX_Page.h"
#undef private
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
  C(p.morph_other(0)==0 && p.morph_other(1)==0 && p.morph_other(2)==0,"other sets clean");
  p.MorphRandom(5); C(p.random_on() && g_fx.params.chop_seed!=1,"random: new dice"); p.MorphPlain(); C(!p.random_on() && g_fx.params.chop_seed==1,"plain");
  p.MorphLock(); p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"JUMP ANY"),"locked",t);
  C(!strcmp(p.Title(),"CHOP"),"title CHOP");
  p.MorphLock();
  // ---- v8.3 CV on the sets: Morph at once, Glitch and Chop on the beat, nearest step
  { float u[4] = { 0.2f, 0.f, 0.f, 0.f };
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
  // ---- v8.4 Space FX: the fourth set, PLATE and GATED
  { To(p, fx::Page::SET_CHOP); p.MorphSwitch(); C(!strcmp(p.MorphName(),"Space FX") && p.morph_set()==fx::Page::SET_SPACE,"fourth set: Space FX");
    p.MorphSwitch(); C(p.morph_set()==fx::Page::SET_MORPH,"then Morph FX again");
    To(p, fx::Page::SET_SPACE);
    p.MorphValue(t,sizeof t); C(!strcmp(t,"CLEAN"),"Space starts clean",t);
    p.MorphTurn(1); p.MorphValue(t,sizeof t); C(!strcmp(t,"NO MEM"),"no reverb memory: NO MEM",t);
    std::vector<int16_t> rv(fx::Plate::BufferSamples(48000)); g_fx.core.SetReverb(rv.data(),(int)rv.size());
    static const char *g[6] = { "", "GATE 1/16", "GATE 1/8", "GATE 1/4", "GATE 1/2", "GATE 1BAR" };
    p.MorphValue(t,sizeof t); C(!strcmp(t,g[1]),"GATED first click: 1/16",t);
    for (int z = 2; z <= 5; ++z) { p.MorphTurn(1); p.MorphValue(t,sizeof t); C(!strcmp(t,g[z]),"GATED clicks",t); }
    C(g_fx.params.rv_gate==5 && g_fx.params.rv_mix==50 && g_fx.params.rv_decay==85,"GATED 1BAR: gate 1 bar, mix 50, decay 85");
    p.MorphTurn(1); C(p.morph()==100,"held at the end");
    for (int i = 0; i < 5; ++i) p.MorphTurn(-1);
    C(p.morph()==0 && g_fx.params.rv_mix==0 && g_fx.params.rv_gate==0,"back to CLEAN: no reverb (the FX page's mix 0)");
    p.MorphTurn(-1); p.MorphValue(t,sizeof t); C(!strcmp(t,"PLATE 5%"),"PLATE 5%",t);
    C(g_fx.params.rv_decay < 25 && g_fx.params.rv_mix > 0 && g_fx.params.rv_mix < 15,"a short splash");
    while (p.morph() > -100) p.MorphTurn(-1);
    p.MorphValue(t,sizeof t); C(!strcmp(t,"PLATE 100%"),"PLATE 100%",t);
    C(g_fx.params.rv_decay==92 && g_fx.params.rv_mix==55 && g_fx.params.rv_gate==0,"PLATE 100%: the long tail");
    C(!strcmp(p.Title(),"CHOP"),"title: Chop (still on) comes first");
    To(p, fx::Page::SET_CHOP); p.MorphClear(false); To(p, fx::Page::SET_SPACE);
    C(!strcmp(p.Title(),"SPACE"),"title SPACE");
    p.MorphRandom(9); C(p.random_on() && (g_fx.params.rv_size!=60 || g_fx.params.rv_tone!=50),"random: a new room");
    p.MorphPlain(); C(!p.random_on() && g_fx.params.rv_size==60 && g_fx.params.rv_tone==50,"plain: the FX page's room");
    p.MorphClear(false); C(g_fx.params.rv_mix==0,"short Y: Space clean"); p.MorphClear(false); C(g_fx.params.rv_mix==55,"and back");
    float u[4] = { 0.f, 0.f, 0.f, 0.37f };
    p.CvUpdate(u, 8, false); C(p.set_pos(3)==-100,"Space on CV waits for the beat");
    p.CvUpdate(u, 8, true); C(p.set_pos(3)==-26 && p.cv_moves(),"... PLATE takes every position: -100 + 74 = -26");
    u[3] = 0.82f; p.CvUpdate(u, 8, true); C(p.set_pos(3)==60,"GATED snaps to the nearest click: +64 -> 60 (1/4)");
    C(g_fx.params.rv_gate==3,"and plays GATE 1/4");
    p.CvUpdate(u, 0, true); C(p.set_pos(3)==-100 && !p.cv_moves(),"CV off: back to the knob");
    while (p.morph() < 0) p.MorphTurn(1); }
  // ---- v8.4 the reverb rows on the FX page
  { while (p.morph_set() != fx::Page::SET_MORPH) p.MorphSwitch();
    for (int i = 0; i < 20; ++i) p.TurnLeft(-1);
    for (int i = 0; i < fx::Page::ITEM_RV_MIX; ++i) p.TurnLeft(1);
    p.PressLeft(); p.TurnRight(30); C(g_fx.params.rv_mix==30,"Rev mix 30");
    p.TurnLeft(1); p.PressLeft(); p.TurnRight(-100); C(g_fx.params.rv_size==0,"Rev size held at 0");
    p.TurnLeft(1); p.PressLeft(); p.TurnRight(100); C(g_fx.params.rv_decay==100,"Rev decay held at 100");
    p.TurnLeft(1); p.PressLeft(); p.TurnRight(-20); C(g_fx.params.rv_tone==30,"Rev tone 30");
    p.TurnLeft(1); p.PressLeft(); for (int i = 0; i < 5; ++i) p.TurnRight(1); C(g_fx.params.rv_pre==3,"Pre-delay up to 1/16");
    p.TurnLeft(1); p.PressLeft(); for (int i = 0; i < 9; ++i) p.TurnRight(1); C(g_fx.params.rv_gate==5,"Rev gate up to 1 bar");
    p.HoldLeft(); C(g_fx.params.rv_gate==0,"hold left: Rev gate back to OFF");
    for (int i = fx::Page::ITEM_RV_MIX; i <= fx::Page::ITEM_RV_GATE; ++i) { while (p.cursor_ != i) p.TurnLeft(i > p.cursor_ ? 1 : -1); p.HoldLeft(); }
    const fx::Params d; C(g_fx.params.rv_mix==d.rv_mix && g_fx.params.rv_size==d.rv_size && g_fx.params.rv_decay==d.rv_decay && g_fx.params.rv_tone==d.rv_tone && g_fx.params.rv_pre==0,"every reverb row back to its default"); }
  // ---- v8.3 Clean kick on the FX page (the last row)
  for (int i = 0; i < 20; ++i) p.TurnLeft(1);
  p.PressLeft(); p.TurnRight(1); C(g_fx.params.clean_kick,"Clean kick ON");
  p.HoldLeft(); C(!g_fx.params.clean_kick,"hold left: back to OFF");
  puts(bad?"FAILED":"ALL PASSED"); return bad; }

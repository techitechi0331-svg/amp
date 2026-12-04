#include "ChipControl.hpp"
#include <cstdlib>
#include <iostream>
void check(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 using namespace ise::chip;
 NesEnvelope n;n.trigger(1,false,false);n.tick();check(n.volume()==15,"NES divider");n.tick();check(n.volume()==14,"NES decay");
 n.trigger(0,false,true);for(int i=0;i<16;++i)n.tick();check(n.volume()==15,"NES loop");
 GbEnvelope g;g.trigger(3,2,false);g.tick();check(g.level==3,"GB divider");g.tick();check(g.level==2,"GB decay");
 g.trigger(14,1,true);g.tick();g.tick();check(g.level==15,"GB saturation");
 g.trigger(7,0,false);for(int i=0;i<99;++i)g.tick();check(g.level==7,"GB disabled envelope");
 Sweep sw;sw.trigger(0,1,true,true);check(sw.target(100,true)==49&&sw.target(100,false)==50,"NES negate asymmetry");
 for(double sr:{44100.,48000.,96000.,192000.}){
  NesInstrument a;a.prepare(sr);n.trigger(0,false,false);a.triggerPulse(0,100,2,n,{0,false});
  for(int i=0;i<static_cast<int>(sr*.051);++i)a.next();
  check(a.pulseVolume(0)>=2&&a.pulseVolume(0)<=4,"NES frame decay rate");
  a.prepare(sr);n.trigger(15,true,false);a.triggerPulse(0,100,2,n,{2,true});
  for(int i=0;i<static_cast<int>(sr*.025);++i)a.next();check(!a.pulseLive(0),"NES length");
  a.prepare(sr);sw.trigger(0,1,true,true);a.triggerPulse(0,100,2,n,{0,false},sw);
  for(int i=0;i<static_cast<int>(sr*.009);++i)a.next();check(a.pulsePeriod(0)==49,"NES sweep");
  a.triggerTriangle(100,2,false,{0,false});for(int i=0;i<static_cast<int>(sr*.020);++i)a.next();check(a.triangleLinear()==0,"NES linear counter");
  GbInstrument b;b.prepare(sr);g.trigger(12,1,false);b.triggerPulse(0,1000,2,g,{0,false});
  for(int i=0;i<static_cast<int>(sr*.051);++i)b.next();check(b.pulseVolume(0)==9,"GB envelope timing");
  b.prepare(sr);b.triggerPulse(0,1000,2,g,{2,true});
  for(int i=0;i<static_cast<int>(sr*.007);++i)b.next();check(!b.pulseLive(0),"GB length");
  b.prepare(sr);sw.trigger(1,1,false,true);b.triggerPulse(0,1000,2,g,{0,false},sw);
  for(int i=0;i<static_cast<int>(sr*.006);++i)b.next();
  check(b.pulseRegister(0)==1500&&!b.pulseLive(0),"GB sweep second overflow check");
 }
 std::cout<<"Chip control tests passed\n";
}

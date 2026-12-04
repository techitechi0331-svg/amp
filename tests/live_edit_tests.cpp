#include "Instrument.hpp"
#include <cstdlib>
#include <iostream>
using namespace ise;
using namespace ise::chip;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 for(double sr:{44100.,48000.,96000.,192000.}){
  Instrument a,b; a.prepare(sr,InstrumentMode::modern);b.prepare(sr,InstrumentMode::modern);
  auto p=modernPatch(0);p.wave=ModernWave::sine;p.basic.envelope={.001,.01,1,.05};p.basic.voiceGain=.025;
  a.setModernPatch(p);b.setModernPatch(p);
  std::array<float,512> l{},r{},x{},y{};
  const std::array on{MidiEvent{0,EventType::noteOn,0,81,127}};
  check(a.render(l,r,on)&&b.render(x,y,on),"start");
  for(int i=0;i<12;++i){a.render(l,r);b.render(x,y);}
  check(l==x,"baseline");
  p.basic.filterMode=FilterMode::lowpass;p.basic.cutoff=100;p.basic.resonanceQ=.707;
  a.updateModernLive(p.basic);b.updateModernLive(p.basic);
  for(int i=0;i<16;++i){
   a.render(l,r);
   b.updateModernLive(p.basic);b.render(std::span<float>(x).first(127),std::span<float>(y).first(127));
   b.updateModernLive(p.basic);b.render(std::span<float>(x).subspan(127),std::span<float>(y).subspan(127));
   check(l==x,"repeated target does not reset ramps");
  }
  double filtered=0;for(auto v:l)filtered+=v*v;check(filtered<.00005,"held voice filter attenuates");
  p.basic.filterMode=FilterMode::bypass;a.updateModernLive(p.basic);
  for(int i=0;i<16;++i)a.render(l,r);
  double dry=0;for(auto v:l)dry+=v*v;check(dry>filtered*100,"held voice bypass restores");
  float prev=l.back();
  for(int j=0;j<100;++j){
   p.basic.filterMode=static_cast<FilterMode>(j%5);p.basic.cutoff=j%2?19000:30;p.basic.resonanceQ=j%2?10:.5;
   p.basic.vibratoCents=j%2?200:0;p.basic.vibratoHz=j%2?30:0;
   a.updateModernLive(p.basic);a.render(l,r);
   for(float v:l){check(std::isfinite(v)&&std::abs(v)<1,"finite modulation");check(std::abs(v-prev)<.25,"bounded sample jump for sine stress case");prev=v;}
  }
  check(a.activeModernVoices()==1,"modulation preserves note");
 }
 std::cout<<"Live edit tests passed\n";
}

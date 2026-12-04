#include "Instrument.hpp"
#include <cstdlib>
#include <iostream>
using namespace ise;
using namespace ise::chip;
int main(){
 constexpr double sr=48000;
 std::array<float,4096> l{},r{};
 bool ok=true;double worstModern=0,worstChip=0;unsigned cases=0;
 for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg}){
  const bool modern=mode==InstrumentMode::modern;
  const auto n=modern?modernPresets.size():factoryChipPresets.size();
  Instrument ins;
  for(unsigned p=0;p<n;++p)for(int note:{36,60,84}){
   ins.prepare(sr,mode,{},mode==InstrumentMode::dmg?OutputProfile::dmgApprox:modern?OutputProfile::clean:OutputProfile::nesFrontLoader);
   ins.selectPreset(p);
   std::array<MidiEvent,32> events{};
   const unsigned voices=modern?32:4;
   for(unsigned i=0;i<voices;++i)events[i]={0,EventType::noteOn,modern?0:i==3?9:static_cast<int>(i),i==3&&!modern?38:note,127};
   if(!ins.render(l,r,std::span<const MidiEvent>(events).first(voices)))return 2;
   double peak=0;bool finite=true;
   for(unsigned i=0;i<l.size();++i)for(float x:{l[i],r[i]}){finite&=std::isfinite(x);peak=std::max(peak,std::abs(double(x)));}
   auto& worst=modern?worstModern:worstChip;worst=std::max(worst,peak);
   if(!finite||peak>=1){ok=false;std::cerr<<"headroom failure mode="<<int(mode)<<" preset="<<p<<" note="<<note<<" peak="<<peak<<"\n";}
   ++cases;
  }
 }
 std::cout<<"headroom cases="<<cases<<" modern max="<<20*std::log10(worstModern)<<" dBFS chip max="<<20*std::log10(worstChip)<<" dBFS\n";
 return ok?0:1;
}

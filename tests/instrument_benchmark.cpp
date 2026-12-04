#include "Instrument.hpp"
#include <chrono>
#include <iostream>
int main(){
 using namespace ise;using namespace ise::chip;
 constexpr int blocks=200;constexpr double sr=48000;constexpr int size=256;
 for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg}){
  Instrument s;s.prepare(sr,mode);
  std::array<float,size> l{},r{};std::array<MidiEvent,32> notes{};
  for(int i=0;i<32;++i)notes[i]={0,EventType::noteOn,mode==InstrumentMode::modern?0:i%4,48+i,100};
  if(mode==InstrumentMode::modern)s.selectPreset(15);
  s.render(l,r,std::span<const MidiEvent>(notes).first(mode==InstrumentMode::modern?32:4));
  const auto start=std::chrono::steady_clock::now();double sum=0;
  for(int i=0;i<blocks;++i){s.render(l,r);sum+=l[i%size]+r[i%size];}
  const auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::cout<<"mode="<<static_cast<int>(mode)<<" wall_ms="<<sec*1000<<" realtime_percent="<<100*sec/(blocks*size/sr)<<" checksum="<<sum<<'\n';
 }
}

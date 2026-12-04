#include "Preview.hpp"
#include <memory>
#include <chrono>
#include <iostream>
int main(){
 using namespace ise;using namespace ise::chip;
 std::cout<<"instrument_bytes="<<sizeof(Instrument)<<" preview_bytes="<<sizeof(Preview)<<" combined_engine_bytes="<<4*sizeof(Instrument)+sizeof(Preview)<<'\n';
 constexpr int blocks=200;constexpr double sr=48000;constexpr int size=256;
 for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg}){
  Instrument s;s.prepare(sr,mode);
  auto preview=std::make_unique<Preview>();preview->prepare(sr);
  std::array<float,size> l{},r{};std::array<MidiEvent,32> notes{};
  for(int i=0;i<32;++i)notes[i]={0,EventType::noteOn,mode==InstrumentMode::modern?0:i%4,48+i,100};
  if(mode==InstrumentMode::modern)s.selectPreset(15);
  s.render(l,r,std::span<const MidiEvent>(notes).first(mode==InstrumentMode::modern?32:4));
  for(unsigned scenario=0;scenario<3;++scenario){
   const bool edit=scenario==2;
   auto patch=modernPatch(15);if(edit){patch.basic.filterMode=FilterMode::lowpass;patch.basic.cutoff=4000;}
   s.prepare(sr,mode);s.setModernPatch(patch);s.render(l,r,std::span<const MidiEvent>(notes).first(mode==InstrumentMode::modern?32:4));
   preview->configure(static_cast<unsigned>(mode),0,patch,edit,1,true);
   double sum=0,maxBlock=0;
   const auto start=std::chrono::steady_clock::now();
   for(int i=0;i<blocks;++i){
    const auto blockStart=std::chrono::steady_clock::now();
    if(edit&&mode==InstrumentMode::modern){patch.basic.cutoff=400+(i%20)*500;s.updateModernLive(patch.basic);preview->configure(0,0,patch,true,1);}
    s.render(l,r);preview->mix(l,r,scenario?0x1fffu:0u);
    sum+=l[i%size]+r[i%size];maxBlock=std::max(maxBlock,std::chrono::duration<double>(std::chrono::steady_clock::now()-blockStart).count());
   }
   const auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
   std::cout<<"mode="<<static_cast<int>(mode)<<" scenario="<<scenario<<" wall_ms="<<sec*1000<<" realtime_percent="<<100*sec/(blocks*size/sr)<<" max_block_percent="<<100*maxBlock/(size/sr)<<" checksum="<<sum<<'\n';
  }
 }
}

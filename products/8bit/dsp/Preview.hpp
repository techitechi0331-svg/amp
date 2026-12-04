#pragma once
#include "Instrument.hpp"
namespace ise::chip {
// A separate audio-only instrument bank. GUI notes never reach the host MIDI
// allocator, channel state, chip lanes, or arpeggiator.
class Preview {
 std::array<Instrument,4> engines_{};
 std::array<float,256> l_{},r_{};
 unsigned mask_=0,tail_=0,tailLength_=96000,mode_=0,chipPreset_=0;
 bool ready_=false;
 int chipNote_=-1;
 static constexpr unsigned keyMask=0x1fff;
 void clear() noexcept {
  engines_[mode_].resetPlayback();mask_=tail_=0;chipNote_=-1;
 }
public:
 void prepare(double sr) noexcept {
  sr=rate(sr);tailLength_=static_cast<unsigned>(sr*2.1);
  for(unsigned i=0;i<4;++i)engines_[i].prepare(sr,static_cast<InstrumentMode>(i),{},i==3?OutputProfile::dmgApprox:i?OutputProfile::nesFrontLoader:OutputProfile::clean);
  for(auto& e:engines_){e.setGain(.25);e.resetPlayback();}
  mode_=0;chipPreset_=0;ready_=true;clear();
 }
 void configure(unsigned mode,unsigned chipPreset,const ModernPatch& patch,bool edit,double gain,bool reset=false) noexcept {
  if(!ready_)return;
  mode=std::min(mode,3u);chipPreset=std::min(chipPreset,7u);
  if(reset||mode!=mode_||(mode!=0&&chipPreset!=chipPreset_)){
   mode_=mode;engines_[mode_].setGain(.25*std::clamp(finiteOr(gain,1),0.,1.5));clear();chipPreset_=chipPreset;
   if(mode_)engines_[mode_].selectPreset(chipPreset_);
  }
  auto& e=engines_[mode_];e.setGain(.25*std::clamp(finiteOr(gain,1),0.,1.5));
  if(!mode_){e.setModernPatch(patch);if(edit)e.updateModernLive(patch.basic);}
 }
 // Add to disjoint host stereo spans. No MIDI sharing or allocations in render.
 void mix(std::span<float> left,std::span<float> right,unsigned wanted) noexcept {
  if(!ready_||left.empty()||left.size()!=right.size()||left.data()==right.data())return;
  wanted&=keyMask;
  if(!wanted&&!mask_&&!tail_)return;
  std::array<MidiEvent,26> ev{};unsigned used=0;
  if(!mode_){
   for(unsigned k=0;k<13;++k)if((mask_&(1u<<k))&&!(wanted&(1u<<k)))ev[used++]={0,EventType::noteOff,0,60+static_cast<int>(k),0};
   for(unsigned k=0;k<13;++k)if((wanted&(1u<<k))&&!(mask_&(1u<<k)))ev[used++]={0,EventType::noteOn,0,60+static_cast<int>(k),100};
  }else{
   int note=-1;for(unsigned k=0;k<13;++k)if(wanted&(1u<<k))note=60+static_cast<int>(k);
   const int channel=chipPreset_>=6?9:0;
   if(note!=chipNote_){if(chipNote_>=0)ev[used++]={0,EventType::noteOff,channel,chipNote_,0};
    if(note>=0)ev[used++]={0,EventType::noteOn,channel,note,100};
    chipNote_=note;}
  }
  mask_=wanted;
  if(wanted||used)tail_=tailLength_;
  auto& e=engines_[mode_];
  for(std::size_t begin=0;begin<left.size();){
   const auto n=std::min(l_.size(),left.size()-begin);
   auto l=std::span<float>(l_).first(n),r=std::span<float>(r_).first(n);
   if(!e.render(l,r,begin==0?std::span<const MidiEvent>(ev).first(used):std::span<const MidiEvent>{})){clear();return;}
   for(std::size_t i=0;i<n;++i){left[begin+i]+=l[i];right[begin+i]+=r[i];}
   begin+=n;
  }
  if(!wanted){if(left.size()>=tail_)clear();else tail_-=static_cast<unsigned>(left.size());}
 }
};
}

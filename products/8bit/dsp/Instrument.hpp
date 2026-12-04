#pragma once
#include "ChipMidi.hpp"
#include "ModernVoice.hpp"
#include "Arpeggiator.hpp"
namespace ise::chip {
enum class InstrumentMode { modern,nesNtsc,nesPal,dmg };
class Instrument {
 using Modern=Synth<32,ModernVoice,ModernPatch>;
 Modern modern_;ChipMidi chip_;Arpeggiator arp_;
 InstrumentMode mode_=InstrumentMode::modern;
 ModernPatch patch_=modernPatch(0);
 std::array<float,32> delay_{};unsigned pos_=0;
 LinearRamp gain_,chipTrim_;double target_=1,sr_=48000;
 unsigned chipPreset_=0;bool started_=false;
public:
 static constexpr unsigned latencySamples=32;
 // Non realtime: resets playback; wrapper must not change mode from render thread.
 void prepare(double sr,InstrumentMode mode,ArpSettings arp={},OutputProfile profile=OutputProfile::clean) noexcept {
  sr=rate(sr);sr_=sr;mode_=mode;delay_.fill(0);pos_=0;gain_.prepare(sr,.01,target_);started_=false;
  chipTrim_.prepare(sr,.01,mode==InstrumentMode::modern?1.:chipPresetGain(static_cast<unsigned>(mode)-1,chipPreset_));
  if(mode==InstrumentMode::modern){modern_.prepare(sr);modern_.setPatch(patch_);arp_.prepare(sr,arp);}
  else {chip_.prepare(sr,mode==InstrumentMode::dmg?Machine::dmg:mode==InstrumentMode::nesPal?Machine::nesPal:Machine::nesNtsc,profile);chip_.selectPreset(chipPreset_);}
 }
 void resetPlayback(ArpSettings arp={}) noexcept {
  delay_.fill(0);pos_=0;gain_.reset(target_);started_=false;
  if(mode_!=InstrumentMode::modern)chipTrim_.reset(chipPresetGain(static_cast<unsigned>(mode_)-1,chipPreset_));
  if(mode_==InstrumentMode::modern){modern_.reset();arp_.prepare(sr_,arp);}
  else chip_.resetPlayback();
 }
 void setHostGrid(bool enabled,double ppq) noexcept {if(mode_==InstrumentMode::modern)arp_.setHostGrid(enabled,ppq);}
 void setTempo(double bpm) noexcept {if(mode_==InstrumentMode::modern)arp_.setTempo(bpm);}
 bool selectPreset(unsigned index) noexcept {
  if(mode_!=InstrumentMode::modern){if(!chip_.selectPreset(index))return false;chipPreset_=index;const auto trim=chipPresetGain(static_cast<unsigned>(mode_)-1,index);if(started_)chipTrim_.setTarget(trim);else chipTrim_.reset(trim);return true;}
  if(index>=modernPresets.size())return false;
  setModernPatch(modernPatch(index));return true;
 }
 // Audio-thread owned, or set before rendering; custom coefficients prepared outside render.
 void setModernPatch(const ModernPatch& p) noexcept {patch_=p;modern_.setPatch(p);}
 void updateModernLive(const Patch& p) noexcept {
  if(mode_==InstrumentMode::modern)modern_.forActiveVoices([&](ModernVoice& v){v.updateLive(p);});
 }
 void setGain(double x) noexcept {target_=std::clamp(finiteOr(x,1),0.,2.);gain_.setTarget(target_);}
 bool render(std::span<float> l,std::span<float> r,std::span<const MidiEvent> ev={}) noexcept {
  if(l.size()!=r.size()||(!l.empty()&&l.data()==r.data()))return false;
  std::size_t prev=0;for(const auto& e:ev){if(e.offset>=l.size()||e.offset<prev||!Modern::validEvent(e))return false;prev=e.offset;}
  if(mode_!=InstrumentMode::modern){if(!chip_.render(l,r,ev))return false;for(std::size_t i=0;i<l.size();++i){const auto g=static_cast<float>(gain_.next()*chipTrim_.next());l[i]*=g;r[i]*=g;}started_|=!l.empty();return true;}
  auto sink=[&](const MidiEvent& e){modern_.applyEvent(e);};
  std::size_t j=0;for(std::size_t i=0;i<l.size();++i){
   while(j<ev.size()&&ev[j].offset==i)arp_.input(ev[j++],sink);
   arp_.tick(sink);const float v=delay_[pos_];delay_[pos_]=modern_.nextSample();pos_=(pos_+1)%delay_.size();
   l[i]=r[i]=static_cast<float>(v*gain_.next());
  }return true;
 }
 std::size_t activeModernVoices() const noexcept{return modern_.activeVoices();}
};
}

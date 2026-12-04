#pragma once
#include "Synth.hpp"
namespace ise::chip {
enum class ArpOrder { up,down,upDown };
struct ArpSettings {bool enabled=false;double bpm=120,gate=.65;unsigned division=4,octaves=1;ArpOrder order=ArpOrder::up;};
class Arpeggiator {
 std::array<unsigned,128> held_{},velocity_{};
 std::array<bool,128> latched_{};
 ArpSettings settings_{};double sr_=48000,step_=6000,until_=0,gate_=0;unsigned index_=0;
 int playing_=-1;bool pedal_=false;
 bool grid_=false;double gridPhase_=0,gridAdvance_=0;
 std::int64_t lastGrid_=0;
 template<class Sink> void stop(Sink& sink) noexcept {if(playing_>=0){sink(MidiEvent{0,EventType::noteOff,0,playing_,0});playing_=-1;}}
 bool any()const noexcept {for(unsigned n=0;n<128;++n)if(held_[n]||latched_[n])return true;return false;}
public:
 void prepare(double sr,ArpSettings s) noexcept {
  *this=Arpeggiator{};sr_=std::clamp(finiteOr(sr,48000),8000.,384000.);settings_=s;
  settings_.bpm=std::clamp(finiteOr(s.bpm,120),30.,300.);settings_.gate=std::clamp(finiteOr(s.gate,.65),.05,.99);
  settings_.division=std::clamp(s.division,1u,8u);settings_.octaves=std::clamp(s.octaves,1u,3u);
  step_=sr_*60/settings_.bpm/settings_.division;
 }
 void setTempo(double bpm) noexcept {
  bpm=std::clamp(finiteOr(bpm,120),30.,300.);
  if(bpm==settings_.bpm)return;
  const double newStep=sr_*60/bpm/settings_.division;
  until_*=newStep/step_;gate_*=newStep/step_;step_=newStep;gridAdvance_=1/step_;settings_.bpm=bpm;
 }
 // Host phase is supplied once per block, in quarter-note units.
 // A chord arriving between grid lines waits for the next subdivision.
 void setHostGrid(bool enabled,double ppq=0) noexcept {
  enabled=enabled&&std::isfinite(ppq)&&std::abs(ppq)<1e9;
  if(!enabled){if(grid_)until_=0;grid_=false;return;}
  const double phase=ppq*settings_.division;
  if(!grid_)lastGrid_=static_cast<std::int64_t>(std::floor(phase-1e-8));
  grid_=true;gridPhase_=phase;gridAdvance_=1/step_;
 }
 template<class Sink> void input(const MidiEvent& e,Sink& sink) noexcept {
  if(!settings_.enabled||e.channel!=0){sink(e);return;}
  const auto n=static_cast<unsigned>(e.note);
  const bool was=any();
  switch(e.type){
   case EventType::noteOn:
    if(e.value){if(held_[n]<65535)++held_[n];velocity_[n]=e.value;latched_[n]=false;break;}
    [[fallthrough]];
   case EventType::noteOff:
    if(held_[n]){--held_[n];if(!held_[n])latched_[n]=pedal_;}
    break;
   case EventType::sustain:pedal_=e.value>=64;if(!pedal_)latched_.fill(false);break;
   case EventType::allNotesOff:case EventType::allSoundOff:
    held_.fill(0);latched_.fill(false);stop(sink);sink(e);break;
   case EventType::pitchBend:sink(e);break;
  }
  if(!was&&any()){until_=0;index_=0;}
  if(!any()){stop(sink);until_=0;index_=0;}
 }
 template<class Sink> void tick(Sink& sink) noexcept {
  if(!settings_.enabled)return;
  bool gridEdge=false;
  if(grid_){
   const auto line=static_cast<std::int64_t>(std::floor(gridPhase_+1e-8));
   gridEdge=line>lastGrid_;lastGrid_=std::max(lastGrid_,line);gridPhase_+=gridAdvance_;
  }
  if(!any())return;
  if(playing_>=0&&gate_<=0)stop(sink);
  if(grid_?gridEdge:until_<=0){
   stop(sink);
   std::array<int,384> notes{};std::array<unsigned,384> vel{};unsigned count=0;
   for(unsigned o=0;o<settings_.octaves;++o)for(unsigned n=0;n<128;++n)if((held_[n]||latched_[n])&&n+12*o<128){
    // Merge duplicate octave pitches and keep strongest velocity.
    const int pitch=static_cast<int>(n+12*o);unsigned j=0;while(j<count&&notes[j]<pitch)++j;
    if(j<count&&notes[j]==pitch){vel[j]=std::max(vel[j],velocity_[n]);continue;}
    for(unsigned k=count;k>j;--k){notes[k]=notes[k-1];vel[k]=vel[k-1];}notes[j]=pitch;vel[j]=velocity_[n];++count;
   }
   if(count){unsigned k=index_%count;
    if(settings_.order==ArpOrder::down)k=count-1-k;
    else if(settings_.order==ArpOrder::upDown&&count>1){const unsigned period=2*count-2;k=index_%period;if(k>=count)k=period-k;}
    ++index_;playing_=notes[k];sink(MidiEvent{0,EventType::noteOn,0,playing_,static_cast<int>(vel[k])});
   }
   if(!grid_)until_+=step_;gate_=step_*settings_.gate;
  }
  if(!grid_)until_-=1;gate_-=1;
 }
};
}

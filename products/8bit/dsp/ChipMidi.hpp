#pragma once
#include "ChipOutput.hpp"
#include "Synth.hpp"
#include <string_view>
namespace ise::chip {
enum class Machine { nesNtsc, nesPal, dmg };
struct ChipPreset {
 std::string_view name;
 unsigned duty=2,decay=0,noiseIndex=6,noiseDivider=3,noiseShift=3;
 bool percussive=false,shortNoise=false,sweep=false,sweepDown=false;
 unsigned sweepPace=2,sweepShift=2;
};
inline constexpr std::array<ChipPreset,8> factoryChipPresets{{
 {"Classic Lead",2,0,6,3,3,false,false,false,false},
 {"Narrow Lead",0,0,6,3,3,false,false,false,false},
 {"Soft Pulse",1,0,6,3,3,false,false,false,false},
 {"Arcade Pluck",2,2,6,3,3,true,false,false,false},
 {"Coin Rise",1,1,6,3,3,true,false,true,false},
 {"Laser Fall",2,1,6,3,3,true,false,true,true},
 {"Noise Snare",2,1,4,3,2,true,false,false,false},
 {"Metal Hit",2,1,6,3,2,true,true,false,false}
}};
inline constexpr std::array<unsigned,32> triangleWave=[]{
 std::array<unsigned,32> a{};for(unsigned i=0;i<32;++i)a[i]=i<16?i:31-i;return a;
}();
class ChipMidi {
 struct Lane {int channel=-1,note=-1;bool held=false,deferred=false;};
 std::array<Lane,4> lanes_{};
 std::array<bool,16> pedal_{};
 std::array<double,16> bend_{};
 std::array<std::array<unsigned,128>,16> counts_{};
 NesInstrument nes_;
 GbInstrument gb_;
 ChipOutput<NesInstrument> nesOut_;
 ChipOutput<GbInstrument> gbOut_;
 Machine machine_=Machine::nesNtsc;
 ChipPreset preset_=factoryChipPresets[0];
 double sr_=48000;
 double gain_=1;
 bool isGb()const noexcept{return machine_==Machine::dmg;}
 static int laneFor(int ch) noexcept{return ch>=0&&ch<4?ch:ch==9?3:-1;}
 double frequency(int ch,int note)const noexcept{return midiHz(note)*std::exp2(bend_[ch]/12);}
 void stop(unsigned lane) noexcept {
  if(isGb())gb_.stop(lane);else nes_.stop(lane);
  lanes_[lane]={};
 }
 void start(unsigned lane,int ch,int note,int velocity) noexcept {
  lanes_[lane]={ch,note,true,false};
  const double hz=frequency(ch,note);
  const unsigned vol=static_cast<unsigned>(std::max(1,(velocity*15+63)/127));
  const bool drum=lane==3;
  const bool decay=drum||preset_.percussive;
  Sweep sw;
  // Opposite register directions on NES and GB. Only CH1 sweeps on GB.
  const bool sweep=preset_.sweep&&lane<2&&(!isGb()||lane==0);
  sw.trigger(preset_.sweepPace,sweep?preset_.sweepShift:0,
    isGb()?preset_.sweepDown:!preset_.sweepDown,sweep);
  if(!sweep&&!isGb())sw.negate=true; // musical no-sweep setting avoids positive overflow mute
  if(isGb()){
   GbEnvelope env;env.trigger(vol,decay?std::max(1u,preset_.decay):0,false);
   if(lane<2)gb_.triggerPulse(lane,GameBoy::pulseRegister(hz),preset_.duty,env,{0,false},sw);
   else if(lane==2)gb_.triggerWave(GameBoy::waveRegister(hz),1,{0,false},triangleWave);
   else {
    unsigned div=preset_.noiseDivider,shift=preset_.noiseShift;
    if(ch==9){if(note==36){div=5;shift=5;}else if(note==38){div=3;shift=3;}else if(note==42||note==44){div=1;shift=1;}else if(note==46){div=1;shift=2;}}
    gb_.triggerNoise(div,shift,preset_.shortNoise,env,{note==42||note==44?8u:32u,true});
   }
  }else{
   NesEnvelope env;env.trigger(decay?std::max(1u,preset_.decay):vol,!decay,false);
   if(lane<2)nes_.triggerPulse(lane,nes_.pulseTimer(hz),preset_.duty,env,{0,false},sw);
   else if(lane==2)nes_.triggerTriangle(nes_.triangleTimer(hz),127,true,{0,false});
   else {
    unsigned idx=preset_.noiseIndex;if(ch==9){if(note==36)idx=11;else if(note==38)idx=6;else if(note==42||note==44)idx=1;else if(note==46)idx=3;}
    nes_.triggerNoise(idx,preset_.shortNoise,env,{note==42||note==44?5u:30u,true});
   }
  }
 }
 void off(int ch,int note) noexcept {
  auto& count=counts_[ch][note];if(count)--count;if(count)return;
  int i=laneFor(ch);if(i<0)return;auto& l=lanes_[i];
  if(l.channel!=ch||l.note!=note||!l.held)return;
  l.held=false;l.deferred=pedal_[ch];if(!l.deferred)stop(i);
 }
 void event(const MidiEvent& e) noexcept {
  const int ch=e.channel,i=laneFor(ch);
  switch(e.type){
   case EventType::noteOn:
    if(!e.value){off(ch,e.note);break;}
    if(i>=0){auto& n=counts_[ch][e.note];if(n<65535)++n;start(i,ch,e.note,e.value);}break;
   case EventType::noteOff:off(ch,e.note);break;
   case EventType::sustain:
    pedal_[ch]=e.value>=64;
    if(!pedal_[ch]&&i>=0&&lanes_[i].channel==ch&&lanes_[i].deferred)stop(i);
    break;
   case EventType::pitchBend:
    bend_[ch]=2.*(e.value-8192)/(e.value>=8192?8191.:8192.);
    if(i>=0&&i<3&&lanes_[i].channel==ch){
     const auto hz=frequency(ch,lanes_[i].note);if(isGb())gb_.tune(i,hz);else nes_.tune(i,hz);
    }break;
   case EventType::allNotesOff:
    counts_[ch].fill(0);
    if(i>=0&&lanes_[i].channel==ch){auto& l=lanes_[i];l.held=false;l.deferred=pedal_[ch];if(!l.deferred)stop(i);}break;
   case EventType::allSoundOff:
    counts_[ch].fill(0);if(i>=0&&lanes_[i].channel==ch)stop(i);break;
  }
 }
public:
 static constexpr unsigned latencySamples=ChipOutput<NesInstrument>::latencySamples;
 // Mode changes require non-realtime prepare. Output profile selected explicitly.
 void prepare(double sr,Machine m,OutputProfile profile=OutputProfile::clean) noexcept {
  sr_=rate(sr);machine_=m;lanes_.fill(Lane{});pedal_.fill(false);bend_.fill(0);for(auto& a:counts_)a.fill(0);
  if(isGb()){gb_.prepare(sr_);gbOut_.prepare(sr_,4194304.,profile);gbOut_.prime(gb_);}
  else{nes_.prepare(sr_,m==Machine::nesPal?NesRegion::pal:NesRegion::ntsc);nesOut_.prepare(sr_,m==Machine::nesPal?1662607.:1789773.,profile);nesOut_.prime(nes_);}
 }
 // Reset voices and reconstruction history without rebuilding FIR coefficients.
 void resetPlayback() noexcept {
  lanes_.fill(Lane{});pedal_.fill(false);bend_.fill(0);for(auto& a:counts_)a.fill(0);
  if(isGb()){gb_.prepare(sr_);gbOut_.prime(gb_);}
  else {nes_.prepare(sr_,machine_==Machine::nesPal?NesRegion::pal:NesRegion::ntsc);nesOut_.prime(nes_);}
 }
 bool selectPreset(unsigned index) noexcept {if(index>=factoryChipPresets.size())return false;preset_=factoryChipPresets[index];return true;}
 void setGain(double gain) noexcept {gain_=std::clamp(finiteOr(gain,1),0.,2.);}
 int assignedNote(unsigned lane)const noexcept{return lane<4?lanes_[lane].note:-1;}
 bool render(std::span<float> left,std::span<float> right,std::span<const MidiEvent> events={}) noexcept {
  if(left.size()!=right.size()||(!left.empty()&&left.data()==right.data()))return false;
  std::size_t prev=0;
  for(auto& e:events){
   if(e.offset>=left.size()||e.offset<prev||e.channel<0||e.channel>15||e.note<0||e.note>127||e.value<0||
    e.value>(e.type==EventType::pitchBend?16383:127)||static_cast<unsigned>(e.type)>static_cast<unsigned>(EventType::allSoundOff))return false;
   prev=e.offset;
  }
  std::size_t j=0;for(std::size_t i=0;i<left.size();++i){
   while(j<events.size()&&events[j].offset==i)event(events[j++]);
   auto y=isGb()?gbOut_.next(gb_):nesOut_.next(nes_);
   left[i]=static_cast<float>(y.left*gain_);right[i]=static_cast<float>(y.right*gain_);
  }return true;
 }
};
}

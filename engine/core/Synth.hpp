#pragma once
#include "Signal.hpp"
#include <array>
#include <span>
#include <cstddef>
#include <limits>

namespace ise {
enum class EventType { noteOn, noteOff, sustain, pitchBend, allNotesOff, allSoundOff };
struct MidiEvent {
 std::size_t offset{};
 EventType type{};
 int channel{}, note{}, value{}; // channel 0..15; notes/velocity 0..127; bend 0..16383
};
struct Patch {
 Wave wave=Wave::pulse; Quality quality=Quality::clean; double duty=.5;
 AdsrSettings envelope{}; double voiceGain=.12; double vibratoHz=5, vibratoCents=0;
 FilterMode filterMode=FilterMode::bypass; double cutoff=1000, resonanceQ=.7071067811865476;
};
// Voice renderer policy: a product may replace this type without changing the MIDI allocator.
class BasicVoice {
 Oscillator oscillator_; Envelope envelope_; StateVariableFilter filter_; double sr_=48000, hz_=440, gain_=0, lfo_=0;
 Patch patch_{};
public:
 void prepare(double sr) noexcept { sr_=sr; oscillator_.prepare(sr); envelope_.prepare(sr); filter_.prepare(sr); }
 void start(int note,int velocity,const Patch& p) noexcept {
  patch_=p; hz_=midiHz(note); gain_=std::clamp(velocity,0,127)/127.0*std::clamp(finiteOr(p.voiceGain,.12),0.0,1.0);
  oscillator_.reset(); envelope_.reset(); filter_.reset(); filter_.configure(p.cutoff,p.resonanceQ);
  auto env=p.envelope;
  // A short minimum attack/release prevents hard discontinuities in modern mode.
  env.attack=std::max(.001,finiteOr(env.attack,.005));
  env.release=std::max(.002,finiteOr(env.release,.1));
  envelope_.configure(env); envelope_.noteOn(); lfo_=0;
 }
 void release() noexcept { envelope_.noteOff(); }
 bool active() const noexcept { return envelope_.active(); }
 double next(double bendSemitones) noexcept {
  const double cents=std::clamp(finiteOr(patch_.vibratoCents,0),0.0,200.0)*std::sin(2*std::numbers::pi*lfo_);
  lfo_+=std::clamp(finiteOr(patch_.vibratoHz,5),0.0,30.0)/sr_; if(lfo_>=1)lfo_-=1;
  return gain_*envelope_.next()*filter_.process(oscillator_.next(hz_*std::exp2((bendSemitones+cents/100)/12),patch_.wave,patch_.quality,patch_.duty),patch_.filterMode);
 }
};
template<std::size_t N=32,class Renderer=BasicVoice,class PatchType=Patch>
class Synth {
 static_assert(N>0 && N<=128);
 struct Voice { Renderer dsp{}; int channel=-1,note=-1; bool held=false,deferred=false; std::uint64_t age=0,press=0; };
 struct Tail { Renderer dsp{}; double bend=0; unsigned remaining=0; };
 struct Channel { bool pedal=false; double bend=0,target=0; int lastNote=-1; };
 std::array<Voice,N> voices_{};
 std::array<Tail,N*2> tails_{};
 std::array<Channel,16> channels_{};
 // MIDI 1.0 same-key note-offs consume outstanding presses in FIFO order,
 // including presses whose voices have already been stolen or expired.
 struct KeyLedger {std::uint64_t issued=0,consumed=0;};
 std::array<std::array<KeyLedger,128>,16> keys_{};
 PatchType patch_{};
 double sr_=48000, bendRange_=2, bendAlpha_=1;
 LinearRamp masterGain_; double masterTarget_=1;
 unsigned fadeSamples_=240;
 std::uint64_t serial_=0, steals_=0, tailDrops_=0;
 void fade(Voice& v) noexcept {
  if(!v.dsp.active())return;
  Tail* t=nullptr;
  for(auto& x:tails_)if(!x.remaining){t=&x;break;}
  if(!t){t=&*std::min_element(tails_.begin(),tails_.end(),[](const Tail& a,const Tail& b){return a.remaining<b.remaining;});++tailDrops_;}
  tailChannels_[static_cast<std::size_t>(t-tails_.data())]=v.channel;
  t->dsp=v.dsp; t->bend=channels_[v.channel].bend; t->remaining=fadeSamples_;
 }
 void noteOff(int ch,int note) noexcept {
  auto& key=keys_[ch][note];
  if(key.issued==key.consumed)return;
  const auto press=++key.consumed;
  Voice* v=nullptr;
  for(auto& x:voices_)if(x.dsp.active()&&x.held&&x.channel==ch&&x.note==note&&x.press==press){v=&x;break;}
  if(!v)return;
  v->held=false; v->deferred=channels_[ch].pedal;
  if(!v->deferred)v->dsp.release();
 }
 void noteOn(int ch,int note,int velocity) noexcept {
  if(!velocity){noteOff(ch,note);return;}
  Voice* v=nullptr;
  for(auto& x:voices_)if(!x.dsp.active()){v=&x;break;}
  if(!v){
   for(auto& x:voices_)if(!x.held&&!x.deferred&&(!v||x.age<v->age))v=&x;
   if(!v)for(auto& x:voices_)if(!v||x.age<v->age)v=&x;
   fade(*v);++steals_;
  }
  v->channel=ch;v->note=note;v->held=true;v->deferred=false;v->age=++serial_;v->press=++keys_[ch][note].issued;if constexpr(requires(Renderer& r,const PatchType& p){r.start(0,0,p,0);}) v->dsp.start(note,velocity,patch_,channels_[ch].lastNote);
  else v->dsp.start(note,velocity,patch_);
  channels_[ch].lastNote=note;
 }
 void event(const MidiEvent& e) noexcept {
  auto& c=channels_[e.channel];
  switch(e.type){
   case EventType::noteOn:noteOn(e.channel,e.note,e.value);break;
   case EventType::noteOff:noteOff(e.channel,e.note);break;
   case EventType::sustain:
    c.pedal=e.value>=64;
    if(!c.pedal)for(auto& v:voices_)if(v.channel==e.channel&&v.deferred){v.deferred=false;v.dsp.release();}
    break;
   case EventType::pitchBend:
    c.target=bendRange_*(e.value-8192)/(e.value>=8192?8191.0:8192.0);break;
   case EventType::allNotesOff:
    for(auto& k:keys_[e.channel])k.consumed=k.issued;
    for(auto& v:voices_)if(v.dsp.active()&&v.channel==e.channel&&v.held){v.held=false;v.deferred=c.pedal;if(!v.deferred)v.dsp.release();}
    break;
   case EventType::allSoundOff:
    for(auto& k:keys_[e.channel])k.consumed=k.issued;
    for(auto& v:voices_)if(v.channel==e.channel){v.dsp.prepare(sr_);v.channel=-1;v.held=v.deferred=false;}
    // Channel-tagged tails are cleared below, not allowed to ring after panic.
    for(std::size_t i=0;i<tails_.size();++i)if(tailChannels_[i]==e.channel)tails_[i].remaining=0;
    break;
  }
 }
 std::array<int,N*2> tailChannels_{};
public:
 Synth() noexcept {prepare(48000);}
 void prepare(double sr) noexcept {
  sr_=std::clamp(finiteOr(sr,48000),8000.0,384000.0);
  bendAlpha_=1-std::exp(-1/(.005*sr_));fadeSamples_=static_cast<unsigned>(std::max(1.0,std::round(.005*sr_)));
  masterGain_.prepare(sr_,.01,masterTarget_);
  reset();
 }
 void reset() noexcept {
  for(auto& v:voices_){v=Voice{};v.dsp.prepare(sr_);}
  for(auto& t:tails_)t=Tail{};
  masterGain_.reset(masterTarget_);tailChannels_.fill(-1);channels_.fill(Channel{});for(auto& channel:keys_)channel.fill(KeyLedger{});serial_=steals_=tailDrops_=0;
 }
 // Call on the audio thread, or before rendering. Patch is captured per new voice.
 void setPatch(const PatchType& p) noexcept { patch_=p; }
 template<class Fn> void forActiveVoices(Fn&& fn) noexcept {
  for(auto& v:voices_)if(v.dsp.active())fn(v.dsp);
 }
 void setMasterGain(double gain) noexcept {masterTarget_=std::clamp(finiteOr(gain,masterTarget_),0.0,2.0);masterGain_.setTarget(masterTarget_);}
 void setBendRange(double semitones) noexcept { bendRange_=std::clamp(finiteOr(semitones,2),0.0,48.0); }
 std::size_t activeVoices() const noexcept { std::size_t n=0;for(const auto& v:voices_)n+=v.dsp.active();return n; }
 std::uint64_t steals() const noexcept {return steals_;}
 std::uint64_t tailDrops() const noexcept {return tailDrops_;}
 static bool validEvent(const MidiEvent& e) noexcept {
  return e.channel>=0&&e.channel<16&&e.note>=0&&e.note<=127&&e.value>=0&&
   e.value<=(e.type==EventType::pitchBend?16383:127)&&
   static_cast<unsigned>(e.type)<=static_cast<unsigned>(EventType::allSoundOff);
 }
 bool applyEvent(const MidiEvent& e) noexcept {if(!validEvent(e))return false;event(e);return true;}
 float nextSample() noexcept {
  for(auto& c:channels_)c.bend+=(c.target-c.bend)*bendAlpha_;
  double y=0;
  for(auto& v:voices_)if(v.dsp.active())y+=v.dsp.next(channels_[v.channel].bend);
  for(auto& t:tails_)if(t.remaining){y+=t.dsp.next(t.bend)*static_cast<double>(t.remaining)/fadeSamples_;--t.remaining;}
  return static_cast<float>(y*masterGain_.next());
 }
 // Sorted events, stable same-offset ordering. Reject entire invalid block before state changes.
 bool render(std::span<float> out,std::span<const MidiEvent> events={}) noexcept {
  std::size_t prev=0;
  for(const auto& e:events){
   if(e.offset>=out.size()||e.offset<prev||!validEvent(e))return false;
   prev=e.offset;
  }
  std::size_t index=0;
  for(std::size_t i=0;i<out.size();++i){
   while(index<events.size()&&events[index].offset==i)event(events[index++]);
   out[i]=nextSample(); // headroom is product policy; no hidden limiter
  }
  return true;
 }
};
}

#include "Instrument.hpp"
#include <cstdlib>
#include <iostream>
void check(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 using namespace ise;using namespace ise::chip;
 // Single sine from 32 point 4-bit wave: compare to direct Fourier reconstruction.
 std::array<unsigned,32> points{};for(unsigned i=0;i<32;++i)points[i]=static_cast<unsigned>(std::lround(7.5+7*std::sin(2*std::numbers::pi*i/32)));
 auto wave=Wave32::from(points);check(std::abs(wave.sine[1]-.9333)<.05,"custom fundamental");
 check(std::abs(wave.next(.25,.49))<1e-12,"harmonic cutoff");
 for(double sr:{44100.,48000.,96000.,192000.}){
  Arpeggiator arp;arp.prepare(sr,{true,120,.5,4,1,ArpOrder::upDown});
  std::array<int,8> pitches{};std::array<int,8> times{};unsigned count=0;int at=0,offs=0;
  auto sink=[&](const MidiEvent& e){if(e.type==EventType::noteOn&&count<8){pitches[count]=e.note;times[count++]=at;}if(e.type==EventType::noteOff)++offs;};
  for(int note:{60,64,67})arp.input({0,EventType::noteOn,0,note,100},sink);
  for(at=0;at<static_cast<int>(sr*.51);++at)arp.tick(sink);
  check(count==5&&pitches[0]==60&&pitches[1]==64&&pitches[2]==67&&pitches[3]==64&&pitches[4]==60,"arp order");
  check(times[0]==0&&std::abs(times[1]-sr/8)<=1&&std::abs(times[4]-sr/2)<=1&&offs==4,"arp clock and gate");
  // A tempo change preserves fractional progress through the pending step.
  arp.prepare(sr,{true,120,.5,4,1,ArpOrder::up});count=0;offs=0;
  arp.input({0,EventType::noteOn,0,60,100},sink);
  for(at=0;at<static_cast<int>(sr/16);++at)arp.tick(sink);
  arp.setTempo(240);
  for(;at<static_cast<int>(sr*.11);++at)arp.tick(sink);
  check(count>=2&&std::abs(times[1]-sr*3/32)<=2,"tempo phase continuity");
  // Exact 32-sample delay + sample-accurate MIDI.
  Instrument ins;ins.prepare(sr,InstrumentMode::modern);std::array<float,512> l{},r{};
  const std::array ev{MidiEvent{17,EventType::noteOn,0,60,127}};
  check(ins.render(l,r,ev),"modern render");for(unsigned i=0;i<49;++i)check(l[i]==0&&r[i]==0,"modern latency");
  double power=0;for(auto x:l){check(std::isfinite(x),"finite modern");power+=x*x;}check(power>.00001,"modern audible");
  ins.prepare(sr,InstrumentMode::modern);std::array<MidiEvent,32> chord{};
  for(int i=0;i<32;++i)chord[i]={0,EventType::noteOn,0,40+i,127};
  ins.render(l,r,chord);check(ins.activeModernVoices()==32,"32 voices");
  const std::array panic{MidiEvent{0,EventType::allSoundOff,0,0,0}};ins.render(l,r,panic);
  check(ins.activeModernVoices()==0,"panic");for(unsigned i=32;i<512;++i)check(l[i]==0,"panic delay flush");
  for(unsigned p=0;p<modernPresets.size();++p){ins.prepare(sr,InstrumentMode::modern);check(ins.selectPreset(p),"modern preset");ins.render(l,r,ev);double energy=0;for(float x:l){check(std::isfinite(x),"preset finite");energy+=x*x;}check(energy>1e-9,"preset audible");}
  check(!ins.selectPreset(999),"invalid preset");
  for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg}){
   ins.prepare(sr,mode);ins.render(l,r,ev);ins.resetPlayback();
   ins.render(l,r);for(auto x:l)check(std::abs(x)<1e-12,"reset playback silence");
   check(ins.render(l,r,ev),"play after reset");
  }
  for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg}){
   Instrument a,b;a.prepare(sr,mode,{true,120,.5,4,1,ArpOrder::up});b.prepare(sr,mode,{true,120,.5,4,1,ArpOrder::up});
   std::array<float,512> x{},y{},z{},w{};
   const std::array events{MidiEvent{10,EventType::noteOn,0,60,100},MidiEvent{23,EventType::noteOn,0,64,100},MidiEvent{300,EventType::noteOff,0,64,0}};
   auto e=events[2];e.offset-=128;const std::array first{events[0],events[1]},last{e,e}; // only first last entry is used
   check(a.render(x,y,events)&&b.render(std::span<float>(z).first(128),std::span<float>(w).first(128),first)&&b.render(std::span<float>(z).subspan(128),std::span<float>(w).subspan(128),std::span<const MidiEvent>(last).first(1)),"split");
   check(x==z&&y==w,"mode block invariance");
  }
 }
 std::cout<<"Instrument tests passed\n";
}

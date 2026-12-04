#include "ChipMidi.hpp"
#include <iostream>
#include <cstdlib>
void check(bool ok,const char* message){if(!ok){std::cerr<<message<<'\n';std::exit(1);}}
int main(){
 using namespace ise;using namespace ise::chip;
 for(auto m:{Machine::nesNtsc,Machine::nesPal,Machine::dmg}){
  for(double sr:{44100.,48000.,96000.}){
   ChipMidi a;a.prepare(sr,m);std::array<float,512> l{},r{};
   const std::array ev{MidiEvent{64,EventType::noteOn,0,69,100},MidiEvent{64,EventType::noteOn,1,72,100},MidiEvent{64,EventType::noteOn,2,48,100},MidiEvent{64,EventType::noteOn,9,38,100}};
   check(a.render(l,r,ev),"render chord");for(int i=0;i<64;++i)check(std::abs(l[i])<1e-12,"before onset");
   double energy=0;for(float v:l){check(std::isfinite(v),"finite");energy+=v*v;}check(energy>.001,"audible");
   check(a.assignedNote(0)==69&&a.assignedNote(1)==72&&a.assignedNote(2)==48&&a.assignedNote(3)==38,"lane assignment");
   const std::array steal{MidiEvent{0,EventType::noteOn,0,70,100},MidiEvent{1,EventType::noteOff,0,69,0}};
   a.render(l,r,steal);check(a.assignedNote(0)==70,"stale note off");
   const std::array pedal{MidiEvent{0,EventType::sustain,0,0,127},MidiEvent{1,EventType::noteOff,0,70,0}};
   a.render(l,r,pedal);check(a.assignedNote(0)==70,"pedal hold");
   const std::array up{MidiEvent{0,EventType::sustain,0,0,0}};a.render(l,r,up);check(a.assignedNote(0)==-1,"pedal release");
   const std::array bad{MidiEvent{512,EventType::noteOn,0,60,100}};auto before=l;check(!a.render(l,r,bad)&&l==before,"invalid block");
   a.prepare(sr,m);const std::array dup{MidiEvent{0,EventType::noteOn,0,69,100},MidiEvent{1,EventType::noteOn,0,69,100},MidiEvent{2,EventType::noteOff,0,69,0}};a.render(l,r,dup);check(a.assignedNote(0)==69,"duplicate hold");
   const std::array off{MidiEvent{0,EventType::noteOn,0,69,0}};a.render(l,r,off);check(a.assignedNote(0)==-1,"zero velocity");
   ChipMidi b,c;b.prepare(sr,m);c.prepare(sr,m);
   std::array<float,512> x{},y{},z{},w{};
   const std::array seq{MidiEvent{16,EventType::noteOn,0,69,100},MidiEvent{200,EventType::pitchBend,0,0,16383},MidiEvent{400,EventType::noteOff,0,69,0}};
   const std::array first{seq[0]};auto v=seq[1],u=seq[2];v.offset-=128;u.offset-=128;const std::array rest{v,u};
   check(b.render(x,y,seq)&&c.render(std::span<float>(z).first(128),std::span<float>(w).first(128),first)&&c.render(std::span<float>(z).subspan(128),std::span<float>(w).subspan(128),rest),"split");
   check(x==z&&y==w,"block invariant");
   for(unsigned p=0;p<factoryChipPresets.size();++p){a.prepare(sr,m);check(a.selectPreset(p),"preset selection");a.render(l,r,ev);for(float sample:l)check(std::isfinite(sample),"preset finite");}
   check(!a.selectPreset(99),"invalid preset");
  }
 }
 std::cout<<"Chip MIDI tests passed\n";
}

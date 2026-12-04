#include "Synth.hpp"
#include <array>
#include <vector>
#include <cstdlib>
#include <iostream>
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 using namespace ise;
 for(double sr:{44100.,48000.,96000.,192000.}){
  Synth<4> s;s.prepare(sr);Patch p;p.wave=Wave::sine;p.envelope={.001,.01,.8,.01};s.setPatch(p);
  std::array<float,512> a{}; const std::array on{MidiEvent{32,EventType::noteOn,0,60,100},MidiEvent{32,EventType::noteOn,0,64,100}};
  check(s.render(a,on),"note on");check(s.activeVoices()==2,"polyphony");
  for(int i=0;i<=32;++i)check(a[i]==0,"sample offset");
  bool sound=false;for(int i=33;i<512;++i)sound|=std::abs(a[i])>1e-5;check(sound,"sound");
  const std::array hold{MidiEvent{0,EventType::sustain,0,0,127},MidiEvent{1,EventType::noteOff,0,60,0},MidiEvent{1,EventType::noteOn,0,64,0}};
  check(s.render(a,hold),"pedal");for(int i=0;i<12;++i)s.render(a);check(s.activeVoices()==2,"sustained");
  const std::array unhold{MidiEvent{0,EventType::sustain,0,0,0}};
  s.render(a,unhold);for(int i=0;i<12;++i)s.render(a);check(s.activeVoices()==0,"released");
  s.reset();s.render(a,on);
  const std::array bad{MidiEvent{512,EventType::noteOff,0,60,0}};
  const auto before=a;check(!s.render(a,bad)&&a==before&&s.activeVoices()==2,"invalid block atomic");
  const std::array steal{MidiEvent{0,EventType::noteOn,1,65,127},MidiEvent{1,EventType::noteOn,1,67,127},MidiEvent{2,EventType::noteOn,1,69,127}};
  s.render(a,steal);check(s.activeVoices()==4&&s.steals()==1,"voice stealing");
  for(float x:a)check(std::isfinite(x),"finite");
  const std::array panic{MidiEvent{0,EventType::allSoundOff,0,0,0},MidiEvent{0,EventType::allSoundOff,1,0,0}};
  s.render(a,panic);for(float x:a)check(x==0,"panic clears tails");check(s.activeVoices()==0,"panic voices");
  // Block-size invariance: split at 128, translate MIDI offsets.
  Synth<4> one,two;one.prepare(sr);two.prepare(sr);one.setPatch(p);two.setPatch(p);
  std::array<float,512> x{},y{};
  const std::array ev{MidiEvent{12,EventType::noteOn,0,69,127},MidiEvent{180,EventType::pitchBend,0,0,16383},MidiEvent{300,EventType::noteOff,0,69,0}};
  const std::array first{ev[0]};auto b=ev[1],c=ev[2];b.offset-=128;c.offset-=128;const std::array rest{b,c};
  check(one.render(x,ev),"whole");check(two.render(std::span<float>(y).first(128),first),"part1");check(two.render(std::span<float>(y).subspan(128),rest),"part2");check(x==y,"exact block invariance");
  // Duplicate notes release FIFO, not every copy.
  s.reset();const std::array dup{MidiEvent{0,EventType::noteOn,0,60,127},MidiEvent{1,EventType::noteOn,0,60,127},MidiEvent{2,EventType::noteOff,0,60,0}};
  s.render(a,dup);for(int i=0;i<12;++i)s.render(a);check(s.activeVoices()==1,"duplicate FIFO");
  // A stolen old press still owns its first FIFO note-off.
  Synth<1> single;single.prepare(sr);single.setPatch(p);
  single.applyEvent({0,EventType::noteOn,0,60,127});
  single.applyEvent({0,EventType::noteOn,0,60,127});
  check(single.steals()==1,"same-key steal");
  single.applyEvent({0,EventType::noteOff,0,60,0});
  for(int i=0;i<12;++i)single.render(a);
  check(single.activeVoices()==1,"stolen press off must not release replacement");
  single.applyEvent({0,EventType::noteOff,0,60,0});
  for(int i=0;i<12;++i)single.render(a);
  check(single.activeVoices()==0,"replacement released by own off");
  single.reset();
  single.applyEvent({0,EventType::noteOn,0,60,127});
  single.applyEvent({0,EventType::noteOn,0,61,127});
  single.applyEvent({0,EventType::noteOn,0,60,127});
  single.applyEvent({0,EventType::allSoundOff,0,0,0});
  single.applyEvent({0,EventType::noteOn,0,60,127});
  single.applyEvent({0,EventType::noteOff,0,60,0});
  for(int i=0;i<12;++i)single.render(a);
  check(single.activeVoices()==0,"panic clears outstanding ledger");
  single.reset();
  single.applyEvent({0,EventType::noteOn,0,60,127});
  single.applyEvent({0,EventType::noteOn,0,60,127});
  single.applyEvent({0,EventType::sustain,0,0,127});
  single.applyEvent({0,EventType::noteOff,0,60,0});
  single.applyEvent({0,EventType::noteOff,0,60,0});
  for(int i=0;i<12;++i)single.render(a);
  check(single.activeVoices()==1,"replacement pedal hold");
  single.applyEvent({0,EventType::sustain,0,0,0});
  for(int i=0;i<12;++i)single.render(a);
  check(single.activeVoices()==0,"replacement pedal release");
  // Stress bounded capacity and finite output.
  for(int i=0;i<1000;++i){const std::array e{MidiEvent{0,EventType::noteOn,i%16,i%128,127}};check(s.render(a,e),"stress render");for(float v:a)check(std::isfinite(v),"stress finite");}
  check(s.activeVoices()<=4,"bounded voices");
 }
 std::cout<<"ISE synth lifecycle tests passed\n";
}

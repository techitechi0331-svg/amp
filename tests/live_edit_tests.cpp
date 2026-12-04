#include "Instrument.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>
#include <cstdint>
using namespace ise;
using namespace ise::chip;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
// Deterministic MIDI/automation stress: a fixed timeline rendered in two different
// block partitions, including sample-zero events, duplicate keys, pedal and panic.
void timelineStress(double sr,InstrumentMode mode){
 constexpr unsigned frames=16384;
 Instrument a,b;const ArpSettings arp{mode==InstrumentMode::modern,137,.43,4,2,ArpOrder::upDown};
 a.prepare(sr,mode,arp);b.prepare(sr,mode,arp);
 a.selectPreset(0);b.selectPreset(0);
 std::vector<MidiEvent> events;events.reserve(512);
 std::uint32_t rng=0x1a2b3c4du;
 auto random=[&](){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;};
 for(unsigned i=0;i<frames-512;i+=53){
  const int ch=static_cast<int>(random()%4),note=36+static_cast<int>(random()%49);
  const unsigned action=random()%8;
  switch(action){
   case 0:events.push_back({i,EventType::sustain,ch,0,127});break;
   case 1:events.push_back({i,EventType::sustain,ch,0,0});break;
   case 2:events.push_back({i,EventType::pitchBend,ch,0,static_cast<int>(random()%16384)});break;
   case 3:events.push_back({i,EventType::noteOff,ch,note,0});break;
   case 4:events.push_back({i,EventType::allNotesOff,ch,0,0});break;
   default:events.push_back({i,EventType::noteOn,ch,note,1+static_cast<int>(random()%127)});break;
  }
 }
 for(int ch=0;ch<16;++ch)events.push_back({frames-256,EventType::allSoundOff,ch,0,0});
 std::vector<float> l(frames),r(frames),x(frames),y(frames);
 auto render=[&](Instrument& ins,std::vector<float>& left,std::vector<float>& right,bool irregular){
  std::size_t cursor=0;std::array<MidiEvent,512> local{};
  for(unsigned begin=0;begin<frames;){
   // Controls change at fixed timeline boundaries, not arbitrary host block edges.
   const unsigned section=begin/2048,next=(section+1)*2048;
   if(begin%2048==0){
    auto p=modernPatch(0);p.basic.filterMode=static_cast<FilterMode>(section%5);
    p.basic.cutoff=100+section*1300;p.basic.resonanceQ=.707+section*.2;
    p.basic.vibratoCents=section*7;p.basic.vibratoHz=2+section;
    ins.updateModernLive(p.basic);ins.setTempo(90+section*13);ins.setGain(.35+section*.05);
   }
   const unsigned n=std::min(next-begin,irregular?1u+(begin*17u+73u)%509u:256u);
   unsigned used=0;
   while(cursor<events.size()&&events[cursor].offset<begin+n){
    auto e=events[cursor++];e.offset-=begin;local[used++]=e;
   }
   check(ins.render(std::span<float>(left).subspan(begin,n),std::span<float>(right).subspan(begin,n),std::span<const MidiEvent>(local).first(used)),"stress render");
   begin+=n;
  }
  check(cursor==events.size(),"all events consumed");
 };
 render(a,l,r,false);render(b,x,y,true);
 check(l==x&&r==y,"random timeline exact partition invariance");
 for(unsigned i=0;i<frames;++i)check(std::isfinite(l[i])&&std::isfinite(r[i]),"timeline finite");
 if(mode==InstrumentMode::modern)check(a.activeModernVoices()==0,"timeline panic clears voices");
 a.resetPlayback();std::array<float,257> silenceL{},silenceR{};
 check(a.render(silenceL,silenceR),"reset render");
 for(unsigned i=0;i<silenceL.size();++i)check(std::abs(silenceL[i])<1e-12&&std::abs(silenceR[i])<1e-12,"reset clears output history");
 const std::array invalid{MidiEvent{0,EventType::noteOn,16,60,100}};
 silenceL.fill(.25f);silenceR.fill(-.25f);
 check(!a.render(silenceL,silenceR,invalid),"reject invalid channel");
 for(unsigned i=0;i<silenceL.size();++i)check(silenceL[i]==.25f&&silenceR[i]==-.25f,"reject preserves buffers");
 check(!a.render(silenceL,silenceL),"reject aliased output");
}
int main(){
 for(double sr:{44100.,48000.,96000.,192000.}){
  Instrument a,b; a.prepare(sr,InstrumentMode::modern);b.prepare(sr,InstrumentMode::modern);
  auto p=modernPatch(0);p.wave=ModernWave::sine;p.basic.envelope={.001,.01,1,.05};p.basic.voiceGain=.025;
  a.setModernPatch(p);b.setModernPatch(p);
  std::array<float,512> l{},r{},x{},y{};
  const std::array on{MidiEvent{0,EventType::noteOn,0,81,127}};
  check(a.render(l,r,on)&&b.render(x,y,on),"start");
  for(int i=0;i<12;++i){a.render(l,r);b.render(x,y);}
  check(l==x,"baseline");
  p.basic.filterMode=FilterMode::lowpass;p.basic.cutoff=100;p.basic.resonanceQ=.707;
  a.updateModernLive(p.basic);b.updateModernLive(p.basic);
  for(int i=0;i<16;++i){
   a.render(l,r);
   b.updateModernLive(p.basic);b.render(std::span<float>(x).first(127),std::span<float>(y).first(127));
   b.updateModernLive(p.basic);b.render(std::span<float>(x).subspan(127),std::span<float>(y).subspan(127));
   check(l==x,"repeated target does not reset ramps");
  }
  double filtered=0;for(auto v:l)filtered+=v*v;check(filtered<.00005,"held voice filter attenuates");
  p.basic.filterMode=FilterMode::bypass;a.updateModernLive(p.basic);
  for(int i=0;i<16;++i)a.render(l,r);
  double dry=0;for(auto v:l)dry+=v*v;check(dry>filtered*100,"held voice bypass restores");
  float prev=l.back();
  for(int j=0;j<100;++j){
   p.basic.filterMode=static_cast<FilterMode>(j%5);p.basic.cutoff=j%2?19000:30;p.basic.resonanceQ=j%2?10:.5;
   p.basic.vibratoCents=j%2?200:0;p.basic.vibratoHz=j%2?30:0;
   a.updateModernLive(p.basic);a.render(l,r);
   for(float v:l){check(std::isfinite(v)&&std::abs(v)<1,"finite modulation");check(std::abs(v-prev)<.25,"bounded sample jump for sine stress case");prev=v;}
  }
  check(a.activeModernVoices()==1,"modulation preserves note");
  for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg})timelineStress(sr,mode);
 }
 std::cout<<"Live edit tests passed\n";
}

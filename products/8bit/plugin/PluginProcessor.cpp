#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Instrument.hpp"
#include <atomic>
#include <memory>

namespace {
using namespace ise;
using namespace ise::chip;
using APVTS=juce::AudioProcessorValueTreeState;
enum Param { mode,modernPreset,chipPreset,gain,arpEnabled,bpm,sync,division,octaves,order,gate,paramCount };
constexpr std::array<const char*,paramCount> ids{"mode","modernPreset","chipPreset","gain","arpEnabled","bpm","sync","division","octaves","order","gate"};
APVTS::ParameterLayout layout(){
 APVTS::ParameterLayout p;
 auto choice=[&](Param i,const char* name,juce::StringArray choices,int def){p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ids[i],1},name,choices,def));};
 auto number=[&](Param i,const char* name,float lo,float hi,float step,float def){p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ids[i],1},name,juce::NormalisableRange<float>{lo,hi,step},def));};
 auto flag=[&](Param i,const char* name,bool def){p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ids[i],1},name,def));};
 choice(mode,"Engine",{"Modern","NES NTSC","NES PAL","Game Boy"},0);
 juce::StringArray m,c;for(auto& v:modernPresets)m.add(v.name);for(auto& v:factoryChipPresets)c.add(juce::String::fromUTF8(v.name.data(),static_cast<int>(v.name.size())));
 choice(modernPreset,"Modern preset",m,0);choice(chipPreset,"Chip preset",c,0);
 number(gain,"Output gain",0,1.5f,.001f,1);
 flag(arpEnabled,"Arpeggiator (Modern)",false);number(bpm,"Internal BPM",30,300,.1f,120);flag(sync,"Follow host BPM",true);
 choice(division,"Arp division",{"1/4","1/8","1/16","1/32"},2);
 choice(octaves,"Arp octaves",{"1","2","3"},0);choice(order,"Arp direction",{"Up","Down","Up-down"},0);
 number(gate,"Arp gate",.05f,.99f,.01f,.65f);return p;
}
class Processor final : public juce::AudioProcessor {
 APVTS state{*this,nullptr,"IROHA8BIT_STATE_V1",layout()};
 std::array<std::atomic<float>*,paramCount> params{};
 std::array<Instrument,4> engines{};
 std::array<ModernPatch,modernPresets.size()> patches{};
 std::array<MidiEvent,4096> events{};
 std::atomic<bool> resetRequested{false};
 double sampleRate=48000;
 int active=-1,prevModern=-1,prevChip=-1,prevArp=-1,prevDiv=-1,prevOct=-1,prevOrder=-1;
 float prevGate=-1;
 bool prepared=false;
 float value(Param p)const noexcept{return params[p]->load(std::memory_order_relaxed);}
 int index(Param p,int max)const noexcept{return std::clamp(static_cast<int>(std::lround(finiteOr(value(p),0))),0,max);}
 ArpSettings arp() {
  double tempo=value(bpm);
  if(value(sync)>.5f)if(auto* head=getPlayHead())if(auto pos=head->getPosition())if(auto b=pos->getBpm())tempo=*b;
  return {value(arpEnabled)>.5f,tempo,value(gate),1u<<index(division,3),static_cast<unsigned>(index(octaves,2)+1),static_cast<ArpOrder>(index(order,2))};
 }
 void applyControls(){
  int m=index(mode,3),mp=index(modernPreset,static_cast<int>(patches.size()-1)),cp=index(chipPreset,static_cast<int>(factoryChipPresets.size()-1));
  const int ae=index(arpEnabled,1),di=index(division,3),oc=index(octaves,2),od=index(order,2);const float ga=value(gate);
  const auto settings=arp();
  bool force=resetRequested.exchange(false);
  const bool changed=m!=active||force||(m==0&&(ae!=prevArp||di!=prevDiv||oc!=prevOct||od!=prevOrder||ga!=prevGate));
  auto& engine=engines[static_cast<unsigned>(m)];
  if(changed){
   engine.setGain(0);engine.resetPlayback(settings);active=m;
   if(m==0)engine.setModernPatch(patches[static_cast<unsigned>(mp)]);else engine.selectPreset(static_cast<unsigned>(cp));
  }else if(m==0&&mp!=prevModern)engine.setModernPatch(patches[static_cast<unsigned>(mp)]);
  else if(m!=0&&cp!=prevChip)engine.selectPreset(static_cast<unsigned>(cp));
  engine.setTempo(settings.bpm);engine.setGain(value(gain));
  prevModern=mp;prevChip=cp;prevArp=ae;prevDiv=di;prevOct=oc;prevOrder=od;prevGate=ga;
 }
public:
 Processor():AudioProcessor(BusesProperties().withOutput("Stereo Out",juce::AudioChannelSet::stereo(),true)){
  for(unsigned i=0;i<params.size();++i)params[i]=state.getRawParameterValue(ids[i]);
  for(unsigned i=0;i<patches.size();++i)patches[i]=modernPatch(i);
  setLatencySamples(Instrument::latencySamples);
 }
 const juce::String getName()const override{return "IROHA 8BIT";}
 bool acceptsMidi()const override{return true;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 2.0;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return {};}
 void changeProgramName(int,const juce::String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{return l.getMainInputChannelSet().isDisabled()&&l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
 void prepareToPlay(double sr,int)override{
  sampleRate=sr;
  for(unsigned i=0;i<engines.size();++i)engines[i].prepare(sr,static_cast<InstrumentMode>(i),{},i==3?OutputProfile::dmgApprox:i?OutputProfile::nesFrontLoader:OutputProfile::clean);
  active=-1;prepared=true;setLatencySamples(Instrument::latencySamples);
 }
 void releaseResources()override{prepared=false;}
 void reset()override{resetRequested.store(true);}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)override{
  juce::ScopedNoDenormals guard;buffer.clear();
  const int n=buffer.getNumSamples();
  if(!prepared||buffer.getNumChannels()<2||n<=0){midi.clear();return;}
  applyControls();
  std::size_t used=0;bool overflow=false;
  for(const auto meta:midi){
   if(meta.numBytes<2||meta.samplePosition<0||meta.samplePosition>=n)continue;
   const auto* d=meta.data;const unsigned kind=d[0]&0xf0;
   if(kind!=0x80&&kind!=0x90&&kind!=0xb0&&kind!=0xe0)continue;
   if(meta.numBytes<3||d[1]>127||d[2]>127)continue;
   MidiEvent e{static_cast<std::size_t>(meta.samplePosition),EventType::noteOn,static_cast<int>(d[0]&15),0,0};
   if(kind==0x80||kind==0x90){e.type=kind==0x80?EventType::noteOff:EventType::noteOn;e.note=d[1];e.value=d[2];}
   else if(kind==0xe0){e.type=EventType::pitchBend;e.value=d[1]|(d[2]<<7);}
   else {if(d[1]==64)e.type=EventType::sustain;else if(d[1]==120)e.type=EventType::allSoundOff;else if(d[1]==123)e.type=EventType::allNotesOff;else continue;e.value=d[2];}
   if(used==events.size()){overflow=true;break;}events[used++]=e;
  }
  midi.clear();auto& engine=engines[static_cast<unsigned>(active)];
  if(overflow){resetRequested.store(true);return;}
  if(!engine.render({buffer.getWritePointer(0),static_cast<std::size_t>(n)},{buffer.getWritePointer(1),static_cast<std::size_t>(n)},{events.data(),used})){
   buffer.clear();resetRequested.store(true);
  }
 }
 bool hasEditor()const override{return true;}
 juce::AudioProcessorEditor* createEditor()override{return new juce::GenericAudioProcessorEditor(*this);}
 void getStateInformation(juce::MemoryBlock& dest)override{if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);}
 void setStateInformation(const void* data,int size)override{
  if(size<=0||size>1024*1024)return;
  if(auto xml=getXmlFromBinary(data,size))if(xml->hasTagName(state.state.getType())){
   auto tree=juce::ValueTree::fromXml(*xml);if(tree.isValid()){state.replaceState(tree);resetRequested.store(true);}
  }
 }
};
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}

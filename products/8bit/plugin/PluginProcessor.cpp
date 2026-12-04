#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Instrument.hpp"
#include "Preview.hpp"
#include "Transport.hpp"
#include "Editor.hpp"
#include <atomic>
#include <memory>

namespace {
using namespace ise;
using namespace ise::chip;
using APVTS=juce::AudioProcessorValueTreeState;
enum Param { mode,modernPreset,chipPreset,gain,arpEnabled,bpm,sync,division,octaves,order,gate,editSound,waveShape,duty,attack,decay,sustain,release,glide,pitchEnv,pitchTime,noiseRate,filterMode,cutoff,resonance,vibratoRate,vibratoDepth,shortNoise,paramCount };
constexpr std::array<const char*,paramCount> ids{"mode","modernPreset","chipPreset","gain","arpEnabled","bpm","sync","division","octaves","order","gate","editSound","waveShape","duty","attack","decay","sustain","release","glide","pitchEnv","pitchTime","noiseRate","filterMode","cutoff","resonance","vibratoRate","vibratoDepth","shortNoise"};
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
 number(gate,"Arp gate",.05f,.99f,.01f,.65f);
 flag(editSound,"Edit sound (Modern)",false);
 choice(waveShape,"Wave",{"Pulse","Triangle","Saw","Sine","Custom","Noise"},0);
 number(duty,"Pulse duty",.01f,.99f,.001f,.5f);
 number(attack,"Attack (s)",.001f,2,.001f,.003f);
 number(decay,"Decay (s)",.001f,2,.001f,.12f);
 number(sustain,"Sustain",0,1,.001f,.8f);
 number(release,"Release (s)",.002f,2,.001f,.07f);
 number(glide,"Glide (s)",0,2,.001f,0);
 number(pitchEnv,"Pitch envelope (st)",-48,48,.1f,0);
 number(pitchTime,"Pitch time (s)",0,2,.001f,.08f);
 number(noiseRate,"Noise rate (Hz)",100,22000,1,8000);
 choice(filterMode,"Filter",{"Off","Low pass","High pass","Band pass","Notch"},0);
 p.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ids[cutoff],1},"Cutoff (Hz)",juce::NormalisableRange<float>{20,20000,1,.3f},1000));
 number(resonance,"Resonance (Q)",.5f,10,.001f,.707f);
 number(vibratoRate,"Vibrato rate (Hz)",0,30,.01f,5);
 number(vibratoDepth,"Vibrato depth (cent)",0,200,.1f,0);
 flag(shortNoise,"Short noise",false);
 for(unsigned i=0;i<32;++i){auto id="wavePoint"+juce::String(i);
  int initial=static_cast<int>(std::lround(7.5+7*std::sin(2*std::numbers::pi*i/32)));
  p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{id,1},"Wave point "+juce::String(i+1),0,15,initial));}
 return p;
}
class Processor final : public juce::AudioProcessor {
 APVTS state{*this,nullptr,"IROHA8BIT_STATE_V1",layout()};
 std::array<std::atomic<float>*,paramCount> params{};
 ParameterTransaction transactions_;
 std::array<float,paramCount+32> snapshot_{};
 std::atomic<std::uint64_t> restoreSerial_{0};
 std::uint64_t capturedRestore_=0,appliedRestore_=0;
 void captureParameters() noexcept {
  std::uint64_t serial=0;
  if(transactions_.capture(snapshot_,[&](std::size_t i){
   if(i==0)serial=restoreSerial_.load();
   return i<paramCount?params[i]->load():waveParams[i-paramCount]->load();
  }))capturedRestore_=serial;
 }
 std::array<Instrument,4> engines{};
 std::array<ModernPatch,modernPresets.size()> patches{};
 std::array<MidiEvent,4096> events{};
 std::array<std::atomic<float>*,32> waveParams{};
 std::array<unsigned,32> lastWave{};
 std::array<Wave32,32> waveBasis{};
 Wave32 editedWave{};
 bool waveReady=false;
 ModernPatch soundPatch(int preset){
  auto p=patches[static_cast<unsigned>(preset)];
  if(value(editSound)<.5f)return p;
  p.basic.voiceGain=.025; // manual sound is not a calibrated factory preset
  p.wave=static_cast<ModernWave>(index(waveShape,5));p.basic.duty=value(duty);
  p.basic.envelope={value(attack),value(decay),value(sustain),value(release)};
  p.glideSeconds=value(glide);p.pitchSemitones=value(pitchEnv);p.pitchSeconds=value(pitchTime);p.noiseHz=value(noiseRate);
  p.basic.filterMode=static_cast<FilterMode>(index(filterMode,4));
  p.basic.cutoff=value(cutoff);p.basic.resonanceQ=value(resonance);
  p.basic.vibratoHz=value(vibratoRate);p.basic.vibratoCents=value(vibratoDepth);p.shortNoise=value(shortNoise)>.5f;
  if(p.wave==ModernWave::custom){
   std::array<unsigned,32> current{};
   for(unsigned i=0;i<32;++i)current[i]=static_cast<unsigned>(std::clamp(std::lround(finiteOr(snapshot_[paramCount+i],0)),0l,15l));
   if(!waveReady||current!=lastWave){
    editedWave={};
    for(unsigned i=0;i<32;++i)for(unsigned k=1;k<16;++k){
     editedWave.cosine[k]+=current[i]*waveBasis[i].cosine[k];
     editedWave.sine[k]+=current[i]*waveBasis[i].sine[k];
    }
    lastWave=current;waveReady=true;
   }
   p.custom=editedWave;
  }
  return p;
 }
 std::atomic<bool> resetRequested{false};
 std::atomic<unsigned> auditionMask{0};
 std::atomic<float> peakLeft{0},peakRight{0};
 std::unique_ptr<Preview> preview_=std::make_unique<Preview>();
 double sampleRate=48000;
 TransportTracker transport_;
 int active=-1,prevChip=-1,prevArp=-1,prevDiv=-1,prevOct=-1,prevOrder=-1;
 float prevGate=-1;
 bool prepared=false;
 float value(Param p)const noexcept{return snapshot_[p];}
 int index(Param p,int max)const noexcept{return std::clamp(static_cast<int>(std::lround(finiteOr(value(p),0))),0,max);}
 HostPosition readHost(){
  HostPosition p;p.bpm=value(bpm);
  if(auto* head=getPlayHead())if(auto pos=head->getPosition()){
   p.known=true;p.playing=pos->getIsPlaying();
   if(auto tempo=pos->getBpm()){p.bpm=*tempo;if(auto q=pos->getPpqPosition()){p.hasPpq=true;p.ppq=*q;}}
   if(auto samples=pos->getTimeInSamples()){p.hasSamples=true;p.samples=*samples;}
  }
  return p;
 }
 ArpSettings arp(const HostPosition& host) {
  const double tempo=value(sync)>.5f?finiteOr(host.bpm,value(bpm)):value(bpm);
  return {value(arpEnabled)>.5f,tempo,value(gate),1u<<index(division,3),static_cast<unsigned>(index(octaves,2)+1),static_cast<ArpOrder>(index(order,2))};
 }
 void applyControls(unsigned frames){
  captureParameters();
  int m=index(mode,3),mp=index(modernPreset,static_cast<int>(patches.size()-1)),cp=index(chipPreset,static_cast<int>(factoryChipPresets.size()-1));
  const int ae=index(arpEnabled,1),di=index(division,3),oc=index(octaves,2),od=index(order,2);const float ga=value(gate);
  const auto host=readHost();const auto settings=arp(host);
  const auto timing=transport_.update(m==0&&settings.enabled&&value(sync)>.5f,host,frames,sampleRate);
  const bool restored=capturedRestore_!=appliedRestore_;
  appliedRestore_=capturedRestore_;
  bool force=resetRequested.exchange(false)||restored;
  const bool changed=m!=active||force||timing.reset||(m==0&&(ae!=prevArp||di!=prevDiv||oc!=prevOct||od!=prevOrder||ga!=prevGate));
  auto& engine=engines[static_cast<unsigned>(m)];
  if(changed){
   engine.setGain(0);engine.resetPlayback(settings);active=m;
   if(m!=0)engine.selectPreset(static_cast<unsigned>(cp));
  }else if(m!=0&&cp!=prevChip)engine.selectPreset(static_cast<unsigned>(cp));
  const auto p=m==0?soundPatch(mp):ModernPatch{};
  if(m==0){
   engine.setModernPatch(p);
   if(value(editSound)>.5f)engine.updateModernLive(p.basic);
  }
  preview_->configure(static_cast<unsigned>(m),static_cast<unsigned>(cp),p,value(editSound)>.5f,value(gain),force);
  engine.setTempo(settings.bpm);engine.setHostGrid(timing.grid,timing.ppq);engine.setGain(value(gain));
  prevChip=cp;prevArp=ae;prevDiv=di;prevOct=oc;prevOrder=od;prevGate=ga;
 }
public:
 Processor():AudioProcessor(BusesProperties().withOutput("Stereo Out",juce::AudioChannelSet::stereo(),true)){
  for(unsigned i=0;i<params.size();++i)params[i]=state.getRawParameterValue(ids[i]);
  for(unsigned i=0;i<patches.size();++i)patches[i]=modernPatch(i);
  for(unsigned i=0;i<32;++i){
   waveParams[i]=state.getRawParameterValue("wavePoint"+juce::String(i));
   for(unsigned k=1;k<16;++k){const double a=2*std::numbers::pi*k*i/32;waveBasis[i].cosine[k]=std::cos(a)/120;waveBasis[i].sine[k]=std::sin(a)/120;}
  }
  captureParameters();setLatencySamples(Instrument::latencySamples);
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
  sampleRate=sr;transport_.reset();
  for(unsigned i=0;i<engines.size();++i)engines[i].prepare(sr,static_cast<InstrumentMode>(i),{},i==3?OutputProfile::dmgApprox:i?OutputProfile::nesFrontLoader:OutputProfile::clean);
  preview_->prepare(sr);active=-1;peakLeft.store(0);peakRight.store(0);prepared=true;setLatencySamples(Instrument::latencySamples);
 }
 void releaseResources()override{prepared=false;}
 void reset()override{resetRequested.store(true);}
 void processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi)override{
  juce::ScopedNoDenormals guard;buffer.clear();
  const int n=buffer.getNumSamples();
  if(!prepared||buffer.getNumChannels()<2||n<=0){midi.clear();peakLeft.store(0);peakRight.store(0);return;}
  applyControls(static_cast<unsigned>(n));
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
  if(overflow){resetRequested.store(true);peakLeft.store(0);peakRight.store(0);return;}
  if(!engine.render({buffer.getWritePointer(0),static_cast<std::size_t>(n)},{buffer.getWritePointer(1),static_cast<std::size_t>(n)},{events.data(),used})){
   buffer.clear();resetRequested.store(true);
  }else{
   preview_->mix({buffer.getWritePointer(0),static_cast<std::size_t>(n)},{buffer.getWritePointer(1),static_cast<std::size_t>(n)},auditionMask.load(std::memory_order_relaxed));
  }
  peakLeft.store(buffer.getMagnitude(0,0,n),std::memory_order_relaxed);
  peakRight.store(buffer.getMagnitude(1,0,n),std::memory_order_relaxed);
 }
 bool hasEditor()const override{return true;}
 juce::AudioProcessorEditor* createEditor()override{return new iroha::Editor(*this,state,transactions_,auditionMask,peakLeft,peakRight);}
 void getStateInformation(juce::MemoryBlock& dest)override{if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);}
 void setStateInformation(const void* data,int size)override{
  if(size<=0||size>1024*1024)return;
  if(auto xml=getXmlFromBinary(data,size))if(xml->hasTagName(state.state.getType())){
   auto tree=juce::ValueTree::fromXml(*xml);if(tree.isValid()){ParameterTransaction::Scope transaction(transactions_);state.replaceState(tree);restoreSerial_.fetch_add(1);}
  }
 }
};
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
#include <atomic>
#include <cstdlib>
#include "ModernVoice.hpp"
#include "ParameterSnapshot.hpp"
#include <charconv>
#include <string>
namespace iroha {
class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
 using State=juce::AudioProcessorValueTreeState;
 State& state_;
 ise::ParameterTransaction& transactions_;
 std::atomic<unsigned>& audition_;
 std::atomic<float>& peakL_;std::atomic<float>& peakR_;
 std::array<juce::TextButton,13> keys_;
 juce::TextButton save_{"Save preset"},load_{"Load preset"};
 std::unique_ptr<juce::FileChooser> chooser_;
 float displayL_=0,displayR_=0;
 int messageTicks_=0;
 void message(const juce::String& s){status_.setText(s,juce::dontSendNotification);messageTicks_=48;}
 void savePreset(const juce::File& file){
  juce::XmlElement xml("IROHA8BIT_PRESET_V2");
  for(const auto* id:{"modernPreset","chipPreset"}){
   if(auto* p=dynamic_cast<juce::AudioParameterChoice*>(state_.getParameter(id)))
    xml.setAttribute(juce::String(id)+"Name",p->getCurrentChoiceName());
  }
  for(auto* raw:getAudioProcessor()->getParameters()){
   if(auto* p=dynamic_cast<juce::RangedAudioParameter*>(raw))
    xml.setAttribute(p->paramID,static_cast<double>(p->convertFrom0to1(p->getValue())));
  }
  message(file.withFileExtension("iroha8bit").replaceWithText(xml.toString())?"Preset saved":"Could not save preset");
 }
 void loadPreset(const juce::File& file){
  if(!file.existsAsFile()||file.getSize()>65536){message("Invalid preset file");return;}
  auto xml=juce::parseXML(file);
  if(!xml||(!xml->hasTagName("IROHA8BIT_PRESET_V1")&&!xml->hasTagName("IROHA8BIT_PRESET_V2"))){message("Unsupported preset format");return;}
  std::vector<std::pair<juce::RangedAudioParameter*,float>> values;
  for(auto* raw:getAudioProcessor()->getParameters()){
   if(auto* p=dynamic_cast<juce::RangedAudioParameter*>(raw)){
    if(!xml->hasAttribute(p->paramID)){message("Preset parameter missing");return;}
    const auto s=xml->getStringAttribute(p->paramID).toStdString();
    double v=0;const auto result=std::from_chars(s.data(),s.data()+s.size(),v);
    const auto range=p->getNormalisableRange();
    if(result.ec!=std::errc{}||result.ptr!=s.data()+s.size()||!std::isfinite(v)){message("Invalid preset value");return;}
    if(xml->hasTagName("IROHA8BIT_PRESET_V2")&&(p->paramID=="modernPreset"||p->paramID=="chipPreset")){
     auto* choice=dynamic_cast<juce::AudioParameterChoice*>(p);
     const int found=choice?choice->choices.indexOf(xml->getStringAttribute(p->paramID+"Name")):-1;
     if(found<0){message("Factory preset unavailable");return;}
     v=found;
    }
    if(v<range.start-1e-6||v>range.end+1e-6){message("Invalid preset value");return;}
    values.emplace_back(p,p->convertTo0to1(static_cast<float>(v)));
   }
  }
  ise::ParameterTransaction::Scope transaction(transactions_);
  for(auto [p,v]:values){p->beginChangeGesture();p->setValueNotifyingHost(v);p->endChangeGesture();}
  message("Preset loaded");
 }
 void chooseFile(bool save){
  if(chooser_)return;
  chooser_=std::make_unique<juce::FileChooser>(save?"Save IROHA 8BIT preset":"Load IROHA 8BIT preset",juce::File{},"*.iroha8bit");
  const auto flags=save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<Editor> self(this);
  chooser_->launchAsync(flags,[self,save](const juce::FileChooser& fc){
   if(self==nullptr)return;
   const auto file=fc.getResult();
   if(file!=juce::File{}){if(save)self->savePreset(file);else self->loadPreset(file);}
   juce::MessageManager::callAsync([self]{if(self!=nullptr)self->chooser_.reset();});
  });
 }
 static constexpr auto ink=0xff47536a, cream=0xfff7f3ed, blue=0xffb9ddf3, pink=0xffedc8dc;
 struct Choice {juce::Label label;juce::ComboBox control;std::unique_ptr<State::ComboBoxAttachment> attachment;};
 struct Knob {juce::Label label;juce::Slider control;std::unique_ptr<State::SliderAttachment> attachment;};
 struct Toggle {juce::ToggleButton control;std::unique_ptr<State::ButtonAttachment> attachment;};
 std::array<Choice,8> choices_;
 std::array<Knob,16> knobs_;
 std::array<Toggle,4> toggles_;
 std::array<juce::Slider,32> points_;
 std::array<std::unique_ptr<State::SliderAttachment>,32> pointAttachments_;
 juce::Label status_;
 juce::TextButton prev_{"<"},next_{">"},copy_{"Edit selected preset"},sine_{"Sine"},pulse_{"Pulse"},tri_{"Triangle"};
 void setParam(const juce::String& id,float v){
  if(auto* p=state_.getParameter(id)){
   const float norm=p->convertTo0to1(v);
   if(std::abs(p->getValue()-norm)<1e-7f)return;
   p->beginChangeGesture();p->setValueNotifyingHost(norm);p->endChangeGesture();
  }
 }
 void loadPoints(const std::array<unsigned,32>& data){for(unsigned i=0;i<data.size();++i)setParam("wavePoint"+juce::String(i),static_cast<float>(data[i]));}
 void stepPreset(int delta){
  ise::ParameterTransaction::Scope transaction(transactions_);
  const bool modern=state_.getRawParameterValue("mode")->load()<.5f;
  const char* id=modern?"modernPreset":"chipPreset";
  if(auto* p=dynamic_cast<juce::AudioParameterChoice*>(state_.getParameter(id))){
   const int n=p->choices.size();if(n>0){setParam(id,static_cast<float>((p->getIndex()+delta+n)%n));if(modern)setParam("editSound",0);}
  }
 }
 void copyPreset(){
  ise::ParameterTransaction::Scope transaction(transactions_);
  using namespace ise::chip;
  const auto i=static_cast<unsigned>(std::clamp(static_cast<int>(state_.getRawParameterValue("modernPreset")->load()),0,static_cast<int>(modernPresets.size()-1)));
  const auto p=modernPatch(i);
  setParam("waveShape",static_cast<float>(p.wave));setParam("duty",static_cast<float>(p.basic.duty));
  setParam("attack",static_cast<float>(p.basic.envelope.attack));setParam("decay",static_cast<float>(p.basic.envelope.decay));
  setParam("sustain",static_cast<float>(p.basic.envelope.sustain));setParam("release",static_cast<float>(p.basic.envelope.release));
  setParam("glide",static_cast<float>(p.glideSeconds));setParam("pitchEnv",static_cast<float>(p.pitchSemitones));
  setParam("pitchTime",static_cast<float>(p.pitchSeconds));setParam("noiseRate",static_cast<float>(p.noiseHz));
  setParam("filterMode",static_cast<float>(p.basic.filterMode));setParam("cutoff",static_cast<float>(p.basic.cutoff));
  setParam("resonance",static_cast<float>(p.basic.resonanceQ));setParam("vibratoRate",static_cast<float>(p.basic.vibratoHz));
  setParam("vibratoDepth",static_cast<float>(p.basic.vibratoCents));setParam("shortNoise",p.shortNoise?1.f:0.f);
  loadPoints(factoryWavePoints(i));setParam("editSound",1);
 }
 void waveTemplate(unsigned type){
  ise::ParameterTransaction::Scope transaction(transactions_);
  std::array<unsigned,32> data{};
  for(unsigned i=0;i<data.size();++i){
   const double t=i/32.;
   const double y=type==0?std::sin(2*std::numbers::pi*t):type==1?(i<16?1.:-1.):1-4*std::abs(t-.5);
   data[i]=static_cast<unsigned>(std::lround(7.5*(1+y)));
  }loadPoints(data);
 }
 void styleButton(juce::TextButton& b){
  b.setColour(juce::TextButton::buttonColourId,juce::Colour(blue));
  b.setColour(juce::TextButton::buttonOnColourId,juce::Colour(pink));
  b.setColour(juce::TextButton::textColourOffId,textColour());addAndMakeVisible(b);
 }
 juce::Colour textColour()const{return juce::Colour(ink);}
 void label(juce::Label& l,const char* name){
  l.setText(name,juce::dontSendNotification);l.setJustificationType(juce::Justification::centred);
  l.setColour(juce::Label::textColourId,textColour());addAndMakeVisible(l);
 }
 void choice(unsigned i,const char* id,const char* name){
  auto& c=choices_[i];label(c.label,name);auto* p=dynamic_cast<juce::AudioParameterChoice*>(state_.getParameter(id));
  if(p)for(int n=0;n<p->choices.size();++n){
   if(i==1){
    static constexpr const char* groups[]{"Original bank","Leads","Bass","Plucks","Pads","Keys","SFX","Drums","Textures"};
    if(n==0)c.control.addSectionHeading(groups[0]);
    else if(n>=16&&(n-16)%10==0&&(n-16)/10<8)c.control.addSectionHeading(groups[1+(n-16)/10]);
   }c.control.addItem(p->choices[n],n+1);
  }
  c.control.setColour(juce::ComboBox::backgroundColourId,juce::Colours::white);
  c.control.setColour(juce::ComboBox::textColourId,textColour());
  c.control.setColour(juce::ComboBox::arrowColourId,textColour());
  c.control.setColour(juce::ComboBox::outlineColourId,juce::Colour(0xffdad3d7));
  addAndMakeVisible(c.control);c.attachment=std::make_unique<State::ComboBoxAttachment>(state_,id,c.control);
 }
 void knob(unsigned i,const char* id,const char* name){
  auto& k=knobs_[i];label(k.label,name);k.control.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
  k.control.setTextBoxStyle(juce::Slider::TextBoxBelow,false,62,18);
  k.control.setColour(juce::Slider::rotarySliderFillColourId,juce::Colour(i%2?pink:blue));
  k.control.setColour(juce::Slider::rotarySliderOutlineColourId,juce::Colour(0xffddd5da));
  k.control.setColour(juce::Slider::thumbColourId,textColour());
  k.control.setColour(juce::Slider::textBoxTextColourId,textColour());
  k.control.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
  addAndMakeVisible(k.control);k.attachment=std::make_unique<State::SliderAttachment>(state_,id,k.control);
 }
 void toggle(unsigned i,const char* id,const char* name){
  auto& t=toggles_[i];t.control.setButtonText(name);t.control.setColour(juce::ToggleButton::textColourId,textColour());
  t.control.setColour(juce::ToggleButton::tickColourId,textColour());t.control.setColour(juce::ToggleButton::tickDisabledColourId,juce::Colour(0xffaaa3ac));
  addAndMakeVisible(t.control);t.attachment=std::make_unique<State::ButtonAttachment>(state_,id,t.control);
 }
 void timerCallback()override{
  const bool modern=state_.getRawParameterValue("mode")->load()<.5f;
  const bool edit=modern&&state_.getRawParameterValue("editSound")->load()>.5f;
  choices_[1].control.setEnabled(modern);choices_[2].control.setEnabled(!modern);
  toggles_[0].control.setEnabled(modern);toggles_[1].control.setEnabled(modern);toggles_[2].control.setEnabled(modern);
  choices_[3].control.setEnabled(edit);
  choices_[4].control.setEnabled(modern);choices_[5].control.setEnabled(modern);
  for(unsigned i=1;i<10;++i)knobs_[i].control.setEnabled(edit);
  knobs_[10].control.setEnabled(modern);knobs_[11].control.setEnabled(modern);
  const bool custom=edit&&state_.getRawParameterValue("waveShape")->load()>3.5f&&state_.getRawParameterValue("waveShape")->load()<4.5f;
  for(auto& p:points_)p.setEnabled(custom);
  choices_[6].control.setEnabled(modern);choices_[7].control.setEnabled(edit);
  for(unsigned i=12;i<16;++i)knobs_[i].control.setEnabled(edit);
  toggles_[3].control.setEnabled(edit);
  copy_.setEnabled(modern);sine_.setEnabled(custom);pulse_.setEnabled(custom);tri_.setEnabled(custom);
  displayL_=std::max(peakL_.load(std::memory_order_relaxed),displayL_*.78f);
  displayR_=std::max(peakR_.load(std::memory_order_relaxed),displayR_*.78f);
  repaint(550,150,270,45);
  if(messageTicks_>0){--messageTicks_;return;}
  status_.setText(modern?(edit?"EDIT MODE | Filter / vibrato live; other controls on new notes":"PRESET MODE | Enable Edit Sound to customise"):"CHIP MODE | MIDI CH 1/2 pulse, 3 wave, 4/10 noise",juce::dontSendNotification);
 }
public:
 Editor(juce::AudioProcessor& proc,State& state,ise::ParameterTransaction& transactions,std::atomic<unsigned>& audition,std::atomic<float>& left,std::atomic<float>& right)
  :AudioProcessorEditor(proc),state_(state),transactions_(transactions),audition_(audition),peakL_(left),peakR_(right){
  choice(0,"mode","ENGINE");choice(1,"modernPreset","MODERN PRESET");choice(2,"chipPreset","CHIP PRESET");
  choice(3,"waveShape","WAVE");choice(4,"division","ARP RATE");choice(5,"order","ARP ORDER");choice(6,"octaves","ARP OCTAVES");choice(7,"filterMode","FILTER");
  knob(0,"gain","VOLUME");knob(1,"duty","DUTY");knob(2,"attack","ATTACK");knob(3,"decay","DECAY");
  knob(4,"sustain","SUSTAIN");knob(5,"release","RELEASE");knob(6,"glide","GLIDE");
  knob(7,"pitchEnv","PITCH ENV");knob(8,"pitchTime","PITCH TIME");knob(9,"noiseRate","NOISE RATE");
  knob(10,"bpm","BPM");knob(11,"gate","ARP GATE");knob(12,"cutoff","CUTOFF");knob(13,"resonance","RES Q");knob(14,"vibratoRate","VIB RATE");knob(15,"vibratoDepth","VIB DEPTH");
  toggle(0,"editSound","Edit Sound");toggle(1,"arpEnabled","Arpeggiator");toggle(2,"sync","Follow host BPM");toggle(3,"shortNoise","Short noise");
  for(auto* b:{&prev_,&next_,&copy_,&sine_,&pulse_,&tri_})styleButton(*b);
  prev_.onClick=[this]{stepPreset(-1);};next_.onClick=[this]{stepPreset(1);};copy_.onClick=[this]{copyPreset();};
  sine_.onClick=[this]{waveTemplate(0);};pulse_.onClick=[this]{waveTemplate(1);};tri_.onClick=[this]{waveTemplate(2);};
  for(unsigned i=0;i<points_.size();++i){auto& s=points_[i];s.setSliderStyle(juce::Slider::LinearVertical);s.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
   s.setColour(juce::Slider::trackColourId,juce::Colour(blue));s.setColour(juce::Slider::thumbColourId,juce::Colour(ink));s.setTooltip("Wave point "+juce::String(i+1));
   addAndMakeVisible(s);pointAttachments_[i]=std::make_unique<State::SliderAttachment>(state_,"wavePoint"+juce::String(i),s);}
  styleButton(save_);styleButton(load_);save_.onClick=[this]{chooseFile(true);};load_.onClick=[this]{chooseFile(false);};
  static constexpr const char* names[]{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B","C"};
  for(unsigned k=0;k<keys_.size();++k){
   auto& b=keys_[k];b.setButtonText(names[k]);styleButton(b);
   b.setColour(juce::TextButton::buttonColourId,juce::String(names[k]).containsChar('#')?juce::Colour(0xffccd5e2):juce::Colours::white);
   b.onStateChange=[this,k]{if(keys_[k].isDown())audition_.fetch_or(1u<<k,std::memory_order_relaxed);else audition_.fetch_and(~(1u<<k),std::memory_order_relaxed);};
  }
  label(status_,"");status_.setJustificationType(juce::Justification::centredLeft);
  setSize(840,720);timerCallback();startTimerHz(12);
 }
 ~Editor()override{stopTimer();audition_.store(0,std::memory_order_relaxed);chooser_.reset();}
 void paint(juce::Graphics& g)override{
  g.fillAll(juce::Colour(cream));g.setColour(textColour());g.setFont(juce::FontOptions(29.0f,juce::Font::bold));
  g.drawText("IROHA 8BIT",20,8,350,42,juce::Justification::centredLeft);
  g.setFont(juce::FontOptions(12.0f));g.drawText("STUDIO IROHA  /  ALPHA",580,12,240,30,juce::Justification::centredRight);
  g.setColour(juce::Colour(0xffe2edf4));g.fillRoundedRectangle(16,475,808,134,10);
  g.setColour(textColour());g.drawText("CUSTOM WAVE  /  32 x 4 BIT",27,480,400,20,juce::Justification::centredLeft);
  auto meter=[&](float peak,int y,const char* name){
   const auto db=20.f*std::log10(std::max(peak,.001f));const float n=std::clamp((db+60)/60,0.f,1.f);
   g.setColour(textColour());g.drawText(name,552,y,18,12,juce::Justification::centredLeft);
   g.setColour(juce::Colour(0xffddd5da));g.fillRoundedRectangle(574.f,static_cast<float>(y),220.f,10.f,3.f);
   g.setColour(peak>=1?juce::Colour(0xffdf7777):juce::Colour(0xff79b8a7));g.fillRoundedRectangle(574.f,static_cast<float>(y),220.f*n,10.f,3.f);
  };meter(displayL_,160,"L");meter(displayR_,176,"R");
  g.setColour(textColour());g.drawText("AUDITION  /  C4 - C5",20,612,500,18,juce::Justification::centredLeft);
 }
 void resized()override{
  for(unsigned i=0;i<choices_.size();++i){int x=16+static_cast<int>(i%4)*204,y=56+static_cast<int>(i/4)*51;
   choices_[i].label.setBounds(x,y,196,17);choices_[i].control.setBounds(x,y+18,196,27);}
  prev_.setBounds(18,160,36,26);next_.setBounds(58,160,36,26);copy_.setBounds(102,160,180,26);
  for(unsigned i=0;i<toggles_.size();++i)toggles_[i].control.setBounds(18+static_cast<int>(i)*203,193,198,25);
  for(unsigned i=0;i<knobs_.size();++i){int x=16+static_cast<int>(i%8)*101,y=224+static_cast<int>(i/8)*121;
   knobs_[i].label.setBounds(x,y,100,19);knobs_[i].control.setBounds(x,y+20,100,94);}
  sine_.setBounds(570,479,72,24);pulse_.setBounds(646,479,72,24);tri_.setBounds(722,479,92,24);
  for(unsigned i=0;i<points_.size();++i)points_[i].setBounds(23+static_cast<int>(i)*25,510,23,92);
  save_.setBounds(291,160,112,26);load_.setBounds(411,160,112,26);
  for(unsigned k=0;k<keys_.size();++k)keys_[k].setBounds(20+static_cast<int>(k)*61,633,59,46);
  status_.setBounds(20,687,800,24);
 }
};
}

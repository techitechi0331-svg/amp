#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
namespace iroha {
class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
 using State=juce::AudioProcessorValueTreeState;
 State& state_;
 static constexpr auto ink=0xff47536a, cream=0xfff7f3ed, blue=0xffb9ddf3, pink=0xffedc8dc;
 struct Choice {juce::Label label;juce::ComboBox control;std::unique_ptr<State::ComboBoxAttachment> attachment;};
 struct Knob {juce::Label label;juce::Slider control;std::unique_ptr<State::SliderAttachment> attachment;};
 struct Toggle {juce::ToggleButton control;std::unique_ptr<State::ButtonAttachment> attachment;};
 std::array<Choice,6> choices_;
 std::array<Knob,12> knobs_;
 std::array<Toggle,3> toggles_;
 std::array<juce::Slider,32> points_;
 std::array<std::unique_ptr<State::SliderAttachment>,32> pointAttachments_;
 juce::Label status_;
 juce::Colour textColour()const{return juce::Colour(ink);}
 void label(juce::Label& l,const char* name){
  l.setText(name,juce::dontSendNotification);l.setJustificationType(juce::Justification::centred);
  l.setColour(juce::Label::textColourId,textColour());addAndMakeVisible(l);
 }
 void choice(unsigned i,const char* id,const char* name){
  auto& c=choices_[i];label(c.label,name);auto* p=dynamic_cast<juce::AudioParameterChoice*>(state_.getParameter(id));
  if(p)for(int n=0;n<p->choices.size();++n)c.control.addItem(p->choices[n],n+1);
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
  status_.setText(modern?(edit?"EDIT MODE | Settings apply to new notes":"PRESET MODE | Enable Edit Sound to customise"):"CHIP MODE | MIDI CH 1/2 pulse, 3 wave, 4/10 noise",juce::dontSendNotification);
 }
public:
 Editor(juce::AudioProcessor& proc,State& state):AudioProcessorEditor(proc),state_(state){
  choice(0,"mode","ENGINE");choice(1,"modernPreset","MODERN PRESET");choice(2,"chipPreset","CHIP PRESET");
  choice(3,"waveShape","WAVE");choice(4,"division","ARP RATE");choice(5,"order","ARP ORDER");
  knob(0,"gain","VOLUME");knob(1,"duty","DUTY");knob(2,"attack","ATTACK");knob(3,"decay","DECAY");
  knob(4,"sustain","SUSTAIN");knob(5,"release","RELEASE");knob(6,"glide","GLIDE");
  knob(7,"pitchEnv","PITCH ENV");knob(8,"pitchTime","PITCH TIME");knob(9,"noiseRate","NOISE RATE");
  knob(10,"bpm","BPM");knob(11,"gate","ARP GATE");
  toggle(0,"editSound","Edit Sound");toggle(1,"arpEnabled","Arpeggiator");toggle(2,"sync","Follow host BPM");
  for(unsigned i=0;i<points_.size();++i){auto& s=points_[i];s.setSliderStyle(juce::Slider::LinearVertical);s.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
   s.setColour(juce::Slider::trackColourId,juce::Colour(blue));s.setColour(juce::Slider::thumbColourId,juce::Colour(ink));s.setTooltip("Wave point "+juce::String(i+1));
   addAndMakeVisible(s);pointAttachments_[i]=std::make_unique<State::SliderAttachment>(state_,"wavePoint"+juce::String(i),s);}
  label(status_,"");status_.setJustificationType(juce::Justification::centredLeft);
  setSize(780,490);timerCallback();startTimerHz(12);
 }
 ~Editor()override{stopTimer();}
 void paint(juce::Graphics& g)override{
  g.fillAll(juce::Colour(cream));g.setColour(textColour());g.setFont(juce::FontOptions(29.0f,juce::Font::bold));
  g.drawText("IROHA 8BIT",20,8,350,42,juce::Justification::centredLeft);
  g.setFont(juce::FontOptions(12.0f));g.drawText("STUDIO IROHA  /  ALPHA",520,12,240,30,juce::Justification::centredRight);
  g.setColour(juce::Colour(0xffe2edf4));g.fillRoundedRectangle(16,313,748,130,10);
  g.setColour(textColour());g.drawText("CUSTOM WAVE  /  32 x 4 BIT",27,318,400,20,juce::Justification::centredLeft);
 }
 void resized()override{
  for(unsigned i=0;i<choices_.size();++i){int x=16+static_cast<int>(i%3)*252,y=56+static_cast<int>(i/3)*51;
   choices_[i].label.setBounds(x,y,244,17);choices_[i].control.setBounds(x,y+18,244,27);}
  for(unsigned i=0;i<toggles_.size();++i)toggles_[i].control.setBounds(20+static_cast<int>(i)*250,159,230,25);
  for(unsigned i=0;i<knobs_.size();++i){int x=16+static_cast<int>(i%12)*62;
   knobs_[i].label.setBounds(x,190,62,19);knobs_[i].control.setBounds(x,210,62,94);}
  for(unsigned i=0;i<points_.size();++i)points_[i].setBounds(26+static_cast<int>(i)*22,343,20,92);
  status_.setBounds(20,451,740,24);
 }
};
}

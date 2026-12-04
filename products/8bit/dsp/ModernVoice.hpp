#pragma once
#include "Synth.hpp"
namespace ise::chip {
enum class ModernWave { pulse,triangle,saw,sine,custom,noise };
struct Wave32 {
 std::array<double,16> cosine{},sine{};
 // User wave is 32 points, 0..15. DC removed; Nyquist bin omitted intentionally.
 static Wave32 from(const std::array<unsigned,32>& points) noexcept {
  Wave32 t;for(unsigned k=1;k<16;++k)for(unsigned i=0;i<32;++i){
   const double x=std::min(points[i],15u)/7.5-1;
   const double a=2*std::numbers::pi*k*i/32;
   t.cosine[k]+=x*std::cos(a)/16;t.sine[k]+=x*std::sin(a)/16;
  }return t;
 }
 double next(double phase,double dt)const noexcept {
  const double c=std::cos(2*std::numbers::pi*phase),s=std::sin(2*std::numbers::pi*phase);
  double x=c,y=s,out=0;
  for(unsigned k=1;k<16;++k){
   const double w=std::clamp((.49-k*dt)/.04,0.,1.);
   if(w==0)break;
   out+=w*(cosine[k]*x+sine[k]*y);
   const double z=x*c-y*s;y=x*s+y*c;x=z;
  }return out;
 }
};
struct ModernPatch {
 Patch basic{};
 ModernWave wave=ModernWave::pulse;
 Wave32 custom{};
 double glideSeconds=0,pitchSemitones=0,pitchSeconds=.08,noiseHz=8000;
 bool shortNoise=false;
};
class ModernVoice {
 Oscillator osc_;Envelope env_;StateVariableFilter filter_;Noise15 noise_;
 ModernPatch p_{};LinearRamp glide_,pitch_;
 double sr_=48000,phase_=0,lfo_=0,noisePhase_=0,noiseValue_=0,gain_=0;
public:
 void prepare(double sr) noexcept {sr_=std::clamp(finiteOr(sr,48000),8000.,384000.);osc_.prepare(sr_);env_.prepare(sr_);filter_.prepare(sr_);}
 void start(int note,int velocity,const ModernPatch& p,int previous) noexcept {
  p_=p;gain_=std::clamp(finiteOr(p.basic.voiceGain,.025),0.,.15)*std::clamp(velocity,0,127)/127.;
  osc_.reset();env_.reset();filter_.reset();filter_.configure(p.basic.cutoff,p.basic.resonanceQ);
  auto e=p.basic.envelope;e.attack=std::max(.001,finiteOr(e.attack,.005));e.release=std::max(.002,finiteOr(e.release,.1));env_.configure(e);env_.noteOn();
  const double g=std::clamp(finiteOr(p.glideSeconds,0),0.,2.);
  glide_.prepare(sr_,g,g>0&&previous>=0?previous:note);glide_.setTarget(note);
  pitch_.prepare(sr_,std::clamp(finiteOr(p.pitchSeconds,.08),0.,2.),std::clamp(finiteOr(p.pitchSemitones,0),-48.,48.));pitch_.setTarget(0);
  phase_=lfo_=noisePhase_=0;noise_.reset(1);noiseValue_=noise_.next(p.shortNoise);
 }
 void release() noexcept {env_.noteOff();}
 bool active()const noexcept{return env_.active();}
 double next(double bend) noexcept {
  const double vibrato=std::clamp(finiteOr(p_.basic.vibratoCents,0),0.,200.)/100*std::sin(2*std::numbers::pi*lfo_);
  lfo_+=std::clamp(finiteOr(p_.basic.vibratoHz,5),0.,30.)/sr_;if(lfo_>=1)lfo_-=1;
  const double hz=440*std::exp2((glide_.next()-69+pitch_.next()+bend+vibrato)/12);
  const double dt=std::clamp(hz/sr_,0.,.49);
  double y=0;
  switch(p_.wave){
   case ModernWave::pulse:y=osc_.next(hz,Wave::pulse,p_.basic.quality,p_.basic.duty);break;
   case ModernWave::triangle:y=osc_.next(hz,Wave::triangle,p_.basic.quality);break;
   case ModernWave::saw:y=osc_.next(hz,Wave::saw,p_.basic.quality);break;
   case ModernWave::sine:y=osc_.next(hz,Wave::sine);break;
   case ModernWave::custom:y=p_.custom.next(phase_,dt);phase_+=dt;if(phase_>=1)phase_-=1;break;
   case ModernWave::noise:noisePhase_+=std::clamp(finiteOr(p_.noiseHz,8000),1.,sr_)/sr_;if(noisePhase_>=1){noisePhase_-=1;noiseValue_=noise_.next(p_.shortNoise);}y=noiseValue_;break;
  }
  return gain_*env_.next()*filter_.process(y,p_.basic.filterMode);
 }
};
struct ModernPreset {const char* name;ModernWave wave;double duty,attack,decay,sustain,release,glide,pitch,pitchTime,noiseHz;bool shortNoise;};
inline constexpr std::array<ModernPreset,16> modernPresets{{
 {"Pixel Lead",ModernWave::pulse,.5,.003,.12,.8,.07,0,0,.08,8000,false},
 {"Needle Lead",ModernWave::pulse,.125,.002,.08,.75,.06,0,0,.08,8000,false},
 {"Pocket Lead",ModernWave::pulse,.25,.002,.1,.8,.08,0,0,.08,8000,false},
 {"Slide Lead",ModernWave::pulse,.5,.003,.1,.8,.09,.08,0,.08,8000,false},
 {"Triangle Bass",ModernWave::triangle,.5,.002,.15,.7,.06,0,0,.08,8000,false},
 {"Saw Bass",ModernWave::saw,.5,.002,.12,.6,.06,0,0,.08,8000,false},
 {"Soft Pad",ModernWave::triangle,.5,.18,.4,.8,.4,0,0,.08,8000,false},
 {"Pixel Pluck",ModernWave::pulse,.25,.001,.09,0,.04,0,0,.08,8000,false},
 {"Coin",ModernWave::pulse,.25,.001,.18,0,.03,0,-12,.05,8000,false},
 {"Laser",ModernWave::pulse,.5,.001,.22,0,.04,0,24,.15,8000,false},
 {"Kick",ModernWave::sine,.5,.001,.16,0,.02,0,36,.05,8000,false},
 {"Snare",ModernWave::noise,.5,.001,.13,0,.02,0,0,.08,6000,false},
 {"Hat",ModernWave::noise,.5,.001,.045,0,.02,0,0,.08,16000,false},
 {"Metal",ModernWave::noise,.5,.001,.15,0,.03,0,0,.08,9000,true},
 {"Wave Bells",ModernWave::custom,.5,.001,.5,0,.15,0,0,.08,8000,false},
 {"Wave Organ",ModernWave::custom,.5,.008,.15,.9,.12,0,0,.08,8000,false}
}};
inline ModernPatch modernPatch(unsigned i) noexcept {
 const auto& v=modernPresets[std::min<std::size_t>(i,modernPresets.size()-1)];
 ModernPatch p;p.wave=v.wave;p.basic.duty=v.duty;p.basic.envelope={v.attack,v.decay,v.sustain,v.release};p.basic.voiceGain=.025;
 p.glideSeconds=v.glide;p.pitchSemitones=v.pitch;p.pitchSeconds=v.pitchTime;p.noiseHz=v.noiseHz;p.shortNoise=v.shortNoise;
 std::array<unsigned,32> a{};for(unsigned j=0;j<32;++j){
  const double x=2*std::numbers::pi*j/32;
  a[j]=static_cast<unsigned>(std::lround(std::clamp(7.5+5*std::sin(x)+2*std::sin((i==14?5:3)*x),0.,15.)));
 }p.custom=Wave32::from(a);return p;
}
}

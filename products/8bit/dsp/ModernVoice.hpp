#pragma once
#include "Synth.hpp"
#include "PresetGain.hpp"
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
 ModernPatch p_{};LinearRamp glide_,pitch_,cutoff_,q_,vibRate_,vibDepth_;
 std::array<LinearRamp,5> filterMix_{};
 double lastCutoff_=1000,lastQ_=.7071067811865476;
 bool live_=false;
 double cleanCutoff(double x)const noexcept{return std::clamp(finiteOr(x,1000),5.,.45*sr_);}
 static double cleanQ(double x)noexcept{return std::clamp(finiteOr(x,.7071067811865476),.5,20.);}
 static unsigned modeIndex(FilterMode m)noexcept{return std::min(4u,static_cast<unsigned>(m));}
 double liveFilter(double x)noexcept{
  const double fc=cutoff_.next(),q=q_.next();
  if(fc!=lastCutoff_||q!=lastQ_){filter_.configure(fc,q);lastCutoff_=fc;lastQ_=q;}
  const auto y=filter_.next(x);
  const std::array<double,5> values{x,y.low,y.high,y.band,y.notch};
  double sum=0;for(unsigned i=0;i<5;++i)sum+=values[i]*filterMix_[i].next();
  return sum;
 }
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
  live_=false;lastCutoff_=cleanCutoff(p.basic.cutoff);lastQ_=cleanQ(p.basic.resonanceQ);
  cutoff_.prepare(sr_,.02,lastCutoff_);q_.prepare(sr_,.02,lastQ_);
  vibRate_.prepare(sr_,.02,std::clamp(finiteOr(p.basic.vibratoHz,5),0.,30.));
  vibDepth_.prepare(sr_,.02,std::clamp(finiteOr(p.basic.vibratoCents,0),0.,200.));
  for(unsigned i=0;i<5;++i)filterMix_[i].prepare(sr_,.02,i==modeIndex(p.basic.filterMode)?1.:0.);
  phase_=lfo_=noisePhase_=0;noise_.reset(1);noiseValue_=noise_.next(p.shortNoise);
 }
 // Continuous controls only; waveform and envelope remain captured on note-on.
 void updateLive(const Patch& p) noexcept {
  live_=true;
  cutoff_.setTarget(cleanCutoff(p.cutoff));q_.setTarget(cleanQ(p.resonanceQ));
  vibRate_.setTarget(std::clamp(finiteOr(p.vibratoHz,5),0.,30.));
  vibDepth_.setTarget(std::clamp(finiteOr(p.vibratoCents,0),0.,200.));
  for(unsigned i=0;i<5;++i)filterMix_[i].setTarget(i==modeIndex(p.filterMode)?1.:0.);
 }
 void release() noexcept {env_.noteOff();}
 bool active()const noexcept{return env_.active();}
 double next(double bend) noexcept {
  const double depth=live_?vibDepth_.next():std::clamp(finiteOr(p_.basic.vibratoCents,0),0.,200.);
  const double vibrato=depth/100*std::sin(2*std::numbers::pi*lfo_);
  lfo_+=(live_?vibRate_.next():std::clamp(finiteOr(p_.basic.vibratoHz,5),0.,30.))/sr_;if(lfo_>=1)lfo_-=1;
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
  return gain_*env_.next()*(live_?liveFilter(y):filter_.process(y,p_.basic.filterMode));
 }
};
struct ModernPreset {const char* name;ModernWave wave;double duty,attack,decay,sustain,release,glide,pitch,pitchTime,noiseHz;bool shortNoise;};
inline constexpr std::array<ModernPreset,96> modernPresets{{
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
 {"Wave Organ",ModernWave::custom,.5,.008,.15,.9,.12,0,0,.08,8000,false},
 {"Silver Needle",ModernWave::pulse,0.0625,0.002,0.06,0.78,0.045,0,0,0.08,8000,false},
 {"Arcade Spark",ModernWave::pulse,0.125,0.002,0.08,0.78,0.053,0,0,0.08,8000,false},
 {"Mint Signal",ModernWave::pulse,0.1875,0.002,0.1,0.78,0.061,0,0,0.08,8000,false},
 {"Tiny Hero",ModernWave::pulse,0.25,0.002,0.12,0.78,0.069,0,0,0.08,8000,false},
 {"Pixel Ribbon",ModernWave::pulse,0.3125,0.002,0.14,0.78,0.077,0,0,0.08,8000,false},
 {"Chiptune Solo",ModernWave::pulse,0.375,0.002,0.16,0.78,0.085,0,0,0.08,8000,false},
 {"Bright Circuit",ModernWave::pulse,0.4375,0.002,0.18,0.78,0.093,0.06,0,0.08,8000,false},
 {"8bit Anthem",ModernWave::pulse,0.5,0.002,0.2,0.78,0.101,0,0,0.08,8000,false},
 {"Wide Pulse",ModernWave::pulse,0.625,0.002,0.22,0.78,0.109,0,0,0.08,8000,false},
 {"Hollow Pulse",ModernWave::pulse,0.75,0.002,0.24,0.78,0.117,0,0,0.08,8000,false},
 {"Round Sub",ModernWave::triangle,0.5,0.002,0.06,0.4,0.07,0,0,0.08,8000,false},
 {"Pocket Sub",ModernWave::sine,0.5,0.002,0.085,0.45,0.07,0,0,0.08,8000,false},
 {"Rubber Bass",ModernWave::pulse,0.5,0.002,0.11,0.5,0.07,0,5,0.08,8000,false},
 {"Dungeon Bass",ModernWave::saw,0.5,0.002,0.135,0.55,0.07,0,0,0.08,8000,false},
 {"Thick Circuit",ModernWave::pulse,0.5,0.002,0.16,0.6,0.07,0,0,0.08,8000,false},
 {"Bounce Bass",ModernWave::triangle,0.5,0.002,0.185,0.65,0.07,0,0,0.08,8000,false},
 {"Glide Bass",ModernWave::saw,0.5,0.002,0.21,0.7,0.07,0.09,0,0.08,8000,false},
 {"Retro Stab",ModernWave::pulse,0.5,0.002,0.235,0.75,0.07,0,0,0.08,8000,false},
 {"Square Bass",ModernWave::pulse,0.5,0.002,0.26,0.8,0.07,0,0,0.08,8000,false},
 {"Soft Sine Bass",ModernWave::sine,0.5,0.002,0.285,0.85,0.07,0,0,0.08,8000,false},
 {"Star Pluck",ModernWave::pulse,0.125,0.001,0.045,0,0.025,0,0,0.05,8000,false},
 {"Crystal Pin",ModernWave::pulse,0.25,0.001,0.08,0,0.033,0,0,0.05,8000,false},
 {"Bubble Pluck",ModernWave::pulse,0.5,0.001,0.115,0,0.041,0,0,0.05,8000,false},
 {"Pixel Marimba",ModernWave::triangle,0.375,0.001,0.15,0,0.049,0,0,0.05,8000,false},
 {"Toy Harp",ModernWave::triangle,0.25,0.001,0.185,0,0.057,0,0,0.05,8000,false},
 {"Tiny Keys",ModernWave::pulse,0.5,0.001,0.22,0,0.065,0,0,0.05,8000,false},
 {"Arcade Staccato",ModernWave::pulse,0.125,0.001,0.255,0,0.073,0,0,0.05,8000,false},
 {"Candy Drops",ModernWave::pulse,0.25,0.001,0.29,0,0.081,0,0,0.05,8000,false},
 {"Bell Pulse",ModernWave::sine,0.5,0.001,0.325,0,0.089,0,0,0.05,8000,false},
 {"Clockwork",ModernWave::pulse,0.375,0.001,0.36,0,0.097,0,0,0.05,8000,false},
 {"Moon Screen",ModernWave::custom,0.5,0.06,0.2,0.65,0.18,0,0,0.08,8000,false},
 {"Dream Cartridge",ModernWave::custom,0.5,0.105,0.24,0.675,0.25,0,0,0.08,8000,false},
 {"Pastel Sky",ModernWave::custom,0.5,0.15,0.28,0.7,0.32,0,0,0.08,8000,false},
 {"Cloud Memory",ModernWave::custom,0.5,0.195,0.32,0.725,0.39,0,0,0.08,8000,false},
 {"Soft Aurora",ModernWave::custom,0.5,0.24,0.36,0.75,0.46,0,0,0.08,8000,false},
 {"Retro Strings",ModernWave::custom,0.5,0.285,0.4,0.775,0.53,0,0,0.08,8000,false},
 {"Sleepy Console",ModernWave::custom,0.5,0.33,0.44,0.8,0.6,0,0,0.08,8000,false},
 {"Warm Pixels",ModernWave::custom,0.5,0.375,0.48,0.825,0.67,0,0,0.08,8000,false},
 {"Night Save",ModernWave::custom,0.5,0.42,0.52,0.85,0.74,0,0,0.08,8000,false},
 {"Stardust",ModernWave::custom,0.5,0.465,0.56,0.875,0.81,0,0,0.08,8000,false},
 {"Mini Organ",ModernWave::custom,0.5,0.003,0.12,0.85,0.055,0,0,0.08,8000,false},
 {"Pixel EP",ModernWave::custom,0.5,0.003,0.195,0.2,0.08,0,0,0.08,8000,false},
 {"Glass Keys",ModernWave::custom,0.5,0.003,0.27,0,0.105,0,0,0.08,8000,false},
 {"Pocket Choir",ModernWave::custom,0.5,0.003,0.345,0.85,0.13,0,0,0.08,8000,false},
 {"Bit Mallet",ModernWave::custom,0.5,0.003,0.42,0.2,0.155,0,0,0.08,8000,false},
 {"Wave Reed",ModernWave::custom,0.5,0.003,0.495,0,0.18,0,0,0.08,8000,false},
 {"Digital Flute",ModernWave::custom,0.5,0.003,0.57,0.85,0.205,0,0,0.08,8000,false},
 {"Cartridge Brass",ModernWave::custom,0.5,0.003,0.645,0.2,0.23,0,0,0.08,8000,false},
 {"Hollow Organ",ModernWave::custom,0.5,0.003,0.72,0,0.255,0,0,0.08,8000,false},
 {"Crystal Keys",ModernWave::custom,0.5,0.003,0.795,0.85,0.28,0,0,0.08,8000,false},
 {"Power Up",ModernWave::pulse,0.125,0.001,0.1,0,0.04,0,-24,0.025,8000,false},
 {"Power Down",ModernWave::pulse,0.25,0.001,0.125,0,0.04,0,24,0.047,8000,false},
 {"Jump",ModernWave::pulse,0.5,0.001,0.15,0,0.04,0,-12,0.069,8000,false},
 {"Teleport",ModernWave::pulse,0.375,0.001,0.175,0,0.04,0,19,0.091,8000,false},
 {"Menu Confirm",ModernWave::pulse,0.125,0.001,0.2,0,0.04,0,-7,0.113,8000,false},
 {"Menu Cancel",ModernWave::pulse,0.25,0.001,0.225,0,0.04,0,7,0.135,8000,false},
 {"Boss Alert",ModernWave::pulse,0.5,0.001,0.25,0,0.04,0,36,0.157,8000,false},
 {"Magic Burst",ModernWave::pulse,0.25,0.001,0.275,0,0.04,0,-19,0.179,8000,false},
 {"Rocket Rise",ModernWave::pulse,0.125,0.001,0.3,0,0.04,0,-36,0.201,8000,false},
 {"Laser Zap",ModernWave::pulse,0.5,0.001,0.325,0,0.04,0,48,0.223,8000,false},
 {"Deep Kick",ModernWave::sine,0.5,0.001,0.17,0,0.025,0,36,0.025,8000,false},
 {"Arcade Kick",ModernWave::sine,0.5,0.001,0.09,0,0.025,0,24,0.029,8000,false},
 {"Bit Snare",ModernWave::noise,0.5,0.001,0.14,0,0.025,0,0,0.033,6500,false},
 {"Dry Snare",ModernWave::noise,0.5,0.001,0.075,0,0.025,0,0,0.037,4000,false},
 {"Tight Hat",ModernWave::noise,0.5,0.001,0.035,0,0.025,0,0,0.041,18000,false},
 {"Open Hat",ModernWave::noise,0.5,0.001,0.28,0,0.025,0,0,0.045,12000,false},
 {"Metal Tick",ModernWave::noise,0.5,0.001,0.045,0,0.025,0,0,0.049,10000,true},
 {"Clap Noise",ModernWave::noise,0.5,0.001,0.1,0,0.025,0,0,0.053,9000,false},
 {"Low Tom",ModernWave::sine,0.5,0.001,0.22,0,0.025,0,12,0.057,8000,false},
 {"High Tom",ModernWave::sine,0.5,0.001,0.12,0,0.025,0,7,0.061,8000,false},
 {"Data Stream",ModernWave::custom,0.5,0.005,0.12,0.3,0.05,0,0,0.08,8000,false},
 {"Chime Grid",ModernWave::custom,0.5,0.013,0.16,0.355,0.09,0,0,0.08,8000,false},
 {"Circuit Voice",ModernWave::custom,0.5,0.021,0.2,0.41,0.13,0,0,0.08,8000,false},
 {"Neon Wave",ModernWave::custom,0.5,0.029,0.24,0.465,0.17,0,0,0.08,8000,false},
 {"Alien Reed",ModernWave::custom,0.5,0.037,0.28,0.52,0.21,0,0,0.08,8000,false},
 {"Bit Cello",ModernWave::custom,0.5,0.045,0.32,0.575,0.25,0,0,0.08,8000,false},
 {"Pixel Wind",ModernWave::custom,0.5,0.053,0.36,0.63,0.29,0,0,0.08,8000,false},
 {"Memory Echo",ModernWave::custom,0.5,0.061,0.4,0.685,0.33,0,0,0.08,8000,false},
 {"Game Over Tone",ModernWave::custom,0.5,0.069,0.44,0.74,0.37,0,-12,0.08,8000,false},
 {"Bonus Stage",ModernWave::custom,0.5,0.077,0.48,0.795,0.41,0,-7,0.08,8000,false}
}};
inline std::array<unsigned,32> factoryWavePoints(unsigned i) noexcept {
  std::array<unsigned,32> a{};for(unsigned j=0;j<32;++j){
  const double x=2*std::numbers::pi*j/32;
  const unsigned h=i<16?(i==14?5:3):2+(i%7);
  const double mix=i<16?2.:.7+.25*(i%8);
  const double third=i<16?0.:.45*std::cos((2+(i%5))*x+.35*(i%4));
  a[j]=static_cast<unsigned>(std::lround(std::clamp(7.5+5*std::sin(x)+mix*std::sin(h*x)+third,0.,15.)));
 }
 return a;
}
inline ModernPatch modernPatch(unsigned i) noexcept {
 const auto& v=modernPresets[std::min<std::size_t>(i,modernPresets.size()-1)];
 ModernPatch p;p.wave=v.wave;p.basic.duty=v.duty;p.basic.envelope={v.attack,v.decay,v.sustain,v.release};p.basic.voiceGain=.025*modernPresetGain(i);
 p.glideSeconds=v.glide;p.pitchSemitones=v.pitch;p.pitchSeconds=v.pitchTime;p.noiseHz=v.noiseHz;p.shortNoise=v.shortNoise;
 p.custom=Wave32::from(factoryWavePoints(i));return p;
}
}

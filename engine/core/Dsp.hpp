#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
namespace ise {
inline double finiteOr(double x, double fallback) noexcept { return std::isfinite(x) ? x : fallback; }
inline double midiHz(int note) noexcept { return 440.0 * std::exp2((std::clamp(note,0,127)-69)/12.0); }
enum class Wave { sine, triangle, saw, pulse };
enum class Quality { raw, clean };
class Oscillator {
 double sr_=48000, phase_=0;
 static double blep(double t,double dt) noexcept {
  if(dt<=0) return 0;
  if(t<dt){ t/=dt; return t+t-t*t-1; }
  if(t>1-dt){ t=(t-1)/dt; return t*t+t+t+1; }
  return 0;
 }
 static double blamp(double t,double dt) noexcept {
  const double x=std::max(0.0,1-std::min(t,1-t)/dt);
  return dt*x*x*x/3;
 }
public:
 void prepare(double sr) noexcept { sr_=std::clamp(finiteOr(sr,48000),8000.0,384000.0); phase_=0; }
 void reset(double p=0) noexcept { p=finiteOr(p,0); phase_=p-std::floor(p); }
 double next(double hz, Wave w, Quality q=Quality::clean,double duty=.5) noexcept {
  const double dt=std::clamp(finiteOr(hz,0)/sr_,0.0,.49);
  if(dt<=0) return 0;
  duty=std::clamp(finiteOr(duty,.5),.01,.99);
  const double p=phase_;
  double y=0;
  switch(w){
   case Wave::sine: y=std::sin(2*std::numbers::pi*p); break;
   case Wave::triangle: y=1-4*std::abs(p-.5); if(q==Quality::clean){const double t=p<.5?p+.5:p-.5; y+=4*(blamp(p,dt)-blamp(t,dt));} break;
   case Wave::saw: y=2*p-1; if(q==Quality::clean) y-=blep(p,dt); break;
   case Wave::pulse: {
    y=p<duty?1:-1;
    if(q==Quality::clean){ double t=p-duty; if(t<0)t+=1; y+=blep(p,dt)-blep(t,dt); }
    break;
   }
  }
  phase_+=dt; if(phase_>=1) phase_-=1;
  return y;
 }
};
class Noise15 {
 std::uint16_t state_=1;
public:
 void reset(std::uint16_t seed=1) noexcept { state_=seed&0x7fff; if(!state_)state_=1; }
 double next(bool shortMode=false) noexcept {
  const auto bit=static_cast<std::uint16_t>((state_^(state_>>1))&1);
  state_=static_cast<std::uint16_t>((state_>>1)|(bit<<14));
  if(shortMode) state_=static_cast<std::uint16_t>((state_&~(1u<<6))|(bit<<6));
  return (state_&1)?-1.0:1.0;
 }
};
struct AdsrSettings { double attack=.005,decay=.1,sustain=.7,release=.1; };
class Envelope {
 enum class Stage { idle, attack, decay, sustain, release };
 Stage stage_=Stage::idle;
 double sr_=48000, level_=0, releaseStep_=0;
 AdsrSettings s_;
 static double time(double x) noexcept { return std::clamp(finiteOr(x,0),0.0,60.0); }
 double samples(double t) const noexcept { return std::max(1.0,t*sr_); }
public:
 void prepare(double sr) noexcept { sr_=std::clamp(finiteOr(sr,48000),8000.0,384000.0); reset(); }
 void reset() noexcept { stage_=Stage::idle; level_=releaseStep_=0; }
 void configure(AdsrSettings s) noexcept { s_={time(s.attack),time(s.decay),std::clamp(finiteOr(s.sustain,.7),0.0,1.0),time(s.release)}; }
 void noteOn() noexcept { stage_=Stage::attack; }
 void noteOff() noexcept { if(stage_!=Stage::idle){ releaseStep_=level_/samples(s_.release); stage_=Stage::release; } }
 bool active() const noexcept { return stage_!=Stage::idle; }
 double next() noexcept {
  switch(stage_){
   case Stage::idle: level_=0; break;
   case Stage::attack: level_+=1/samples(s_.attack); if(level_>=1-1e-12){level_=1;stage_=Stage::decay;} break;
   case Stage::decay: level_-=(1-s_.sustain)/samples(s_.decay); if(level_<=s_.sustain+1e-12){level_=s_.sustain;stage_=Stage::sustain;} break;
   case Stage::sustain: level_=s_.sustain; break;
   case Stage::release: level_-=releaseStep_; if(level_<=1e-12){reset();} break;
  }
  return level_;
 }
};
}

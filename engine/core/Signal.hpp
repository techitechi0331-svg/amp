#pragma once
#include "Dsp.hpp"
namespace ise {
// Explicit ramp duration in samples; callers own parameter-thread synchronization.
class LinearRamp {
 double current_=0,target_=0,step_=0; unsigned length_=1,left_=0;
public:
 void prepare(double sr,double seconds,double initial) noexcept {
  sr=std::clamp(finiteOr(sr,48000),8000.0,384000.0);
  length_=static_cast<unsigned>(std::max(1.0,std::round(sr*std::clamp(finiteOr(seconds,0),0.0,10.0))));
  reset(initial);
 }
 void reset(double x) noexcept {current_=target_=finiteOr(x,0);step_=0;left_=0;}
 void setTarget(double x) noexcept {
  x=finiteOr(x,target_);if(x==target_)return;
  target_=x;left_=length_;step_=(target_-current_)/left_;
 }
 double next() noexcept {if(left_){current_+=step_;if(!--left_)current_=target_;}return current_;}
 double current() const noexcept{return current_;}
};
enum class FilterMode { bypass, lowpass, highpass, bandpass, notch };
struct FilterOutputs {double low,high,band,notch;};
// Linear trapezoidal state-variable filter. Q = 1/sqrt(2) gives Butterworth LP.
class StateVariableFilter {
 double sr_=48000,g_=0,k_=1.4142135623730951,a_=1,s1_=0,s2_=0;
public:
 void prepare(double sr) noexcept {sr_=std::clamp(finiteOr(sr,48000),8000.0,384000.0);reset();configure(1000,.7071067811865476);}
 void reset() noexcept{s1_=s2_=0;}
 void configure(double cutoff,double q) noexcept {
  cutoff=std::clamp(finiteOr(cutoff,1000),5.0,.45*sr_);
  q=std::clamp(finiteOr(q,.7071067811865476),.5,20.0);
  g_=std::tan(std::numbers::pi*cutoff/sr_);k_=1/q;a_=1/(1+g_*(g_+k_));
 }
 FilterOutputs next(double x) noexcept {
  x=std::clamp(finiteOr(x,0),-1e6,1e6);
  const double high=(x-(k_+g_)*s1_-s2_)*a_;
  const double band=s1_+g_*high,low=s2_+g_*band;
  s1_=2*band-s1_;s2_=2*low-s2_;
  if(std::abs(s1_)<1e-25)s1_=0;
  if(std::abs(s2_)<1e-25)s2_=0;
  return {low,high,band,low+high};
 }
 double process(double x,FilterMode mode) noexcept {
  if(mode==FilterMode::bypass)return x;
  auto r=next(x);
  switch(mode){case FilterMode::lowpass:return r.low;case FilterMode::highpass:return r.high;case FilterMode::bandpass:return r.band;case FilterMode::notch:return r.notch;default:return x;}
 }
};
}

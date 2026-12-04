#pragma once
#include "ChipControl.hpp"
#include "Decimator.hpp"
namespace ise::chip {
enum class OutputProfile { clean, nesFrontLoader, dmgApprox };
class OnePole {
 double a_=0,state_=0;
public:
 void prepare(double sr,double hz) noexcept {
  a_=1-std::exp(-2*std::numbers::pi*std::clamp(hz,1.,.45*sr)/sr);state_=0;
 }
 void reset(double initial=0) noexcept{state_=initial;}
 double low(double x) noexcept {state_+=a_*(x-state_);if(std::abs(state_)<1e-25)state_=0;return state_;}
 double high(double x) noexcept {return x-low(x);}
};
class AnalogOutput {
 struct Channel {OnePole hp1,hp2,lp;};
 std::array<Channel,2> ch_{};
 OutputProfile profile_=OutputProfile::clean;
public:
 void prepare(double sr,OutputProfile p) noexcept {
  sr=rate(sr);profile_=p;
  const double dmgHz=-4194304.*std::log(.999958)/(2*std::numbers::pi);
  for(auto& c:ch_){c.hp1.prepare(sr,p==OutputProfile::nesFrontLoader?90:p==OutputProfile::dmgApprox?dmgHz:10);c.hp2.prepare(sr,440);c.lp.prepare(sr,14000);}
 }
 void reset(double l=0,double r=0) noexcept {
  ch_[0].hp1.reset(l);ch_[1].hp1.reset(r);
  for(auto& c:ch_){c.hp2.reset();c.lp.reset();}
 }
 Stereo process(Stereo in) noexcept {
  double values[]{finiteOr(in.left,0),finiteOr(in.right,0)};
  for(unsigned i=0;i<2;++i){auto& c=ch_[i];values[i]=c.hp1.high(values[i]);if(profile_==OutputProfile::nesFrontLoader)values[i]=c.lp.low(c.hp2.high(values[i]));}
  return {values[0],values[1]};
 }
};
// Native chip clock integration in eight subintervals of a host sample.
// No chip host-rate clamp is applied to the oversampled subinterval.
template<class Chip>
class ChipOutput {
 StereoDecimator<8,32> dec_;
 AnalogOutput analog_;
 double cycles_=1;
public:
 static constexpr unsigned latencySamples=decltype(dec_)::latency;
 void prepare(double sr,double clockHz,OutputProfile p) noexcept {
  sr=rate(sr);cycles_=std::clamp(finiteOr(clockHz,4194304.),1.,4194304.)/sr;
  dec_.prepare();analog_.prepare(sr,p);
 }
 // Call after chip reset/configuration to suppress artificial startup DC step.
 void prime(const Chip& chip) noexcept {auto y=chip.level();dec_.reset(y.left,y.right);analog_.reset(y.left,y.right);}
 Stereo next(Chip& chip) noexcept {
  for(unsigned i=0;i<decltype(dec_)::factor;++i){auto y=sample(chip,cycles_/decltype(dec_)::factor);dec_.push(y.left,y.right);}
  auto y=dec_.output();return analog_.process({y.left,y.right});
 }
};
}

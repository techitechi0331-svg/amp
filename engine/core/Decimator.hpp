#pragma once
#include "Dsp.hpp"
#include <array>
#include <cstddef>
namespace ise {
// Fixed-factor stereo windowed-sinc FIR. Push exactly Factor frames per output.
// Coefficients built in prepare, not in the render path.
template<unsigned Factor=8,unsigned HalfOutput=32>
class StereoDecimator {
 static_assert(Factor>=2&&Factor<=16&&HalfOutput>=8&&HalfOutput<=64);
 static constexpr unsigned taps=2*Factor*HalfOutput+1;
 std::array<double,taps> h_{},l_{},r_{};
 unsigned pos_=0;
public:
 struct Frame { double left{},right{}; };
 static constexpr unsigned factor=Factor,latency=HalfOutput;
 StereoDecimator() noexcept {prepare();}
 void prepare() noexcept {
  constexpr double cutoff=.425/Factor;
  double sum=0;
  for(unsigned i=0;i<taps;++i){
   const double n=static_cast<double>(i)-Factor*HalfOutput;
   const double a=2*std::numbers::pi*i/(taps-1);
   const double window=.42-.5*std::cos(a)+.08*std::cos(2*a);
   h_[i]=window*(n==0?2*cutoff:std::sin(2*std::numbers::pi*cutoff*n)/(std::numbers::pi*n));sum+=h_[i];
  }
  for(auto& v:h_)v/=sum;
  reset();
 }
 void reset(double left=0,double right=0) noexcept {l_.fill(finiteOr(left,0));r_.fill(finiteOr(right,0));pos_=0;}
 void push(double left,double right) noexcept {l_[pos_]=finiteOr(left,0);r_[pos_]=finiteOr(right,0);if(++pos_==taps)pos_=0;}
 Frame output() const noexcept {
  Frame y{};unsigned j=pos_?pos_-1:taps-1;
  for(unsigned i=0;i<taps;++i){y.left+=h_[i]*l_[j];y.right+=h_[i]*r_[j];j=j?j-1:taps-1;}
  return y;
 }
};
}

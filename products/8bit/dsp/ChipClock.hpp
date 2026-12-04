#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace ise::chip {
struct Stereo { double left{},right{}; };
struct Timer {
 unsigned period=1;
 double remaining=1;
 void set(unsigned p,bool restart=false) noexcept {
  period=std::max(1u,p);
  if(restart)remaining=period;
 }
 template<class F> void advance(double cycles,F step) noexcept {
  remaining-=cycles;
  if(remaining<=1e-9){remaining+=period;step();}
 }
};
inline double rate(double sr) noexcept {
 return std::clamp(std::isfinite(sr)?sr:48000.,8000.,384000.);
}
inline int quantize(double x,int lo,int hi) noexcept {
 return static_cast<int>(std::lround(std::clamp(std::isfinite(x)?x:double(lo),double(lo),double(hi))));
}
// Exact area of piecewise constant mixer output within each host sample.
// This is box averaging, not a bandlimited reconstruction filter.
template<class Chip> Stereo sample(Chip& chip,double cycles) noexcept {
 Stereo sum{}; double left=cycles;
 while(left>1e-9){
  const double step=std::min(left,chip.untilEdge());
  const auto v=chip.level();
  sum.left+=v.left*step;sum.right+=v.right*step;
  chip.advance(step);left-=step;
 }
 return {sum.left/cycles,sum.right/cycles};
}
}

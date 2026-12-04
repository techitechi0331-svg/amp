#pragma once
#include "ChipClock.hpp"
#include <array>
namespace ise::chip {
enum class NesRegion { ntsc,pal };
class Nes {
 static constexpr std::array<unsigned,16> ntscNoise{4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068};
 static constexpr std::array<unsigned,16> palNoise{4,8,14,30,60,88,118,148,188,236,354,472,708,944,1890,3778};
 static constexpr std::array<unsigned,4> dutyBits{0x40,0x60,0x78,0x9f};
 struct Pulse { Timer timer; unsigned pos=0,duty=2,volume=0,reg=0; bool enabled=false; };
 std::array<Pulse,2> pulse_{};
 Timer tri_,noise_; unsigned triPos_=15,noiseVolume_=0,dmc_=0; std::uint16_t lfsr_=1;
 bool triOn_=false,noiseOn_=false,shortNoise_=false;
 double clock_=1789773.,sr_=48000;
 NesRegion region_=NesRegion::ntsc;
 int pulseValue(const Pulse& p) const noexcept {return p.enabled&&p.reg>=8&&((dutyBits[p.duty]>>(7-p.pos))&1)?p.volume:0;}
public:
 void prepare(double sr,NesRegion region=NesRegion::ntsc) noexcept {
  *this=Nes{};sr_=rate(sr);region_=region;clock_=region==NesRegion::ntsc?1789773.:1662607.;
  for(auto& p:pulse_)p.timer.set(2,true);
  tri_.set(1,true);noise_.set(4,true);
 }
 double clockHz() const noexcept{return clock_;}
 int pulsePeriod(double hz) const noexcept {return quantize(clock_/(16*std::max(1.,std::isfinite(hz)?hz:1.))-1,8,2047);}
 int trianglePeriod(double hz) const noexcept {return quantize(clock_/(32*std::max(1.,std::isfinite(hz)?hz:1.))-1,0,2047);}
 void pulse(unsigned ch,unsigned period,unsigned duty,unsigned volume,bool enabled,bool restart=false) noexcept {
  if(ch>=2)return;auto& p=pulse_[ch];p.reg=std::min(period,2047u);p.duty=std::min(duty,3u);p.volume=std::min(volume,15u);p.enabled=enabled;
  p.timer.set(2*(p.reg+1),restart);if(restart)p.pos=0;
 }
 void triangle(unsigned period,bool enabled) noexcept {tri_.set(std::min(period,2047u)+1);triOn_=enabled;}
 void noise(unsigned periodIndex,unsigned volume,bool shortMode,bool enabled,bool restart=false) noexcept {
  noise_.set((region_==NesRegion::ntsc?ntscNoise:palNoise)[std::min(periodIndex,15u)],restart);
  noiseVolume_=std::min(volume,15u);shortNoise_=shortMode;noiseOn_=enabled;if(restart)lfsr_=1;
 }
 void dmcLevel(unsigned value) noexcept {dmc_=std::min(value,127u);}
 static double mixer(unsigned p1,unsigned p2,unsigned t,unsigned n,unsigned d) noexcept {
  const double p=std::min(p1,15u)+std::min(p2,15u);
  const double q=std::min(t,15u)/8227.+std::min(n,15u)/12241.+std::min(d,127u)/22638.;
  return (p?95.88/(8128./p+100):0)+(q?159.79/(1/q+100):0);
 }
 unsigned triangleValue() const noexcept {return triPos_<16?15-triPos_:triPos_-16;}
 unsigned noiseState() const noexcept{return lfsr_;}
 double untilEdge() const noexcept{return std::min({pulse_[0].timer.remaining,pulse_[1].timer.remaining,tri_.remaining,noise_.remaining});}
 void advance(double cycles) noexcept {
  for(auto& p:pulse_)p.timer.advance(cycles,[&]{p.pos=(p.pos+1)&7;});
  tri_.advance(cycles,[&]{if(triOn_)triPos_=(triPos_+1)&31;});
  noise_.advance(cycles,[&]{const auto b=(lfsr_^(lfsr_>>(shortNoise_?6:1)))&1;lfsr_=static_cast<std::uint16_t>((lfsr_>>1)|(b<<14));});
 }
 Stereo level() const noexcept {
  const double x=mixer(pulseValue(pulse_[0]),pulseValue(pulse_[1]),triangleValue(),noiseOn_&&!(lfsr_&1)?noiseVolume_:0,dmc_);
  return {x,x};
 }
 Stereo next() noexcept {return sample(*this,clock_/sr_);}
};
}

#pragma once
#include "ChipClock.hpp"
#include <array>
namespace ise::chip {
class GameBoy {
 static constexpr double clock_=4194304.;
 static constexpr std::array<unsigned,4> dutyBits{0x01,0x81,0x87,0x7e};
 struct Pulse {Timer timer;unsigned pos=0,duty=2,volume=0;bool on=false;};
 std::array<Pulse,2> pulse_{};
 Timer wave_,noise_;std::array<unsigned,32> ram_{};
 unsigned wavePos_=0,waveShift_=0,noiseVolume_=0,leftVol_=7,rightVol_=7,leftMask_=15,rightMask_=15;
 std::uint16_t lfsr_=0x7fff; bool waveOn_=false,noiseOn_=false,shortNoise_=false;
 double sr_=48000;
 static double dac(unsigned x) noexcept{return 1.-std::min(x,15u)/7.5;}
 double pulseValue(const Pulse& p) const noexcept{return p.on?dac(((dutyBits[p.duty]>>(7-p.pos))&1)?p.volume:0):0;}
public:
 void prepare(double sr) noexcept {
  *this=GameBoy{};sr_=rate(sr);
  for(auto& p:pulse_)p.timer.set(8192,true);
  wave_.set(4096,true);noise_.set(8,true);
 }
 static int pulseRegister(double hz) noexcept{return quantize(2048-131072./std::max(1.,std::isfinite(hz)?hz:1.),0,2047);}
 static int waveRegister(double hz) noexcept{return quantize(2048-65536./std::max(1.,std::isfinite(hz)?hz:1.),0,2047);}
 void pulse(unsigned ch,unsigned reg,unsigned duty,unsigned vol,bool on,bool restart=false) noexcept {
  if(ch>=2)return;auto& p=pulse_[ch];p.duty=std::min(duty,3u);p.volume=std::min(vol,15u);p.on=on;
  p.timer.set(4*(2048-std::min(reg,2047u)),restart);if(restart)p.pos=0;
 }
 void setWave(const std::array<unsigned,32>& ram) noexcept {for(unsigned i=0;i<32;++i)ram_[i]=std::min(ram[i],15u);}
 // level 0 = mute digital wave output, 1 = full, 2 = half, 3 = quarter.
 void wave(unsigned reg,unsigned level,bool on,bool restart=false) noexcept {
  wave_.set(2*(2048-std::min(reg,2047u)),restart);waveShift_=std::min(level,3u);waveOn_=on;if(restart)wavePos_=0;
 }
 void noise(unsigned divider,unsigned shift,unsigned volume,bool shortMode,bool on,bool restart=false) noexcept {
  divider=std::min(divider,7u);shift=std::min(shift,15u);
  noise_.set((divider?16*divider:8u)<<shift,restart);
  noiseVolume_=std::min(volume,15u);shortNoise_=shortMode;noiseOn_=on;if(restart)lfsr_=0x7fff;
 }
 void routing(unsigned left,unsigned right,unsigned leftVol=7,unsigned rightVol=7) noexcept {
  leftMask_=left&15;rightMask_=right&15;leftVol_=std::min(leftVol,7u);rightVol_=std::min(rightVol,7u);
 }
 unsigned noiseState() const noexcept{return lfsr_;}
 double untilEdge() const noexcept{return std::min({pulse_[0].timer.remaining,pulse_[1].timer.remaining,wave_.remaining,noise_.remaining});}
 void advance(double cycles) noexcept {
  for(auto& p:pulse_)p.timer.advance(cycles,[&]{p.pos=(p.pos+1)&7;});
  wave_.advance(cycles,[&]{wavePos_=(wavePos_+1)&31;});
  noise_.advance(cycles,[&]{const auto bit=(lfsr_^(lfsr_>>1))&1;lfsr_=static_cast<std::uint16_t>((lfsr_>>1)|(bit<<14));if(shortNoise_)lfsr_=static_cast<std::uint16_t>((lfsr_&~(1u<<6))|(bit<<6));});
 }
 Stereo level() const noexcept {
  const std::array<double,4> v{pulseValue(pulse_[0]),pulseValue(pulse_[1]),
   waveOn_?dac(waveShift_?ram_[wavePos_]>>(waveShift_-1):0):0,
   noiseOn_?dac((lfsr_&1)?0:noiseVolume_):0};
  Stereo y{};for(unsigned i=0;i<4;++i){if(leftMask_&(1u<<i))y.left+=v[i];if(rightMask_&(1u<<i))y.right+=v[i];}
  y.left*=(leftVol_+1)/32.;y.right*=(rightVol_+1)/32.;return y;
 }
 Stereo next() noexcept{return sample(*this,clock_/sr_);}
};
}

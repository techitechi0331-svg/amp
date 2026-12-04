#pragma once
#include "Nes.hpp"
#include "GameBoy.hpp"
namespace ise::chip {
struct Length {
 unsigned count=0; bool enabled=false;
 bool live() const noexcept{return !enabled||count!=0;}
 void tick() noexcept {if(enabled&&count)--count;}
};
struct NesEnvelope {
 unsigned period=0,divider=0,decay=15;bool constant=true,loop=false;
 void trigger(unsigned p,bool c,bool l) noexcept {period=std::min(p,15u);divider=period;decay=15;constant=c;loop=l;}
 void tick() noexcept {if(divider){--divider;return;}divider=period;if(decay)--decay;else if(loop)decay=15;}
 unsigned volume() const noexcept{return constant?period:decay;}
};
struct GbEnvelope {
 unsigned level=0,pace=0,divider=0;bool up=false;
 void trigger(unsigned v,unsigned p,bool increase) noexcept {level=std::min(v,15u);pace=std::min(p,7u);divider=pace;up=increase;}
 void tick() noexcept {if(!pace)return;if(--divider)return;divider=pace;if(up&&level<15)++level;else if(!up&&level>0)--level;}
};
struct Sweep {
 unsigned pace=0,shift=0,divider=0;bool enabled=false,negate=false;
 void trigger(unsigned p,unsigned s,bool neg,bool on) noexcept {pace=std::min(p,7u);shift=std::min(s,7u);divider=pace?pace:8;negate=neg;enabled=on;}
 int target(int period,bool nesFirst=false) const noexcept {int change=period>>shift;return negate?period-change-(nesFirst?1:0):period+change;}
 bool tickNes() noexcept {if(divider>0)--divider;if(divider)return false;divider=pace+1;return enabled&&shift!=0;}
 bool tickGb() noexcept {if(divider>0)--divider;if(divider)return false;divider=pace?pace:8;return enabled&&pace&&shift;}
};
struct NesPulseControl {
 unsigned period=100,duty=2;bool on=false;
 NesEnvelope env;Length length;Sweep sweep;
 bool muted(unsigned channel) const noexcept {
  return period<8||(!sweep.negate&&sweep.target(static_cast<int>(period),channel==0)>2047);
 }
 void half(unsigned channel) noexcept {
  length.tick();
  if(sweep.tickNes()&&!muted(channel)){
   const int target=sweep.target(static_cast<int>(period),channel==0);
   if(target>=0&&target<=2047)period=static_cast<unsigned>(target);
  }
 }
};
struct GbPulseControl {
 unsigned reg=0,duty=2;bool on=false;GbEnvelope env;Length length;Sweep sweep;
 void halfSweep() noexcept {
  if(!on||!sweep.tickGb())return;
  int target=sweep.target(static_cast<int>(reg));
  if(target<0||target>2047){on=false;return;}
  reg=static_cast<unsigned>(target);
  if(sweep.target(target)>2047)on=false;
 }
};
// Musical control layer: frame clocks independent of host sample boundaries.
// NES quarter ticks use an averaged four-step frame period, not CPU-cycle IRQ timing.
class NesInstrument {
 Nes chip_;double sr_=48000,frameRemaining_=7457.5,framePeriod_=7457.5;unsigned step_=0;
 std::array<NesPulseControl,2> pulse_{};
 NesEnvelope noiseEnv_;Length noiseLength_,triLength_;
 unsigned noiseIndex_=0,triPeriod_=100,linearReload_=0,linear_=0;
 bool noiseOn_=false,noiseShort_=false,triOn_=false,linearControl_=false,linearFlag_=false;
 void sync() noexcept {
  for(unsigned i=0;i<2;++i){auto& p=pulse_[i];chip_.pulse(i,p.period,p.duty,p.env.volume(),p.on&&p.length.live()&&!p.muted(i));}
  chip_.noise(noiseIndex_,noiseEnv_.volume(),noiseShort_,noiseOn_&&noiseLength_.live());
  chip_.triangle(triPeriod_,triOn_&&triLength_.live()&&linear_!=0);
 }
 void frame() noexcept {
  for(auto& p:pulse_)p.env.tick();
  noiseEnv_.tick();
  if(linearFlag_)linear_=linearReload_;else if(linear_)--linear_;
  if(!linearControl_)linearFlag_=false;
  if(step_&1){for(unsigned i=0;i<2;++i)pulse_[i].half(i);noiseLength_.tick();triLength_.tick();}
  step_=(step_+1)&3;sync();
 }
public:
 void prepare(double sr,NesRegion region=NesRegion::ntsc) noexcept {
  *this=NesInstrument{};sr_=rate(sr);chip_.prepare(sr_,region);
  framePeriod_=region==NesRegion::ntsc?7457.5:8313.5;frameRemaining_=framePeriod_;
 }
 void triggerPulse(unsigned i,unsigned period,unsigned duty,NesEnvelope env,Length length,Sweep sweep={}) noexcept {
  if(i>=2)return;
  // NES sweep divider is encoded as period + 1 half-frames.
  sweep.divider=sweep.pace+1;
  pulse_[i]={std::min(period,2047u),std::min(duty,3u),true,env,length,sweep};
  auto& p=pulse_[i];chip_.pulse(i,p.period,p.duty,p.env.volume(),p.length.live()&&!p.muted(i),true);
 }
 void triggerNoise(unsigned index,bool shortMode,NesEnvelope env,Length length) noexcept {
  noiseIndex_=std::min(index,15u);noiseShort_=shortMode;noiseEnv_=env;noiseLength_=length;noiseOn_=true;
  chip_.noise(noiseIndex_,env.volume(),noiseShort_,length.live(),true);
 }
 void triggerTriangle(unsigned period,unsigned reload,bool control,Length length) noexcept {
  triPeriod_=std::min(period,2047u);linearReload_=std::min(reload,127u);linear_=linearReload_;
  linearControl_=control;linearFlag_=true;triLength_=length;triOn_=true;sync();
 }
 void stop(unsigned lane) noexcept {
  if(lane<2)pulse_[lane].on=false;else if(lane==2)triOn_=false;else if(lane==3)noiseOn_=false;
  sync();
 }
 void tune(unsigned lane,double hz) noexcept {
  if(lane<2){auto& p=pulse_[lane];if(!p.sweep.enabled)p.period=static_cast<unsigned>(chip_.pulsePeriod(hz));}
  else if(lane==2)triPeriod_=static_cast<unsigned>(chip_.trianglePeriod(hz));
  sync();
 }
 int pulseTimer(double hz) const noexcept{return chip_.pulsePeriod(hz);}
 int triangleTimer(double hz) const noexcept{return chip_.trianglePeriod(hz);}
 unsigned pulseVolume(unsigned i) const noexcept{return i<2?pulse_[i].env.volume():0;}
 unsigned pulsePeriod(unsigned i) const noexcept{return i<2?pulse_[i].period:0;}
 bool pulseLive(unsigned i) const noexcept{return i<2&&pulse_[i].on&&pulse_[i].length.live()&&!pulse_[i].muted(i);}
 unsigned triangleLinear() const noexcept{return linear_;}
 double untilEdge() const noexcept{return std::min(chip_.untilEdge(),frameRemaining_);}
 Stereo level() const noexcept{return chip_.level();}
 void advance(double cycles) noexcept {chip_.advance(cycles);frameRemaining_-=cycles;if(frameRemaining_<=1e-9){frameRemaining_+=framePeriod_;frame();}}
 Stereo next() noexcept{return sample(*this,chip_.clockHz()/sr_);}
};
class GbInstrument {
 GameBoy chip_;double sr_=48000,frameRemaining_=8192;unsigned step_=0;
 std::array<GbPulseControl,2> pulse_{};
 GbEnvelope noiseEnv_;Length noiseLength_,waveLength_;
 unsigned noiseDivider_=0,noiseShift_=0,waveReg_=0,waveLevel_=1;
 bool noiseOn_=false,noiseShort_=false,waveOn_=false;
 void sync() noexcept {
  for(unsigned i=0;i<2;++i){auto& p=pulse_[i];chip_.pulse(i,p.reg,p.duty,p.env.level,p.on&&p.length.live());}
  chip_.noise(noiseDivider_,noiseShift_,noiseEnv_.level,noiseShort_,noiseOn_&&noiseLength_.live());
  chip_.wave(waveReg_,waveLevel_,waveOn_&&waveLength_.live());
 }
 void frame() noexcept {
  if(!(step_&1)){for(auto& p:pulse_)p.length.tick();noiseLength_.tick();waveLength_.tick();}
  if(step_==2||step_==6)pulse_[0].halfSweep();
  if(step_==7){for(auto& p:pulse_)p.env.tick();noiseEnv_.tick();}
  step_=(step_+1)&7;sync();
 }
public:
 void prepare(double sr) noexcept {*this=GbInstrument{};sr_=rate(sr);chip_.prepare(sr_);}
 void triggerPulse(unsigned i,unsigned reg,unsigned duty,GbEnvelope env,Length length,Sweep sweep={}) noexcept {
  if(i>=2)return;
  auto& p=pulse_[i];p={std::min(reg,2047u),std::min(duty,3u),true,env,length,sweep};
  if(i==0&&sweep.shift&&sweep.target(static_cast<int>(p.reg))>2047)p.on=false;
  chip_.pulse(i,p.reg,p.duty,env.level,p.on&&length.live(),true);
 }
 void triggerNoise(unsigned divider,unsigned shift,bool shortMode,GbEnvelope env,Length length) noexcept {
  noiseDivider_=std::min(divider,7u);noiseShift_=std::min(shift,15u);noiseShort_=shortMode;
  noiseEnv_=env;noiseLength_=length;noiseOn_=true;chip_.noise(noiseDivider_,noiseShift_,env.level,shortMode,length.live(),true);
 }
 void triggerWave(unsigned reg,unsigned volume,Length length,const std::array<unsigned,32>& ram) noexcept {
  waveReg_=std::min(reg,2047u);waveLevel_=std::min(volume,3u);waveLength_=length;waveOn_=true;chip_.setWave(ram);chip_.wave(waveReg_,waveLevel_,length.live(),true);
 }
 void routing(unsigned left,unsigned right,unsigned lv=7,unsigned rv=7) noexcept {chip_.routing(left,right,lv,rv);}
 void stop(unsigned lane) noexcept {
  if(lane<2)pulse_[lane].on=false;else if(lane==2)waveOn_=false;else if(lane==3)noiseOn_=false;
  sync();
 }
 void tune(unsigned lane,double hz) noexcept {
  if(lane<2){auto& p=pulse_[lane];if(!p.sweep.enabled)p.reg=static_cast<unsigned>(GameBoy::pulseRegister(hz));}
  else if(lane==2)waveReg_=static_cast<unsigned>(GameBoy::waveRegister(hz));
  sync();
 }
 unsigned pulseVolume(unsigned i) const noexcept{return i<2?pulse_[i].env.level:0;}
 unsigned pulseRegister(unsigned i) const noexcept{return i<2?pulse_[i].reg:0;}
 bool pulseLive(unsigned i) const noexcept{return i<2&&pulse_[i].on&&pulse_[i].length.live();}
 double untilEdge() const noexcept{return std::min(chip_.untilEdge(),frameRemaining_);}
 Stereo level() const noexcept{return chip_.level();}
 void advance(double cycles) noexcept {chip_.advance(cycles);frameRemaining_-=cycles;if(frameRemaining_<=1e-9){frameRemaining_+=8192;frame();}}
 Stereo next() noexcept{return sample(*this,4194304./sr_);}
};
}

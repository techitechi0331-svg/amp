#include "ModernVoice.hpp"
#include <iostream>
#include <cstdlib>
using namespace ise;
using namespace ise::chip;
void check(bool pass,const char* why){if(!pass){std::cerr<<why<<'\n';std::exit(1);}}
double energy(ModernPatch p,double sr,int note){
 ModernVoice v;v.prepare(sr);v.start(note,127,p,-1);double sum=0;
 for(int i=0;i<int(sr*.2);++i){const double y=v.next(0);check(std::isfinite(y),"finite edit");if(i>sr*.1)sum+=y*y;}
 return sum;
}
int main(){
 for(unsigned p=0;p<modernPresets.size();++p){
  const auto a=factoryWavePoints(p);for(auto x:a)check(x<=15,"four bit sample");
  auto w=Wave32::from(a);auto patch=modernPatch(p);
  check(w.cosine==patch.custom.cosine&&w.sine==patch.custom.sine,"copied preset wave parity");
 }
 for(double sr:{44100.,48000.,96000.,192000.}){
  auto p=modernPatch(0);p.wave=ModernWave::sine;p.basic.envelope={.001,.01,1,.05};p.basic.voiceGain=.025;
  const auto dry=energy(p,sr,81);
  p.basic.filterMode=FilterMode::lowpass;p.basic.cutoff=150;p.basic.resonanceQ=.707;
  check(energy(p,sr,81)<dry*.002,"lowpass control");
  p.basic.filterMode=FilterMode::highpass;p.basic.cutoff=5000;
  check(energy(p,sr,81)<dry*.002,"highpass control");
  for(auto m:{FilterMode::bypass,FilterMode::lowpass,FilterMode::highpass,FilterMode::bandpass,FilterMode::notch}){
   p.basic.filterMode=m;p.basic.cutoff=2000;p.basic.resonanceQ=10;p.basic.vibratoHz=12;p.basic.vibratoCents=200;
   check(energy(p,sr,69)>1e-9,"modulated filter audible");
  }
  p.basic.filterMode=FilterMode::bypass;p.wave=ModernWave::noise;
  p.shortNoise=false;auto longEnergy=energy(p,sr,60);
  p.shortNoise=true;check(longEnergy>0&&energy(p,sr,60)>0,"noise widths audible");
 }
 std::cout<<"Sound edit tests passed\n";
}

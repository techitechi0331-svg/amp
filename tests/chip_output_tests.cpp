#include "ChipOutput.hpp"
#include <cstdlib>
#include <iostream>
void check(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
double firResponse(double f){
 ise::StereoDecimator<> d;double energy=0;
 for(int i=0;i<4096;++i){for(unsigned j=0;j<d.factor;++j)d.push(std::sin(2*std::numbers::pi*f*(i+j/double(d.factor))),0);
 auto y=d.output();check(y.right==0,"FIR stereo isolation");if(i>=1024)energy+=y.left*y.left;}
 return std::sqrt(2*energy/3072);
}
int main(){
 using namespace ise::chip;
 const double pass=firResponse(.2),stop=firResponse(.7);
 std::cout<<"FIR gain at 0.2 fs "<<pass<<" at 0.7 fs "<<stop<<'\n';
 check(std::abs(pass-1)<.001,"FIR passband");check(stop<.0002,"FIR stopband");
 ise::StereoDecimator<> d;d.reset(.3,-.2);auto dc=d.output();check(std::abs(dc.left-.3)<1e-12&&std::abs(dc.right+.2)<1e-12,"FIR DC gain");
 d.reset();unsigned peak=0;double max=0;
 for(unsigned i=0;i<100;++i){for(unsigned j=0;j<d.factor;++j)d.push(i==0&&j==d.factor-1?1:0,0);auto y=d.output();if(std::abs(y.left)>max){max=std::abs(y.left);peak=i;}}
 check(peak==d.latency,"FIR latency");
 for(double sr:{44100.,48000.,96000.,192000.}){
  for(auto p:{OutputProfile::clean,OutputProfile::nesFrontLoader,OutputProfile::dmgApprox}){
   AnalogOutput a;a.prepare(sr,p);Stereo y;
   for(int i=0;i<static_cast<int>(sr*.5);++i)y=a.process({.5,0});
   check(std::abs(y.left)<1e-8&&y.right==0,"DC removal and stereo isolation");
  }
  NesInstrument n;n.prepare(sr);ChipOutput<NesInstrument> no;no.prepare(sr,1789773,OutputProfile::clean);no.prime(n);
  for(int i=0;i<256;++i){auto y=no.next(n);check(std::abs(y.left)<1e-12,"primed idle");}
  NesEnvelope e;e.trigger(15,true,false);n.triggerPulse(0,253,2,e,{0,false});
  double rms=0;for(int i=0;i<4096;++i){auto y=no.next(n);check(std::isfinite(y.left)&&y.left==y.right,"NES output");rms+=y.left*y.left;}check(rms>1e-3,"NES audible");
  GbInstrument g;g.prepare(sr);g.routing(1,0);ChipOutput<GbInstrument> go;go.prepare(sr,4194304,OutputProfile::dmgApprox);go.prime(g);
  GbEnvelope ge;ge.trigger(15,0,false);g.triggerPulse(0,1750,2,ge,{0,false});
  rms=0;for(int i=0;i<4096;++i){auto y=go.next(g);check(std::isfinite(y.left)&&y.right==0,"GB output");rms+=y.left*y.left;}check(rms>1e-3,"GB audible");
 }
 std::cout<<"Chip output tests passed\n";
}

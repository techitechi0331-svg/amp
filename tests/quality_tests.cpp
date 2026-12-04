#include "Signal.hpp"
#include <array>
#include <complex>
#include <cstdlib>
#include <iostream>
#include <limits>
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
constexpr int n=2048;
double aliasRatio(ise::Wave w,ise::Quality quality,int bin){
 ise::Oscillator o;o.prepare(48000);std::array<double,n> x{};
 for(auto& v:x)v=o.next(48000.0*bin/n,w,quality,.25);
 // Coherent tone; non-harmonic positive-frequency bins represent folded components.
 double alias=0,fund=0;
 for(int k=1;k<=n/2;++k){
  std::complex<double> z{},phase{1,0},step=std::polar(1.0,-2*std::numbers::pi*k/n);
  for(auto v:x){z+=v*phase;phase*=step;}
  double e=std::norm(z);
  if(k==bin)fund=e;
  if(k%bin!=0)alias+=e;
 }
 check(fund>1e-9,"fundamental present");return alias/fund;
}
double response(double sr,double frequency,ise::FilterMode mode){
 ise::StateVariableFilter f;f.prepare(sr);f.configure(1000,.7071067811865476);
 double in=0,out=0;
 for(int i=0;i<static_cast<int>(sr*.2);++i){
  double x=std::sin(2*std::numbers::pi*frequency*i/sr),y=f.process(x,mode);
  if(i>sr*.1){in+=x*x;out+=y*y;}
 }
 return std::sqrt(out/in);
}
int main(){
 using namespace ise;
 for(auto w:{Wave::triangle,Wave::saw,Wave::pulse})for(int bin:{137,331,613}){
  double raw=aliasRatio(w,Quality::raw,bin),clean=aliasRatio(w,Quality::clean,bin);
  std::cout<<static_cast<int>(w)<<" bin "<<bin<<" raw dBc "<<10*std::log10(raw)<<" clean dBc "<<10*std::log10(clean)<<'\n';
  check(clean<raw*.1,"alias improvement >=10 dB");
 }
 for(double sr:{44100.,48000.,96000.,192000.}){
  check(response(sr,100,FilterMode::lowpass)>.98,"LP passband");
  check(response(sr,10000,FilterMode::lowpass)<.02,"LP stopband");
  check(std::abs(response(sr,1000,FilterMode::lowpass)-.70710678)<.015,"LP cutoff");
  check(response(sr,100,FilterMode::highpass)<.02,"HP stopband");
  check(response(sr,10000,FilterMode::highpass)>.98,"HP passband");
  check(response(sr,1000,FilterMode::notch)<.005,"notch center");
  LinearRamp r;r.prepare(sr,.01,0);r.setTarget(1);
  const int count=static_cast<int>(std::round(sr*.01));
  double last=0;for(int i=0;i<count;++i){double v=r.next();check(v>=last&&v<=1+1e-12,"monotonic ramp");last=v;}
  check(r.current()==1&&r.next()==1,"ramp exact endpoint");r.setTarget(0);r.next();r.setTarget(.5);
  for(int i=0;i<count;++i)r.next();check(r.current()==.5,"retarget endpoint");
  StateVariableFilter f;f.prepare(sr);
  for(int i=0;i<50000;++i){if(i%32==0)f.configure(5+(.45*sr-5)*(i%997)/996.,20);
   auto y=f.next(std::sin(.13*i));check(std::isfinite(y.low)&&std::isfinite(y.high)&&std::isfinite(y.band)&&std::isfinite(y.notch),"modulation stability");}
  f.reset();check(f.next(std::numeric_limits<double>::quiet_NaN()).low==0,"filter invalid input");
 }
 std::cout<<"ISE spectral and signal tests passed\n";
}

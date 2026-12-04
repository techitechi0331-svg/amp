#include "Dsp.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
 using namespace ise;
 check(midiHz(69)==440,"A4");
 check(std::abs(midiHz(81)-880)<1e-9,"octave");
 for(double sr:{44100.,48000.,96000.,192000.}){
  Oscillator o;
  for(auto w:{Wave::sine,Wave::triangle,Wave::saw,Wave::pulse}){
   for(auto q:{Quality::raw,Quality::clean}){
    o.prepare(sr);
    for(int i=0;i<10000;++i){double y=o.next(440,w,q);check(std::isfinite(y)&&std::abs(y)<=2,"oscillator range");}
   }
  }
  o.prepare(sr); int crossings=0; double prev=0;
  for(int i=0;i<static_cast<int>(sr);++i){double y=o.next(440,Wave::sine);if(prev<=0&&y>0)++crossings;prev=y;}
  check(std::abs(crossings-440)<=1,"one-second frequency");
  check(o.next(std::numeric_limits<double>::quiet_NaN(),Wave::pulse)==0,"invalid frequency");
  Envelope e;e.prepare(sr);e.configure({.01,.02,.5,.03});e.noteOn();
  for(int i=0;i<static_cast<int>(sr*.04);++i)e.next();
  check(std::abs(e.next()-.5)<1e-9,"sustain");
  e.noteOff();for(int i=0;i<static_cast<int>(sr*.03)+2;++i)e.next();
  check(!e.active()&&e.next()==0,"release silence");
 }
 Noise15 a,b; int changes=0; double prev=a.next();
 b.next();
 for(int i=0;i<32766;++i){double x=a.next();check(x==b.next(),"noise deterministic");if(x!=prev)++changes;prev=x;}
 check(changes>10000,"noise transitions");
 std::cout<<"ISE DSP smoke tests passed\n";
}

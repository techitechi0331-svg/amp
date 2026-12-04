#pragma once
#include "Dsp.hpp"
#include <cstdint>
namespace ise::chip {
struct HostPosition {
 bool known=false,playing=false,hasPpq=false,hasSamples=false;
 double ppq=0,bpm=120;
 std::int64_t samples=0;
};
struct TransportUpdate {bool reset=false,grid=false;double ppq=0;};
// One update per nonempty audio block; no dependency on JUCE.
class TransportTracker {
 HostPosition previous_{};
 bool enabled_=false;unsigned frames_=0;
 static bool validPpq(const HostPosition& p) noexcept {
  return p.hasPpq&&std::isfinite(p.ppq)&&std::abs(p.ppq)<1e9&&
   std::isfinite(p.bpm)&&p.bpm>=30&&p.bpm<=300;
 }
public:
 void reset() noexcept {*this=TransportTracker{};}
 TransportUpdate update(bool enabled,const HostPosition& p,unsigned frames,double sr) noexcept {
  sr=std::clamp(finiteOr(sr,48000),8000.,384000.);
  TransportUpdate out;out.grid=enabled&&p.known&&p.playing&&validPpq(p);out.ppq=out.grid?p.ppq:0;
  if(enabled&&enabled_&&p.known&&previous_.known){
   out.reset=p.playing!=previous_.playing;
   if(p.playing&&previous_.playing){
    if(p.hasSamples&&previous_.hasSamples){
     const long double delta=static_cast<long double>(p.samples)-static_cast<long double>(previous_.samples);
     out.reset|=std::abs(delta-frames_)>1;
    }
    if(validPpq(p)&&validPpq(previous_)){
     const double a=frames_*std::min(previous_.bpm,p.bpm)/(60*sr);
     const double b=frames_*std::max(previous_.bpm,p.bpm)/(60*sr);
     const double delta=p.ppq-previous_.ppq,tol=2*std::max(previous_.bpm,p.bpm)/(60*sr)+1e-8;
     out.reset|=delta<a-tol||delta>b+tol;
    }
   }
  }
  // Switching synchronization while notes are held is a deliberate reset.
  out.reset|=enabled!=enabled_;
  enabled_=enabled;previous_=p;frames_=frames;return out;
 }
};
}

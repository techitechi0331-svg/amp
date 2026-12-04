#include "Preview.hpp"
#include <iostream>
#include <memory>
#include <cstdlib>
using namespace ise;using namespace ise::chip;
void check(bool pass,const char* why){if(!pass){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 for(double sr:{44100.,48000.,96000.,192000.}){
  auto preview=std::make_unique<Preview>();preview->prepare(sr);
  auto a=std::make_unique<Instrument>(),b=std::make_unique<Instrument>();
  std::array<float,513> l{},r{},x{},y{},dryL{},dryR{};
  for(unsigned mode=0;mode<4;++mode){
   const auto m=static_cast<InstrumentMode>(mode);
   a->prepare(sr,m);b->prepare(sr,m);a->selectPreset(0);b->selectPreset(0);
   preview->configure(mode,0,modernPatch(0),false,1,true);
   const std::array on{MidiEvent{0,EventType::noteOn,0,60,100}};
   check(a->render(l,r,on)&&b->render(x,y,on),"DAW start");
   check(l==x&&r==y,"baseline");
   dryL=l;dryR=r;preview->mix(l,r,1u);double energy=0;
   for(unsigned i=0;i<l.size();++i){check(std::isfinite(l[i])&&std::isfinite(r[i]),"finite preview");energy+=std::pow(l[i]-dryL[i],2)+std::pow(r[i]-dryR[i],2);}
   check(energy>1e-8,"preview audible");
   for(unsigned mask:{3u,2u,0u}){
    check(a->render(l,r)&&b->render(x,y),"host render");
    check(l==x&&r==y,"preview leaves host voice unchanged");
    preview->mix(l,r,mask);
   }
   preview->configure(mode,0,modernPatch(0),false,1,true);
   check(a->render(l,r)&&b->render(x,y),"host after preview reset");
   preview->mix(l,r,0);check(l==x&&r==y,"preview reset silent and isolated");
   if(mode){preview->configure(mode,6,modernPatch(0),false,1,true);l.fill(0);r.fill(0);preview->mix(l,r,1u);double e=0;for(float v:l)e+=v*v;check(e>1e-8,"chip noise preset preview");}
  }
 }
 std::cout<<"Preview isolation tests passed\n";
}

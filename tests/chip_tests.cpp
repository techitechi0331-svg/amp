#include "Nes.hpp"
#include "GameBoy.hpp"
#include <cstdlib>
#include <iostream>
void check(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 using namespace ise::chip;
 check(Nes::mixer(0,0,0,0,0)==0,"zero mixer");
 check(Nes::mixer(15,15,0,0,0)<2*Nes::mixer(15,0,0,0,0),"nonlinear pulse mixer");
 check(Nes::mixer(15,15,15,15,127)>.99&&Nes::mixer(15,15,15,15,127)<1.01,"full scale");
 for(auto region:{NesRegion::ntsc,NesRegion::pal}){
  Nes n;n.prepare(48000,region);int p=n.pulsePeriod(440);double hz=n.clockHz()/(16*(p+1));check(std::abs(hz-440)<2,"NES tuning");
  n.pulse(0,p,2,15,true,true);int edges=0;double prev=0;
  for(int i=0;i<48000;++i){auto v=n.next();check(v.left==v.right&&v.left>=0&&v.left<=1.01,"NES output");if(v.left>.07&&prev<=.07)++edges;prev=v.left;}
  check(std::abs(edges-hz)<2,"NES frequency");
  n.triangle(100,true);for(int i=0;i<100;++i)n.next();n.triangle(100,false);auto t=n.triangleValue();for(int i=0;i<100;++i)n.next();check(t==n.triangleValue(),"triangle holds DAC");
 }
 check(std::abs(131072./(2048-GameBoy::pulseRegister(440))-440)<1,"GB tuning");
 for(double sr:{44100.,48000.,96000.,192000.}){
  GameBoy g;g.prepare(sr);g.routing(1,0);g.pulse(0,GameBoy::pulseRegister(440),2,15,true,true);
  int edges=0;double prev=0;
  for(int i=0;i<static_cast<int>(sr);++i){auto y=g.next();check(y.right==0&&std::abs(y.left)<=1,"GB routing");if(y.left>0&&prev<=0)++edges;prev=y.left;}
  check(std::abs(edges-440)<=2,"GB frequency");
  std::array<unsigned,32> ram{};for(unsigned i=0;i<32;++i)ram[i]=i/2;
  g.setWave(ram);g.routing(4,4);g.wave(GameBoy::waveRegister(220),1,true,true);
  double lo=1,hi=-1;for(int i=0;i<4096;++i){auto y=g.next();check(y.left==y.right,"GB stereo wave");lo=std::min(lo,y.left);hi=std::max(hi,y.left);}
  check(hi>.15&&lo<-.15,"wave RAM audible");
  g.noise(0,0,15,true,true,true);g.routing(8,8);
  for(int i=0;i<10000;++i){auto y=g.next();check(std::isfinite(y.left)&&std::abs(y.left)<=1,"noise finite");}
 }
 Nes a,b;a.prepare(48000);b.prepare(48000);a.noise(3,15,false,true,true);b.noise(3,15,false,true,true);
 for(int i=0;i<4096;++i)check(a.next().left==b.next().left,"deterministic noise");
 std::cout<<"Chip model tests passed\n";
}

#include "Arpeggiator.hpp"
#include "Transport.hpp"
#include <vector>
#include <iostream>
#include <cstdlib>
using namespace ise;using namespace ise::chip;
void check(bool pass,const char* why){if(!pass){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 for(double sr:{44100.,48000.,96000.,192000.}){
  TransportTracker tracker;
  HostPosition p{true,true,true,true,.125,120,1000};
  auto t=tracker.update(true,p,256,sr);check(t.reset&&t.grid,"first grid");
  p.ppq+=256*120/(60*sr);p.samples+=256;
  t=tracker.update(true,p,256,sr);check(!t.reset&&t.grid,"continuous");
  p.ppq+=256*150/(60*sr);p.samples+=256;p.bpm=150;
  t=tracker.update(true,p,256,sr);check(!t.reset,"tempo change");
  p.ppq=-.25;p.samples=100;
  t=tracker.update(true,p,256,sr);check(t.reset&&t.grid,"loop or seek");
  p.playing=false;t=tracker.update(true,p,256,sr);check(t.reset&&!t.grid,"stop");
  t=tracker.update(true,p,256,sr);check(!t.reset&&!t.grid,"stationary stopped");
  p.playing=true;t=tracker.update(true,p,256,sr);check(t.reset&&t.grid,"restart");
  p.known=false;t=tracker.update(true,p,256,sr);check(!t.grid,"missing host fallback");
  // Exact timeline with arbitrary host blocks and negative starting PPQ.
  const auto render=[&](unsigned block,double start){
   Arpeggiator a;a.prepare(sr,{true,120,.5,4,1,ArpOrder::up});
   std::vector<std::pair<int,int>> notes;
   int sample=0;
   auto sink=[&](const MidiEvent& e){if(e.type==EventType::noteOn)notes.emplace_back(sample,e.note);};
   const int total=static_cast<int>(sr*.6);
   for(int begin=0;begin<total;){
    const int n=std::min(static_cast<int>(block),total-begin);
    a.setHostGrid(true,start+begin*2/sr);
    for(sample=begin;sample<begin+n;++sample){
     if(sample==0){a.input({0,EventType::noteOn,0,60,100},sink);a.input({0,EventType::noteOn,0,64,100},sink);}
     a.tick(sink);
    }begin+=n;
   }return notes;
  };
  for(double start:{.125,-.125,0.}){
   const auto a=render(256,start),b=render(113,start);
   check(a==b,"host grid block invariance");
   check(a.size()>=4,"grid notes");
   const double delay=start==0?0:sr/16;
   for(unsigned i=0;i<a.size();++i){
    check(std::abs(a[i].first-(delay+i*sr/8))<=1,"host grid timing");
    check(a[i].second==(i%2?64:60),"grid note order");
   }
  }
 }
 std::cout<<"Transport tests passed\n";
}

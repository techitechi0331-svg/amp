#include "Instrument.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <complex>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>
using namespace ise;
using namespace ise::chip;
namespace {
constexpr unsigned sr=48000, frames=48000, fftN=2048;
struct Metrics {double peak=0,rms=0,dc=0,centroid=0,tailRms=0;unsigned clips=0;bool finite=true;};
void put16(std::ostream& o,std::uint16_t x){o.put(static_cast<char>(x&255));o.put(static_cast<char>(x>>8));}
void put32(std::ostream& o,std::uint32_t x){put16(o,static_cast<std::uint16_t>(x));put16(o,static_cast<std::uint16_t>(x>>16));}
bool wav(const std::filesystem::path& file,const std::vector<float>& l,const std::vector<float>& r){
 std::ofstream o(file,std::ios::binary);const auto size=static_cast<std::uint32_t>(l.size()*4);
 o.write("RIFF",4);put32(o,36+size);o.write("WAVEfmt ",8);put32(o,16);put16(o,1);put16(o,2);put32(o,sr);put32(o,sr*4);put16(o,4);put16(o,16);o.write("data",4);put32(o,size);
 for(unsigned i=0;i<l.size();++i)for(float x:{l[i],r[i]}){
  const auto sample=static_cast<std::int16_t>(std::lround(std::clamp(finiteOr(x,0),-1.,1.)*32767));put16(o,static_cast<std::uint16_t>(sample));
 }
 return bool(o);
}
Metrics analyse(const std::vector<float>& l,const std::vector<float>& r){
 Metrics m;double sq=0,tail=0,dc=0;
 for(unsigned i=0;i<frames;++i)for(float x:{l[i],r[i]}){
  if(!std::isfinite(x)){m.finite=false;continue;}
  m.peak=std::max(m.peak,std::abs(double(x)));if(std::abs(x)>=1)++m.clips;
  if(i<frames/2){sq+=double(x)*x;dc+=x;}if(i>=frames-4800)tail+=double(x)*x;
 }
 m.rms=std::sqrt(sq/frames);m.dc=dc/frames;m.tailRms=std::sqrt(tail/9600);
 std::array<std::complex<double>,fftN> x{};
 // Fixed early window; stereo mean power would mask phase cancellation, so use left channel.
 for(unsigned i=0;i<fftN;++i)x[i]=l[1024+i]*(.5-.5*std::cos(2*std::numbers::pi*i/(fftN-1)));
 for(unsigned i=1,j=0;i<fftN;++i){unsigned bit=fftN>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(x[i],x[j]);}
 for(unsigned n=2;n<=fftN;n*=2){auto root=std::polar(1.,-2*std::numbers::pi/n);for(unsigned i=0;i<fftN;i+=n){std::complex<double> w=1;for(unsigned j=0;j<n/2;++j){auto a=x[i+j],b=x[i+j+n/2]*w;x[i+j]=a+b;x[i+j+n/2]=a-b;w*=root;}}}
 double sum=0,weighted=0;for(unsigned k=1;k<=fftN/2;++k){const double e=std::norm(x[k]);sum+=e;weighted+=e*k*sr/fftN;}m.centroid=sum>1e-20?weighted/sum:0;
 return m;
}
const char* modeName(InstrumentMode m){switch(m){case InstrumentMode::modern:return "modern";case InstrumentMode::nesNtsc:return "nes_ntsc";case InstrumentMode::nesPal:return "nes_pal";default:return "dmg";}}
double db(double x){return 20*std::log10(std::max(x,1e-12));}
}
int main(int argc,char** argv){
 const std::filesystem::path out=argc>1?argv[1]:"preset-audit";std::filesystem::create_directories(out);
 const bool writeAudio=argc>2&&std::string_view(argv[2])=="--wav";
 std::ofstream report(out/"metrics.csv");if(!report)return 2;
 report<<"mode,preset_index,name,scenario,peak_dbfs,rms_dbfs,dc,centroid_hz,tail_rms_dbfs,clipped_samples,finite,suggested_gain_db\n";
 report<<std::setprecision(9);
 bool ok=true;unsigned cases=0;std::vector<float> l(frames),r(frames);
 for(auto mode:{InstrumentMode::modern,InstrumentMode::nesNtsc,InstrumentMode::nesPal,InstrumentMode::dmg}){
  const bool modern=mode==InstrumentMode::modern;
  const unsigned count=modern?static_cast<unsigned>(modernPresets.size()):static_cast<unsigned>(factoryChipPresets.size());
  Instrument instrument;
  for(unsigned p=0;p<count;++p)for(unsigned scenario=0;scenario<2;++scenario){
   instrument.prepare(sr,mode,{},mode==InstrumentMode::dmg?OutputProfile::dmgApprox:modern?OutputProfile::clean:OutputProfile::nesFrontLoader);
   if(!instrument.selectPreset(p))return 3;
   const auto name=modern?std::string_view(modernPresets[p].name):factoryChipPresets[p].name;
   const bool percussive=modern?(modernPresets[p].wave==ModernWave::noise||name.find("Kick")!=std::string_view::npos||name.find("Tom")!=std::string_view::npos):p>=6;
   const int note=percussive?36:60;
   const unsigned countNotes=scenario?(modern?4:percussive?1:3):1;
   std::array<MidiEvent,8> ev{};constexpr std::array<int,4> intervals{0,4,7,12};
   for(unsigned i=0;i<countNotes;++i){
    const int channel=modern?0:percussive?9:static_cast<int>(i);
    ev[i]={0,EventType::noteOn,channel,note+intervals[i],100};
    ev[countNotes+i]={frames/2,EventType::noteOff,channel,note+intervals[i],0};
   }
   if(!instrument.render(l,r,std::span<const MidiEvent>(ev).first(2*countNotes)))return 4;
   auto m=analyse(l,r);
   const double suggested=std::clamp(-32.-db(m.rms),-12.,12.);
   // Silence, nonfinite and sample clipping are hard errors. No claim of perceptual loudness or true peak.
   const bool pass=m.finite&&m.clips==0&&m.peak>1e-6&&m.rms>1e-7;
   ok&=pass;++cases;
   report<<modeName(mode)<<','<<p<<','<<name<<','<<(scenario?"chord":"single")<<','<<db(m.peak)<<','<<db(m.rms)<<','<<m.dc<<','<<m.centroid<<','<<db(m.tailRms)<<','<<m.clips<<','<<m.finite<<','<<suggested<<'\n';
   if(!pass)std::cerr<<"audit failure "<<modeName(mode)<<" "<<p<<" "<<name<<" scenario "<<scenario<<" peak "<<m.peak<<" rms "<<m.rms<<" clips "<<m.clips<<'\n';
   if(writeAudio&&!scenario){auto file=out/(std::string(modeName(mode))+"_"+std::to_string(p)+".wav");if(!wav(file,l,r))return 5;}
  }
 }
 std::cout<<"Preset render cases: "<<cases<<"; output: "<<out.string()<<"; status: "<<(ok?"PASS":"FAIL")<<'\n';
 return ok?0:1;
}

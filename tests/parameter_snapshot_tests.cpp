#include "ParameterSnapshot.hpp"
#include <cstdlib>
#include <iostream>
void check(bool pass,const char* why){if(!pass){std::cerr<<why<<'\n';std::exit(1);}}
int main(){
 ise::ParameterTransaction gate;
 std::array<float,64> current{},saved{};current.fill(1);
 auto reader=[&](std::size_t i){return current[i];};
 check(gate.capture(saved,reader)&&saved==current,"initial snapshot");
 {
  ise::ParameterTransaction::Scope a(gate);
  current[0]=2;
  check(!gate.capture(saved,reader)&&saved[0]==1,"partial write rejected");
  {ise::ParameterTransaction::Scope b(gate);current.fill(2);}
  check(!gate.capture(saved,reader)&&saved[0]==1,"nested write rejected");
 }
 check(gate.capture(saved,reader)&&saved==current,"complete snapshot");
 auto overlap=[&](std::size_t i){
  if(i==32){ise::ParameterTransaction::Scope a(gate);current.fill(3);}
  return current[i];
 };
 check(!gate.capture(saved,overlap)&&saved[0]==2&&saved[63]==2,"interleaved transaction rejected");
 check(gate.capture(saved,reader)&&saved==current,"recovery");
 for(unsigned i=0;i<10000;++i){
  {ise::ParameterTransaction::Scope a(gate);current.fill(float(i));check(!gate.capture(saved,reader),"busy");}
  check(gate.capture(saved,reader)&&saved==current,"published");
 }
 std::cout<<"Parameter snapshot tests passed\n";
}

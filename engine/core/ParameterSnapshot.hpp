#pragma once
#include <atomic>
#include <array>
#include <cstdint>
#include <cstddef>
namespace ise {
// Writers bracket multi-parameter operations; the audio reader makes one
// attempt only, retaining the last complete snapshot on overlap.
class ParameterTransaction {
 std::atomic<unsigned> writers_{0};
 std::atomic<std::uint64_t> revision_{0};
public:
 class Scope {
  ParameterTransaction& owner_;
 public:
  explicit Scope(ParameterTransaction& owner) noexcept:owner_(owner){
   owner_.writers_.fetch_add(1);owner_.revision_.fetch_add(1);
  }
  ~Scope(){owner_.revision_.fetch_add(1);owner_.writers_.fetch_sub(1);}
  Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
 };
 template<std::size_t N,class Reader>
 bool capture(std::array<float,N>& previous,Reader&& read) const noexcept {
  const auto before=revision_.load();
  if(writers_.load()!=0)return false;
  std::array<float,N> candidate{};
  for(std::size_t i=0;i<N;++i)candidate[i]=read(i);
  if(writers_.load()!=0||revision_.load()!=before)return false;
  previous=candidate;return true;
 }
};
}

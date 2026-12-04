#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace ise::chip {
// 0.10.0 Windows audit, run 47392784016, artifact 15872495241.
// Single-note RMS targets -42 dBFS modern and -36 dBFS chip.
// Modern no boost; cap estimated 32 coherent voices at -2 dBFS.
// Chip boost <=3 dB, measured chord peak <=-9 dBFS.
// Round down to 0.01 dB. These are not perceived-loudness offsets.
inline constexpr std::array<double,96> modernGainDb{
 -6.16,-5.58,-6.12,-6.12,-0.61,0.00,-1.33,-0.07,-0.07,-0.07,-0.04,-0.07,-0.07,-0.07,0.00,-0.89,
 -5.83,-5.88,-5.93,-5.98,-6.03,-6.08,-6.13,-6.18,-6.23,-6.27,0.00,-0.02,-2.94,0.00,-4.41,-0.29,
 -0.75,-6.03,-6.46,-3.89,-0.07,-0.07,-0.07,0.00,0.00,-0.07,-0.17,-0.72,-0.06,-1.66,-0.12,-0.18,
 0.00,0.00,0.00,0.00,-0.06,0.00,-0.15,-0.08,-0.22,0.00,0.00,-0.88,0.00,0.00,-1.50,0.00,
 0.00,-1.21,-0.07,-0.07,-0.07,-0.07,-0.07,-0.07,-0.07,-0.51,-0.90,-0.92,-0.04,-0.07,-0.07,-0.07,
 -0.07,-0.61,-0.07,-0.07,-0.03,0.00,0.00,-0.12,0.00,0.00,0.00,0.00,0.00,-0.24,-0.51,-1.09
};
inline constexpr std::array<std::array<double,8>,3> chipGainDb{{
 {-6.82,-5.67,-6.64,-0.23,0.81,2.32,-0.44,-0.47},
 {-6.83,-5.67,-6.64,-1.03,0.01,1.53,-1.45,-1.27},
 {-21.94,-18.39,-20.71,-16.47,-6.15,-13.31,-11.73,-13.18}
}};
inline double dbGain(double db) noexcept{return std::pow(10.,db/20.);}
inline double modernPresetGain(unsigned i) noexcept{return dbGain(modernGainDb[std::min<std::size_t>(i,modernGainDb.size()-1)]);}
inline double chipPresetGain(unsigned mode,unsigned i) noexcept{return dbGain(chipGainDb[std::min(mode,2u)][std::min(i,7u)]);}
}

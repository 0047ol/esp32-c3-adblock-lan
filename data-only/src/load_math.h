#pragma once
#include <stdint.h>

namespace LoadMath {
inline float percent(uint32_t part,uint32_t total) {
  if (!total) return 0;
  if (part>total) part=total;
  return 100.0f * float(part) / float(total);
}
inline float cpu(uint32_t ticks,uint32_t idleTicks) {
  return ticks ? 100.0f-percent(idleTicks,ticks) : 0;
}
inline float rate(uint32_t previous,uint32_t current,uint32_t elapsedMs) {
  return elapsedMs ? float(uint32_t(current-previous))*1000.0f/float(elapsedMs) : 0;
}
}

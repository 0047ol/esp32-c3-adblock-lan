#include "load_math.h"
#include <cassert>
#include <cmath>
#include <limits>
int main() {
  assert(std::fabs(LoadMath::percent(160000,240000)-66.6667f)<0.01f);
  assert(LoadMath::percent(0,240000)==0);
  assert(LoadMath::percent(999,100)==100);
  assert(LoadMath::percent(100,0)==0);
  assert(LoadMath::cpu(1000,1000)==0);
  assert(LoadMath::cpu(1000,0)==100);
  assert(std::fabs(LoadMath::cpu(1000,750)-25.0f)<0.001f);
  assert(LoadMath::cpu(1000,1001)==0);
  assert(LoadMath::cpu(0,0)==0);
  assert(LoadMath::rate(10,25,3000)==5);
  assert(LoadMath::rate(10,25,0)==0);
  assert(LoadMath::rate(std::numeric_limits<uint32_t>::max()-4,5,1000)==10);
}

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace DnsProtocol {
inline uint16_t u16(const uint8_t* p) { return (uint16_t(p[0]) << 8) | p[1]; }
inline bool skipName(const uint8_t* p, size_t n, size_t& i) {
  size_t labels = 0;
  while (i < n && ++labels <= 128) {
    uint8_t l = p[i++];
    if (!l) return true;
    if ((l & 0xc0) == 0xc0) {
      if (i >= n) return false;
      size_t target = ((l & 63) << 8) | p[i++];
      return target >= 12 && target < i-2;
    }
    if (l > 63 || i+l > n) return false;
    i += l;
  }
  return false;
}
inline bool parse(const uint8_t* p, size_t n, char (&domain)[256], uint16_t& type, size_t& end) {
  if (n < 17 || (p[2] & 0xf8) || u16(p+4) != 1 || u16(p+6) || u16(p+8)) return false;
  size_t i = 12, o = 0;
  for (;;) {
    if (i >= n) return false;
    uint8_t l = p[i++];
    if (!l) break;
    if (l > 63 || i+l > n || o+l+(o ? 1 : 0) > 253) return false;
    if (o) domain[o++] = '.';
    for (uint8_t k = 0; k < l; ++k) {
      uint8_t c = p[i++];
      if (c <= 32 || c >= 127 || c == '.') return false;
      domain[o++] = c >= 'A' && c <= 'Z' ? c+32 : c;
    }
  }
  domain[o] = 0;
  if (i+4 > n || u16(p+i+2) != 1) return false;
  type = u16(p+i); end = i+4; i = end;
  uint16_t additional = u16(p+10);
  for (uint16_t k = 0; k < additional; ++k) {
    if (!skipName(p, n, i) || i+10 > n) return false;
    size_t size = u16(p+i+8); i += 10;
    if (i+size > n) return false;
    i += size;
  }
  return i == n;
}
inline size_t error(uint8_t* p, size_t end, uint8_t code, bool question = true) {
  p[2] = 0x80 | (p[2] & 1); p[3] = 0x80 | code;
  p[4] = 0; p[5] = question ? 1 : 0;
  memset(p+6, 0, 6);
  return question ? end : 12;
}
inline size_t blocked(uint8_t* p, size_t capacity, size_t end, uint16_t type) {
  error(p, end, 0);
  size_t bytes = type == 1 ? 4 : (type == 28 ? 16 : 0);
  if (!bytes || end+12+bytes > capacity) return end;
  p[7] = 1;
  const uint8_t answer[] = {0xc0, 12, uint8_t(type >> 8), uint8_t(type), 0, 1, 0, 0, 0, 30, 0, uint8_t(bytes)};
  memcpy(p+end, answer, sizeof(answer)); memset(p+end+12, 0, bytes);
  return end+12+bytes;
}
} // namespace DnsProtocol

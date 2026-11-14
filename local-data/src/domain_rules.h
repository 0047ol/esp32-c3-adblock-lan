#pragma once
#include <stddef.h>
#include <string.h>

namespace DomainRules {
// ASCII DNS names only; international names must first be converted to punycode.
inline bool normalize(const char* input, size_t length, char (&out)[256]) {
  size_t start = 0;
  while (start < length && (input[start] == ' ' || input[start] == '\t' || input[start] == '\r' || input[start] == '\n')) ++start;
  while (length > start && (input[length-1] == ' ' || input[length-1] == '\t' || input[length-1] == '\r' || input[length-1] == '\n')) --length;
  if (length > start && input[length-1] == '.') --length;
  size_t n = length - start;
  bool wildcard = n >= 2 && input[start] == '*' && input[start+1] == '.';
  size_t prefix = wildcard ? 2 : 0;
  if (n <= prefix || n - prefix > 253 || n > 255) return false;
  size_t label = 0, dots = 0;
  for (size_t i = 0; i < n; ++i) {
    char c = input[start+i];
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    out[i] = c;
    if (i < prefix) continue;
    if (c == '.') {
      if (!label || out[i-1] == '-') return false;
      label = 0; ++dots;
    } else {
      if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
      if ((!label && c == '-') || ++label > 63) return false;
    }
  }
  if (!label || out[n-1] == '-' || !dots) return false;
  out[n] = 0;
  return true;
}

inline bool matches(const char* domain, const char* rule) {
  bool wildcard = rule[0] == '*' && rule[1] == '.';
  const char* base = rule + (wildcard ? 2 : 0);
  size_t dn = strlen(domain), rn = strlen(base);
  if (dn == rn) return !wildcard && strcmp(domain, base) == 0;
  return dn > rn && domain[dn-rn-1] == '.' && strcmp(domain+dn-rn, base) == 0;
}
} // namespace DomainRules

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "domain_rules.h"

namespace BlocklistInput {
enum class Format { Auto, Bin, Txt, Json };
struct Sink { virtual bool rule(const char* normalized, size_t size) = 0; virtual ~Sink() {} };
// Incremental TXT/JSON parser. Its memory does not grow with the input list.
class Parser {
  struct Frame {
    char key[64]; uint8_t keySize, state, matched;
    bool object, selected, wrapper, keyOverflow;
  } frames[12] = {};
  Sink& sink;
  Format format;
  char path[128] = {}, token[1024] = {};
  const char* parts[12] = {}; uint8_t partSizes[12] = {}, partCount = 0;
  size_t size = 0;
  bool overflow = false, keyToken = false, selectedToken = false;
  uint8_t depth = 0, root = 0, bom = 0, mode = 0, numberState = 0;
  uint8_t unicodeDigits = 0, utfLeft = 0, utfMin = 0x80, utfMax = 0xbf, literalPos = 0;
  uint16_t unicodeValue = 0, highSurrogate = 0;
  const char* literal = nullptr;
  const char* problem = nullptr;
  unsigned selectedArrays = 0;
  bool fail(const char* reason) { problem = reason; return false; }
  static bool space(uint8_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
  static bool digit(uint8_t c) { return c >= '0' && c <= '9'; }
  static bool equals(const Frame& f, const char* key) {
    return !f.keyOverflow && strlen(key) == f.keySize && !memcmp(f.key, key, f.keySize);
  }
  void append(uint8_t c) {
    size_t capacity = format == Format::Json ? 255 : sizeof(token)-1;
    if (size < capacity) token[size++] = char(c); else overflow = true;
  }
  void appendUnicode(uint32_t c) {
    if (c < 0x80) append(c);
    else if (c < 0x800) { append(0xc0 | (c >> 6)); append(0x80 | (c & 63)); }
    else if (c < 0x10000) { append(0xe0 | (c >> 12)); append(0x80 | ((c >> 6) & 63)); append(0x80 | (c & 63)); }
    else { append(0xf0 | (c >> 18)); append(0x80 | ((c >> 12) & 63)); append(0x80 | ((c >> 6) & 63)); append(0x80 | (c & 63)); }
  }
  bool emit(const char* text, size_t length) {
    char normalized[256];
    if (!DomainRules::normalize(text, length, normalized)) { ++skipped; return true; }
    if (!sink.rule(normalized, strlen(normalized))) return fail("write_failed");
    ++accepted; return true;
  }
  bool textLine() {
    if (overflow) { ++skipped; size = 0; overflow = false; return true; }
    token[size] = 0;
    size_t start = 0, end = size;
    while (start < end && space(token[start])) ++start;
    while (end > start && space(token[end-1])) --end;
    size = 0;
    if (start == end || token[start] == '#' || token[start] == '!' || token[start] == '[' ||
        (token[start] == '/' && start+1 < end && token[start+1] == '/')) return true;
    if (start+1 < end && token[start] == '@' && token[start+1] == '@') return fail("exceptions_not_supported");
    for (size_t i = start; i < end; ++i) if (token[i] == '#') { end = i; break; }
    while (end > start && space(token[end-1])) --end;
    if (end-start >= 2 && token[start] == '|' && token[start+1] == '|') {
      start += 2;
      if (end > start && token[end-1] == '^') --end;
      return emit(token+start, end-start);
    }
    size_t firstEnd = start;
    while (firstEnd < end && !space(token[firstEnd])) ++firstEnd;
    size_t firstSize = firstEnd-start;
    bool hosts = (firstSize == 7 && !memcmp(token+start,"0.0.0.0",7)) ||
                 (firstSize == 9 && !memcmp(token+start,"127.0.0.1",9)) ||
                 (firstSize == 2 && !memcmp(token+start,"::",2)) ||
                 (firstSize == 3 && !memcmp(token+start,"::1",3));
    if (!hosts) return emit(token+start, end-start);
    start = firstEnd;
    while (start < end) {
      while (start < end && space(token[start])) ++start;
      size_t next = start;
      while (next < end && !space(token[next])) ++next;
      if (next > start && !emit(token+start, next-start)) return false;
      start = next;
    }
    return true;
  }
  bool completeValue() { if (!depth) root = 2; return true; }
  bool startValue(uint8_t c) {
    bool selected = depth && !frames[depth-1].object && frames[depth-1].selected;
    if (selected && c != '"') return fail("expected_domain_strings");
    Frame* parent = depth ? &frames[depth-1] : nullptr;
    if (!parent) {
      if (root || (c != '{' && c != '[')) return fail("expected_array_or_object");
      root = 1;
    } else parent->state = parent->object ? 3 : 1;
    if (c == '{' || c == '[') {
      if (depth == 12) return fail("json_too_deep");
      Frame child = {}; child.object = c == '{'; child.matched = 255;
      if (!parent) { child.wrapper = child.object; child.matched = 0; }
      else if (parent->object) {
        child.wrapper = parent->wrapper && equals(*parent,"data") && child.object;
        uint8_t p = parent->matched;
        if (p < partCount && !parent->keyOverflow && parent->keySize == partSizes[p] &&
            !memcmp(parent->key, parts[p], partSizes[p])) child.matched = p+1;
      }
      if (!child.object) {
        if (partCount) child.selected = child.matched == partCount;
        else child.selected = !parent || (parent->object && parent->wrapper &&
          (equals(*parent,"domains") || equals(*parent,"rules") || equals(*parent,"list") || equals(*parent,"data")));
        if (child.selected) ++selectedArrays;
      }
      frames[depth++] = child; return true;
    }
    size = 0; overflow = false;
    if (c == '"') { mode = 1; keyToken = false; selectedToken = selected; utfLeft = 0; return true; }
    if (c == '-' || digit(c)) {
      mode = 4; numberState = c == '-' ? 0 : c == '0' ? 1 : 2; return true;
    }
    if (c == 't' || c == 'f' || c == 'n') {
      mode = 5; literal = c == 't' ? "true" : c == 'f' ? "false" : "null"; literalPos = 1; return true;
    }
    return fail("invalid_json");
  }
  bool json(uint8_t c) {
    if (mode == 6) { if (c != '\\') return fail("invalid_json_surrogate"); mode = 7; return true; }
    if (mode == 7) { if (c != 'u') return fail("invalid_json_surrogate"); mode = 3; unicodeDigits = 0; unicodeValue = 0; return true; }
    if (mode == 1) {
      if (utfLeft) {
        if (c < utfMin || c > utfMax) return fail("invalid_utf8");
        --utfLeft; utfMin = 0x80; utfMax = 0xbf; append(c); return true;
      }
      if (c >= 0x80) {
        utfMin = 0x80; utfMax = 0xbf;
        if (c >= 0xc2 && c <= 0xdf) utfLeft = 1;
        else if (c >= 0xe0 && c <= 0xef) { utfLeft = 2; if (c == 0xe0) utfMin = 0xa0; if (c == 0xed) utfMax = 0x9f; }
        else if (c >= 0xf0 && c <= 0xf4) { utfLeft = 3; if (c == 0xf0) utfMin = 0x90; if (c == 0xf4) utfMax = 0x8f; }
        else return fail("invalid_utf8");
        append(c); return true;
      }
      if (c < 32) return fail("invalid_json_string");
      if (c == '\\') { mode = 2; return true; }
      if (c != '"') { append(c); return true; }
      mode = 0;
      if (keyToken) {
        Frame& f = frames[depth-1]; f.keyOverflow = overflow || size >= sizeof(f.key);
        f.keySize = f.keyOverflow ? 0 : size;
        if (!f.keyOverflow) memcpy(f.key, token, size);
        f.state = 1; return true;
      }
      if (selectedToken) {
        if (overflow) ++skipped;
        else if (!emit(token, size)) return false;
      }
      return completeValue();
    }
    if (mode == 2) {
      mode = 1;
      if (c == 'u') { mode = 3; unicodeDigits = 0; unicodeValue = 0; return true; }
      const char* escapes = "\"\\/bfnrt"; const char* values = "\"\\/\b\f\n\r\t";
      const char* match = c ? strchr(escapes,c) : nullptr;
      if (!match) return fail("invalid_json_escape");
      append(values[match-escapes]); return true;
    }
    if (mode == 3) {
      unsigned value;
      if (digit(c)) value = c-'0';
      else if (c >= 'a' && c <= 'f') value = c-'a'+10;
      else if (c >= 'A' && c <= 'F') value = c-'A'+10;
      else return fail("invalid_json_escape");
      unicodeValue = uint16_t((unicodeValue << 4) | value);
      if (++unicodeDigits == 4) {
        if (highSurrogate) {
          if (unicodeValue < 0xdc00 || unicodeValue > 0xdfff) return fail("invalid_json_surrogate");
          appendUnicode(0x10000UL + ((highSurrogate-0xd800UL) << 10) + unicodeValue-0xdc00);
          highSurrogate = 0; mode = 1;
        } else if (unicodeValue >= 0xd800 && unicodeValue <= 0xdbff) { highSurrogate = unicodeValue; mode = 6; }
        else if (unicodeValue >= 0xdc00 && unicodeValue <= 0xdfff) return fail("invalid_json_surrogate");
        else { appendUnicode(unicodeValue); mode = 1; }
      }
      return true;
    }
    if (mode == 4) {
      if (digit(c)) {
        if (numberState == 0) numberState = c == '0' ? 1 : 2;
        else if (numberState == 1) return fail("invalid_json_number");
        else if (numberState == 3) numberState = 4;
        else if (numberState == 5 || numberState == 6) numberState = 7;
        return true;
      }
      if (c == '.' && (numberState == 1 || numberState == 2)) { numberState = 3; return true; }
      if ((c == 'e' || c == 'E') && (numberState == 1 || numberState == 2 || numberState == 4)) { numberState = 5; return true; }
      if ((c == '+' || c == '-') && numberState == 5) { numberState = 6; return true; }
      if (numberState != 1 && numberState != 2 && numberState != 4 && numberState != 7) return fail("invalid_json_number");
      mode = 0; completeValue(); return json(c);
    }
    if (mode == 5) {
      if (c != uint8_t(literal[literalPos])) return fail("invalid_json_literal");
      if (!literal[++literalPos]) { mode = 0; completeValue(); }
      return true;
    }
    if (space(c)) return true;
    if (c == '}' || c == ']') {
      if (!depth) return fail("invalid_json");
      Frame& f = frames[depth-1];
      if (f.object != (c == '}') || (f.object ? (f.state != 0 && f.state != 3) : (f.state != 0 && f.state != 1))) return fail("invalid_json");
      --depth; return completeValue();
    }
    if (depth) {
      Frame& f = frames[depth-1];
      if (f.object && (f.state == 0 || f.state == 4)) {
        if (c != '"') return fail("invalid_json");
        mode = 1; keyToken = true; utfLeft = 0; size = 0; overflow = false; return true;
      }
      if (f.object && f.state == 1) { if (c != ':') return fail("invalid_json"); f.state = 2; return true; }
      if ((f.object && f.state == 3) || (!f.object && f.state == 1)) {
        if (c != ',') return fail("invalid_json");
        f.state = f.object ? 4 : 2; return true;
      }
    }
    return startValue(c);
  }
public:
  uint32_t accepted = 0, skipped = 0;
  Parser(Format f, Sink& output, const char* field = "") : sink(output), format(f) {
    if (strlen(field) >= sizeof(path)) { fail("invalid_json_path"); return; }
    strcpy(path,field);
    if (*field) {
      char* start = path;
      for (char* p = path;; ++p) {
        if (!*p || *p == '.') {
          if (p == start || p-start > 63 || partCount == 12) { fail("invalid_json_path"); return; }
          parts[partCount] = start; partSizes[partCount++] = p-start;
          if (!*p) break;
          start = p+1;
        } else if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || digit(*p) || *p == '_' || *p == '-')) { fail("invalid_json_path"); return; }
      }
    }
  }
  bool feed(const uint8_t* input, size_t n) {
    if (problem) return false;
    for (size_t i = 0; i < n; ++i) {
      uint8_t c = input[i];
      if (bom < 3) {
        if (!bom && c != 0xef) bom = 3;
        else if ((!bom && c == 0xef) || (bom == 1 && c == 0xbb) || (bom == 2 && c == 0xbf)) { ++bom; continue; }
        else return fail("invalid_bom");
      }
      if (format == Format::Auto) {
        if (space(c)) continue;
        format = c == '{' || c == '[' ? Format::Json : Format::Txt;
      }
      if (format == Format::Json) { if (!json(c)) return false; }
      else if (c == '\n' || c == '\r') { if (!textLine()) return false; }
      else append(c);
    }
    return true;
  }
  bool finish() {
    if (problem) return false;
    if (bom && bom < 3) return fail("invalid_bom");
    if (format == Format::Json) {
      if (mode == 4) { if (!json(' ')) return false; }
      if (mode || depth || root != 2) return fail("incomplete_json");
      if (!selectedArrays) return fail("json_array_not_found");
    } else if (!textLine()) return false;
    return accepted ? true : fail("empty_list");
  }
  const char* error() const { return problem ? problem : ""; }
};
inline uint64_t hash(const char* s, size_t size, bool wildcardPrefix = false) {
  uint64_t h = 0xcbf29ce484222325ULL;
  if (wildcardPrefix) { h = (h ^ '*') * 0x100000001b3ULL; h = (h ^ '.') * 0x100000001b3ULL; }
  for (size_t i = 0; i < size; ++i) h = (h ^ uint8_t(s[i])) * 0x100000001b3ULL;
  return h & ((1ULL << 40)-1);
}
} // namespace BlocklistInput

#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ConfigJson {
// Validate without building a parse tree: the HTTP API stores original bytes.
// No allocations; recursion is limited to 12 container levels.
class JsonSyntax {
 public:
  static bool valid(const char* data, size_t size) {
    JsonSyntax parser(data, size);
    parser.space();
    if (parser.peek() != '{' && parser.peek() != '[') return false;
    if (!parser.value(0)) return false;
    parser.space();
    return parser.position == parser.length;
  }
 private:
  const char* text;
  size_t length, position = 0;
  JsonSyntax(const char* data, size_t size) : text(data), length(size) {}
  char peek() const { return position < length ? text[position] : '\0'; }
  bool eat(char c) {
    if (position >= length || text[position] != c) return false;
    position++; return true;
  }
  void space() {
    while (position < length) {
      char c = peek();
      if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
      position++;
    }
  }
  static bool digit(char c) { return c >= '0' && c <= '9'; }
  bool literal(const char* word) {
    for (; *word; word++) if (!eat(*word)) return false;
    return true;
  }
  bool string() {
    if (!eat('\"')) return false;
    while (position < length) {
      uint8_t c = (uint8_t)text[position++];
      if (c == '\"') return true;
      if (c < 0x20) return false;
      if (c == '\\') {
        if (position >= length) return false;
        c = (uint8_t)text[position++];
        if (c == 'u') {
          for (int i = 0; i < 4; i++) {
            if (position >= length) return false;
            char h = text[position++];
            if (!digit(h) && !(h >= 'a' && h <= 'f') && !(h >= 'A' && h <= 'F')) return false;
          }
        } else if (c != '\"' && c != '\\' && c != '/' && c != 'b' && c != 'f' && c != 'n' && c != 'r' && c != 't') return false;
      } else if (c >= 0x80) {
        // Reject invalid/overlong UTF-8, surrogate code points and > U+10FFFF.
        int extra = c >= 0xc2 && c <= 0xdf ? 1 : c >= 0xe0 && c <= 0xef ? 2 : c >= 0xf0 && c <= 0xf4 ? 3 : -1;
        if (extra < 0 || position + extra > length) return false;
        uint8_t next = (uint8_t)text[position];
        if ((c == 0xe0 && next < 0xa0) || (c == 0xed && next >= 0xa0) ||
            (c == 0xf0 && next < 0x90) || (c == 0xf4 && next >= 0x90)) return false;
        while (extra--) if (((uint8_t)text[position++] & 0xc0) != 0x80) return false;
      }
    }
    return false;
  }
  bool number() {
    eat('-');
    if (!eat('0')) {
      if (peek() < '1' || peek() > '9') return false;
      while (digit(peek())) position++;
    }
    if (eat('.')) {
      if (!digit(peek())) return false;
      while (digit(peek())) position++;
    }
    if (eat('e') || eat('E')) {
      if (!eat('+')) eat('-');
      if (!digit(peek())) return false;
      while (digit(peek())) position++;
    }
    return true;
  }
  bool container(bool object, unsigned depth) {
    if (depth >= 12) return false;
    position++;
    space();
    char close = object ? '}' : ']';
    if (eat(close)) return true;
    do {
      space();
      if (object) {
        if (!string()) return false;
        space();
        if (!eat(':')) return false;
      }
      if (!value(depth + 1)) return false;
      space();
      if (eat(close)) return true;
    } while (eat(','));
    return false;
  }
  bool value(unsigned depth) {
    space();
    switch (peek()) {
      case '{': return container(true, depth);
      case '[': return container(false, depth);
      case '\"': return string();
      case 't': return literal("true");
      case 'f': return literal("false");
      case 'n': return literal("null");
      default: return number();
    }
  }
};
} // namespace ConfigJson

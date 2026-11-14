#include <assert.h>
#include <array>
#include <random>
#include <string>
#include <vector>
#include "domain_rules.h"
#include "dns_protocol.h"

static std::vector<uint8_t> query(const std::string& name, unsigned type = 1) {
  std::vector<uint8_t> p = {0x12, 0x34, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0};
  size_t start = 0;
  for (;;) {
    auto end = name.find('.', start);
    if (end == std::string::npos) end = name.size();
    p.push_back(end-start);
    p.insert(p.end(), name.begin()+start, name.begin()+end);
    if (end == name.size()) break;
    start = end+1;
  }
  p.insert(p.end(), {0, uint8_t(type >> 8), uint8_t(type), 0, 1});
  return p;
}
int main() {
  char normalized[256];
  const char* valid[] = {"example.com", "*.example.com", " WWW.Example.COM. \r\n", "xn--fiqs8s.example", "a-b.x1"};
  for (auto s : valid) assert(DomainRules::normalize(s, strlen(s), normalized));
  assert(DomainRules::normalize(valid[2], strlen(valid[2]), normalized));
  assert(std::string(normalized) == "www.example.com");
  const char* invalid[] = {"", "*", "*.com", "*.*.example.com", "a*.example.com", ".example.com", "example..com", "example.com..", "https://example.com", "example.com/path", "example.com:80", "-bad.com", "bad-.com", "bad_foo.com", "a.com\nother.com"};
  for (auto s : invalid) assert(!DomainRules::normalize(s, strlen(s), normalized));
  std::string longLabel(64, 'a'); longLabel += ".com";
  assert(!DomainRules::normalize(longLabel.data(), longLabel.size(), normalized));
  std::string embedded("a.com\0.evil", 11);
  assert(!DomainRules::normalize(embedded.data(), embedded.size(), normalized));
  std::string longest = std::string(63,'a')+'.'+std::string(63,'b')+'.'+std::string(63,'c')+'.'+std::string(61,'d');
  assert(longest.size() == 253);
  assert(DomainRules::normalize(longest.data(), longest.size(), normalized));
  assert(DomainRules::normalize(("*."+longest).data(), 255, normalized));
  longest += 'd'; assert(!DomainRules::normalize(longest.data(), longest.size(), normalized));
  for (auto name : {"example.com", "a.example.com", "www.example.com", "a.b.c.example.com"})
    assert(DomainRules::matches(name, "example.com"));
  for (auto name : {"a.example.com", "www.example.com", "a.b.c.example.com"})
    assert(DomainRules::matches(name, "*.example.com"));
  assert(!DomainRules::matches("example.com", "*.example.com"));
  for (auto name : {"badexample.com", "example.com.evil", "com", "www.badexample.com"}) {
    assert(!DomainRules::matches(name, "example.com"));
    assert(!DomainRules::matches(name, "*.example.com"));
  }
  assert(!DomainRules::matches("example.com", "www.example.com"));

  char domain[256]; uint16_t type; size_t end;
  const uint8_t root[] = {0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 48, 0, 1};
  assert(DnsProtocol::parse(root, sizeof(root), domain, type, end) && domain[0] == 0 && type == 48);
  auto p = query("WWW.Example.COM");
  assert(DnsProtocol::parse(p.data(), p.size(), domain, type, end));
  assert(std::string(domain) == "www.example.com" && type == 1 && end == p.size());
  for (size_t n = 0; n < p.size(); ++n) assert(!DnsProtocol::parse(p.data(), n, domain, type, end));
  for (auto change : {std::array<int,2>{2,0x81}, {2,0x09}, {5,2}, {7,1}, {9,1}, {12,64}, {12,0xc0}}) {
    auto bad = p; bad[change[0]] = change[1];
    assert(!DnsProtocol::parse(bad.data(), bad.size(), domain, type, end));
  }
  auto bad = p; bad.at(bad.size()-1) = 3; assert(!DnsProtocol::parse(bad.data(), bad.size(), domain, type, end));
  // An EDNS OPT record is legal and kept on forwarding, stripped on sinkhole answers.
  auto edns = p; edns[11] = 1;
  edns.insert(edns.end(), {0, 0, 41, 4, 208, 0, 0, 0, 0, 0, 0});
  assert(DnsProtocol::parse(edns.data(), edns.size(), domain, type, end));
  assert(end == p.size());
  edns.back() = 1; assert(!DnsProtocol::parse(edns.data(), edns.size(), domain, type, end));
  for (unsigned qtype : {1, 28, 16, 65}) {
    auto q = query("a.example.com", qtype);
    assert(DnsProtocol::parse(q.data(), q.size(), domain, type, end));
    std::array<uint8_t, 512> buffer; buffer.fill(0xa5);
    memcpy(buffer.data(), q.data(), q.size());
    size_t n = DnsProtocol::blocked(buffer.data(), buffer.size()-1, end, type);
    size_t bytes = qtype == 1 ? 4 : qtype == 28 ? 16 : 0;
    assert(n == end+(bytes ? 12+bytes : 0));
    assert(buffer[0] == 0x12 && buffer[1] == 0x34 && buffer[2] == 0x81 && buffer[3] == 0x80);
    assert(buffer[7] == (bytes ? 1 : 0) && buffer[11] == 0 && buffer.back() == 0xa5);
    for (size_t i = end+12; i < n; ++i) assert(buffer[i] == 0);
    assert(DnsProtocol::error(buffer.data(), end, 2) == end && buffer[3] == 0x82);
  }
  // Host-side malformed datagram corpus: bounds and termination under arbitrary bytes.
  std::mt19937 rng(20261106);
  for (int test = 0; test < 20000; ++test) {
    std::vector<uint8_t> bytes(rng()%1537);
    for (auto& b : bytes) b = rng();
    if (bytes.size() >= 12 && test%2) { bytes[2] = 1; memset(bytes.data()+4, 0, 8); bytes[5] = 1; }
    DnsProtocol::parse(bytes.data(), bytes.size(), domain, type, end);
  }
}

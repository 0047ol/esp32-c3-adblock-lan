#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "dns_protocol.h"

// Bounded, nonblocking UDP failover. Transport owns sockets and allocation;
// scratch is the existing shared DNS datagram buffer, never another full copy.
namespace DnsForwarder {
template<size_t ResolverCount, class Transport>
class Pool {
 public:
  static_assert(ResolverCount > 0 && ResolverCount <= 16, "resolver mask capacity");
  static constexpr size_t Slots = 8;
  static constexpr size_t InlineBytes = 288; // longest question + ordinary EDNS OPT
  static constexpr size_t MaxBytes = 1536;
  static constexpr size_t ExtraBudget = 2048; // shared transient heap, not per slot
  static constexpr uint32_t RetryMs = 250;
  static constexpr uint32_t DeadlineMs = 3000;
  static constexpr uint32_t CooldownMs = 30000;

  Pool(Transport& transport, uint8_t* scratch): io(transport), buffer(scratch) {}
  Pool(const Pool&) = delete;
  Pool& operator=(const Pool&) = delete;
  ~Pool() { for (auto& p : pending) release(p); }

  void submit(const uint8_t* data, size_t bytes, size_t end,
              uint32_t ip, uint16_t port, uint32_t now) {
    Pending* slot = nullptr;
    for (auto& p : pending) if (!p.active) { slot = &p; break; }
    if (!slot || end < 12 || end > InlineBytes || end > bytes || bytes > MaxBytes) {
      reject(data, end, ip, port); return;
    }
    auto& p = *slot;
    const size_t extra = bytes > InlineBytes ? bytes-InlineBytes : 0;
    if (extra && (extra > ExtraBudget-extraUsed || !(p.extra = io.allocate(extra)))) {
      reject(data, end, ip, port); return;
    }
    extraUsed += extra;
    p.bytes = bytes; p.end = end; p.ip = ip; p.port = port;
    p.clientId = DnsProtocol::u16(data); p.started = now;
    p.sent = p.rejected = 0;
    memcpy(p.query, data, bytes < InlineBytes ? bytes : InlineBytes);
    if (extra) memcpy(p.extra, data+InlineBytes, extra);
    // Active transactions have distinct IDs even when clients reuse theirs.
    bool duplicate;
    do {
      p.wireId = io.randomId(); duplicate = false;
      for (const auto& other : pending)
        if (other.active && other.wireId == p.wireId) duplicate = true;
    } while (duplicate);
    p.active = true;
    advance(p, now);
  }

  // Returns false for unsolicited, mismatched or malformed replies. NXDOMAIN
  // is a terminal answer; transient resolver errors try a different provider.
  bool receive(size_t source, const uint8_t* data, size_t bytes, uint32_t now) {
    if (source >= ResolverCount || bytes < 12 || bytes > MaxBytes ||
        !(data[2] & 0x80) || (data[2] & 0x78) || DnsProtocol::u16(data+4) != 1)
      return false;
    const uint16_t bit = uint16_t(1u << source);
    for (auto& p : pending) {
      if (!p.active || !(p.sent & bit) || (p.rejected & bit) ||
          DnsProtocol::u16(data) != p.wireId || bytes < p.end ||
          memcmp(data+12, p.query+12, p.end-12)) continue;
      const uint8_t code = data[3] & 15;
      if (code != 0 && code != 3) {
        p.rejected |= bit; markFailed(source, now);
        if (source == p.last) advance(p, now);
        else if (p.sent == AllResolvers && !(p.sent & ~p.rejected)) fail(p);
        return true;
      }
      unhealthy &= ~bit; preferred = source;
      if (data != buffer) memcpy(buffer, data, bytes);
      buffer[0] = p.clientId >> 8; buffer[1] = p.clientId;
      io.reply(p.ip, p.port, buffer, bytes);
      release(p);
      return true;
    }
    return false;
  }

  bool tick(uint32_t now) {
    bool did = false;
    for (auto& p : pending) if (p.active) {
      if (uint32_t(now-p.started) >= DeadlineMs) {
        markFailed(p.last, now); fail(p); did = true;
      } else if (uint32_t(now-p.lastSent) >= RetryMs && p.sent != AllResolvers) {
        markFailed(p.last, now); advance(p, now); did = true;
      }
    }
    return did;
  }

  size_t activeCount() const {
    size_t count = 0; for (const auto& p : pending) count += p.active;
    return count;
  }
  size_t extraBytes() const { return extraUsed; }
  size_t preferredResolver() const { return preferred; }

 private:
  static constexpr uint16_t AllResolvers = uint16_t((1u << ResolverCount)-1u);
  struct Pending {
    bool active = false;
    uint8_t last = 0;
    uint16_t wireId = 0, clientId = 0, port = 0, end = 0, bytes = 0;
    uint16_t sent = 0, rejected = 0;
    uint32_t ip = 0, started = 0, lastSent = 0;
    uint8_t query[InlineBytes] = {};
    uint8_t* extra = nullptr;
  };
  Transport& io;
  uint8_t* buffer;
  Pending pending[Slots] = {};
  uint32_t failedAt[ResolverCount] = {};
  uint16_t unhealthy = 0;
  uint8_t preferred = 0;
  size_t extraUsed = 0;

  void release(Pending& p) {
    if (p.extra) {
      io.deallocate(p.extra);
      extraUsed -= p.bytes-InlineBytes;
      p.extra = nullptr;
    }
    p.active = false;
  }
  void reject(const uint8_t* data, size_t end, uint32_t ip, uint16_t port) {
    if (end < 12 || end > InlineBytes) return;
    if (data != buffer) memcpy(buffer, data, end);
    io.reply(ip, port, buffer, DnsProtocol::error(buffer, end, 2));
  }
  void fail(Pending& p) {
    memcpy(buffer, p.query, p.end);
    io.reply(p.ip, p.port, buffer, DnsProtocol::error(buffer, p.end, 2));
    release(p);
  }
  void markFailed(size_t index, uint32_t now) {
    unhealthy |= uint16_t(1u << index); failedAt[index] = now;
  }
  int choose(const Pending& p, uint32_t now) const {
    // Healthy unused candidates first; if all have failed, still probe them.
    // A temporarily bad network must not disable every resolver for 30 s.
    for (int pass = 0; pass < 2; ++pass)
      for (size_t step = 0; step < ResolverCount; ++step) {
        size_t index = (preferred+step) % ResolverCount;
        uint16_t bit = uint16_t(1u << index);
        if (p.sent & bit) continue;
        if (pass == 0 && (unhealthy & bit) && uint32_t(now-failedAt[index]) < CooldownMs)
          continue;
        return index;
      }
    return -1;
  }
  void advance(Pending& p, uint32_t now) {
    // At most ResolverCount send attempts; no wait, delay, Flash write or probe.
    for (;;) {
      int index = choose(p, now);
      if (index < 0) {
        // All candidates were tried, but a slower earlier provider may still
        // answer. Keep it until the common deadline instead of failing early.
        if (!(p.sent & ~p.rejected)) fail(p);
        return;
      }
      p.last = index; p.lastSent = now; p.sent |= uint16_t(1u << index);
      memcpy(buffer, p.query, p.bytes < InlineBytes ? p.bytes : InlineBytes);
      if (p.extra) memcpy(buffer+InlineBytes, p.extra, p.bytes-InlineBytes);
      buffer[0] = p.wireId >> 8; buffer[1] = p.wireId;
      if (io.send(index, buffer, p.bytes)) return;
      p.rejected |= uint16_t(1u << index); markFailed(index, now);
    }
  }
};
} // namespace DnsForwarder

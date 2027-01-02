#pragma once
#include <bit>
#include <cstdint>

namespace bv {
// Uniform subdivisions, counted from the start of the take (PPQ zero in a DAW).
// A cleared bit is a rest. Zero slots selects the original free-practice grid.
struct Pattern {
  int beats=1, slots=0;
  std::uint32_t mask=0;
  bool guide=false;
  bool operator==(const Pattern&) const = default;
  static constexpr std::uint32_t all(int n) { return n==32 ? UINT32_MAX : (1u<<n)-1; }
  bool valid() const {
    return beats>=1 && beats<=4 && slots>=1 && slots<=32 && mask && !(mask & ~all(slots));
  }
  int index(std::int64_t step) const { return int((step%slots+slots)%slots); }
  bool plays(std::int64_t step) const { return mask & (1u<<index(step)); }
  std::int64_t quarter(std::int64_t step) const {
    const auto n=step*beats;
    return n/slots-(n%slots<0);
  }
  std::uint64_t pack() const {
    return valid() ? mask | (std::uint64_t(slots | (beats<<6) | (int(guide)<<9))<<32) : 0;
  }
  static Pattern unpack(std::uint64_t word) {
    Pattern p{int(word>>38&7),int(word>>32&63),std::uint32_t(word),bool(word>>41&1)};
    return p.valid() ? p : Pattern{};
  }
};

// cursor is the first unclaimed cell. Closing a window never penalizes
// the timing average. Skip whole cycles arithmetically on large gaps.
struct PatternScore {
  std::int64_t cursor=0;
  unsigned miss=0, extra=0;
  void advance(Pattern p,std::int64_t until) {
    if (until<=cursor) return;
    const auto cycles=(until-cursor)/p.slots;
    miss+=unsigned(cycles)*std::popcount(p.mask);
    cursor+=cycles*p.slots;
    while (cursor<until) miss+=p.plays(cursor++);
  }
  bool claim(Pattern p,std::int64_t step) {
    advance(p,step);
    if (step<cursor || !p.plays(step)) { ++extra; return false; }
    cursor=step+1;
    return true;
  }
};
}

#pragma once

#include "Pattern.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace bv {
// Restore patterns from 0.6 as editable beat selections.
constexpr unsigned restoreRhythm(unsigned value) {
  if (value>255) return 0;
  const unsigned pattern=value&7;
  if (pattern==4 || pattern==5) return (value&8) | ((pattern==4 ? 10u : 1u)<<4);
  return value;
}
enum class Mode { First, Internal, Host, Measure };
enum class State { Waiting, Running, Missing, Paused, Stereo, Unstable, Measured };

struct Settings {
  int bpm = 120;
  int division = 1; // steps per quarter note
  int gateDb = -36;
  Mode mode = Mode::First;
  int offset = 0; // tenths of a millisecond, positive for late input
  // Editor-only profile memory. The audio thread receives the active pair.
  bool mic = false;
  int otherGateDb = -30, otherOffset = 0;
  unsigned analysis = 0; // 0 both, 1 or 2 isolates one input
  bool autoDelay = false;
  bool swing = false; // swing eighths, two scored slots per quarter
  static constexpr int swingCode=5;
  // 0 retains exact triplet swing. 1..13 represent 55..67 percent.
  int swingIndex=0, targetMs=0;
  // 0 = Tight (±10 ms / >25 ms), 1 = Normal (±15 ms / >30 ms), 2 = Easy (±20 ms / >40 ms).
  int tolerance = 1;
  Pattern pattern{};
  std::int64_t quarter(std::int64_t step) const {
    return pattern.slots ? pattern.quarter(step) : step/division-(step%division<0);
  }
  int pocketMs() const { return tolerance == 0 ? 10 : tolerance == 2 ? 20 : 15; }
  int alertMs() const { return tolerance == 0 ? 25 : tolerance == 2 ? 40 : 30; }
  int split() const { return swingIndex ? 3*(54+swingIndex) : 200; }
  int playbackCode() const { return gridCode() | (swingIndex<<3); }
  int gridCode() const { return swing ? swingCode : division; }
  void setGrid(int code) {
    pattern={};
    swing=code==swingCode;
    division=swing ? 2 : code;
  }
  const char* gridName() const {
    if (pattern.slots) return pattern.beats==2 && pattern.slots==3 && pattern.mask==7 ? "1/4T" : "CUSTOM";
    return swing ? "SWING" : division==3 ? "1/8T" : division==4 ? "1/16" : division==2 ? "1/8" : "1/4";
  }
  // 300 ticks per quarter represent both whole percentages and exact triplets.
  std::int64_t swingTick(std::int64_t step) const {
    return step*150 + (step%2 ? split()-150 : 0);
  }
  double beatForStep(std::int64_t step) const {
    if (pattern.slots) return double(step)*pattern.beats/pattern.slots;
    return swing ? swingTick(step)/300. : double(step)/division;
  }
  void selectMic(bool enabled) {
    if (mic == enabled) return;
    std::swap(gateDb, otherGateDb);
    std::swap(offset, otherOffset);
    mic = enabled;
  }
  bool operator==(const Settings&) const = default;
};

struct Hit {
  std::int64_t sample;
  std::int64_t step;
  double deltaMs;
  bool reference;
  bool newSegment = false;
};

// Host position at frame zero, in quarter notes. Never reuse a missing context.
struct Transport {
  double ppq = 0, bpm = 0, increment = 0;
  bool playing = false;

  double position(double frame, int hz) const {
    return ppq + frame * (bpm + (frame - 1) * increment * 0.5) / (60.0 * hz);
  }

  State state(int frames) const {
    const double end = bpm + frames * increment;
    if (!std::isfinite(ppq) || std::abs(ppq) > 1e10 ||
        !(bpm >= 1 && bpm <= 1000 && end >= 1 && end <= 1000))
      return State::Missing;
    return playing ? State::Running : State::Paused;
  }
};

// Map beat positions to samples across tempo changes. Only changes consume
// slots, so a long run at constant tempo occupies one entry. Outside the
// known interval extend the boundary tempo, never extrapolate a ramp.
class HostTimeline {
  struct Span {
    std::int64_t start = 0;
    Transport time;
  };
  static constexpr unsigned capacity = 32;
  std::array<Span, capacity> spans{};
  unsigned count = 0, newest = 0;
  std::int64_t end = 0;
  double endBeat = 0, endTempo = 0;

  const Span& back(unsigned age) const {
    return spans[(newest + capacity - age) % capacity];
  }

  double beatAt(double sample, int hz) const {
    if (sample >= end) return endBeat + (sample-end)*endTempo/(60.*hz);
    for (unsigned i=0; i<count; ++i) {
      const auto& s = back(i);
      if (sample >= s.start) return s.time.position(sample-s.start, hz);
    }
    const auto& first = back(count-1);
    return first.time.ppq + (sample-first.start)*first.time.bpm/(60.*hz);
  }

  double sampleAt(double beat, int hz) const {
    if (beat >= endBeat) return end + (beat-endBeat)*(60.*hz)/endTempo;
    for (unsigned i=0; i<count; ++i) {
      const auto& s = back(i);
      const double area = (beat-s.time.ppq)*(60.*hz);
      if (area < 0 && i+1 < count) continue;
      if (area <= 0 || s.time.increment == 0) return s.start + area/s.time.bpm;
      // Invert position(n) using the stable root of
      // area = n * (bpm - increment/2) + increment * n^2 / 2.
      const double b = s.time.bpm - s.time.increment*0.5;
      const double root = std::sqrt(std::max(0., b*b + 2*s.time.increment*area));
      return s.start + 2*area/(b+root);
    }
    return 0; // match is called only after append
  }

public:
  double nextBeat() const { return endBeat; }

  void append(std::int64_t start, int frames, int hz, Transport time) {
    if (!count || back(0).time.increment != time.increment ||
        std::abs(endTempo-time.bpm) > 1e-9 ||
        std::abs(back(0).time.position(start-back(0).start,hz)-time.ppq) > 1e-8) {
      newest = (newest+1) % capacity;
      spans[newest] = {start,time};
      count = std::min(capacity,count+1);
    }
    end = start + frames;
    endBeat = time.position(frames,hz);
    endTempo = time.bpm + frames*time.increment;
  }

  Hit match(std::int64_t sample, int hz, Settings settings) const {
    const double corrected = sample - (settings.offset + settings.targetMs*10) * double(hz) / 10000.;
    const double beat=beatAt(corrected,hz);
    const double whole=std::floor(beat);
    const double index=settings.pattern.slots ? beat*settings.pattern.slots/settings.pattern.beats : settings.swing ? 2*whole+int(beat-whole>=settings.split()/300.) : beat*settings.division;
    const auto step = static_cast<std::int64_t>(std::floor(index));
    const double left = corrected - sampleAt(settings.beatForStep(step),hz);
    const double right = corrected - sampleAt(settings.beatForStep(step+1),hz);
    // Nearest in elapsed time. Preserve round-away-from-zero for exact ties.
    const bool next = std::abs(right) < std::abs(left) ||
      (std::abs(right) == std::abs(left) && beat >= 0);
    return {sample, step + next, (next ? right : left)*1000./hz, false};
  }
};

// Measure the relative delay between an external direct signal on L and its
// return on R. Reject inconsistent groups rather than learning a player's bias.
class DelayMeter {
  std::array<int, 5> values{};
  std::int64_t cursor = 0, left = -1, ready = 0;
  bool highL = false, highR = false;
  int count = 0;
public:
  State state = State::Waiting;
  int offset = 0;
  int progress() const { return count; }

  template<class T>
  void process(T* const* in, int channels, int frames, int hz, float gate, bool loop=false) {
    if (state == State::Measured || state == State::Unstable) return;
    if (!loop && channels < 2) {
      *this = {};
      state = State::Stereo;
      return;
    }
    state = State::Running;
    for (int i = 0; i < frames; ++i, ++cursor) {
      // A duplex stream emits a 120 BPM pulse at frame zero and every
      // half-second thereafter. Skip the first to let the device settle.
      if (loop && cursor+1>=4*hz) { state=State::Unstable; return; }
      const bool l=loop ? cursor>0 && (2*cursor)%hz<=1
                        : std::abs(in[0][i])>=gate;
      const bool r=std::abs(in[loop?0:1][i])>=gate;
      if (cursor >= ready && l && !highL) {
        left = cursor;
        ready = cursor + hz / 4;
      }
      if (left >= 0 && cursor - left > hz * 150 / 1000) left = -1;
      if (left >= 0 && r && !highR) {
        values[count++] = int(std::lround((cursor - left) * 10000.0 / hz));
        left = -1;
        if (count == int(values.size())) {
          std::sort(values.begin(), values.end());
          offset = values[2];
          state = values[3] - values[1] <= 10 ? State::Measured : State::Unstable;
          return;
        }
      }
      highL = l;
      highR = r;
    }
  }
};
} // namespace bv

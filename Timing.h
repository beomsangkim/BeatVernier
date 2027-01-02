#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

#include "Onset.h"
#include "Noise.h"
#include "Guide.h"

namespace bv {
// Calculate absolute positions from the origin. Never accumulate rounded periods.
class Grid {
  std::int64_t rate, stepsPerMinute;
  int split, span;
public:
  Grid(int hz, Settings s) : rate(hz), stepsPerMinute(s.bpm * (s.pattern.slots ? s.pattern.slots : s.swing ? 300 : s.division)), split(s.swing ? s.split() : 0), span(s.pattern.beats) {}

  std::int64_t position(std::int64_t step) const {
    if (split) step=step*150+(step%2 ? split-150 : 0);
    const auto bias = step < 0 ? -stepsPerMinute / 2 : stepsPerMinute / 2;
    return (step * rate * 60 * span + bias) / stepsPerMinute;
  }

  // Inverse of position() for a non-negative playback cursor. Use the
  // same nearest-sample boundaries for UI transitions and click synthesis.
  std::int64_t stepAt(std::int64_t frame) const {
    const auto slot=(frame*stepsPerMinute + (stepsPerMinute-1)/2)/(rate*60*span);
    return split ? slot/300*2+(slot%300>=split) : slot;
  }

  Hit match(std::int64_t origin, std::int64_t sample) const {
    const auto offset = sample - origin;
    if (split) {
      const auto quarter=std::int64_t(std::floor(double(offset)*stepsPerMinute/(rate*18000)));
      auto step=quarter*2;
      auto error=offset-position(step);
      for (auto k=step+1;k<=quarter*2+2;++k) {
        const auto candidate=offset-position(k);
        if (std::abs(candidate)<std::abs(error) ||
            (std::abs(candidate)==std::abs(error) && offset>=0)) {
          step=k;
          error=candidate;
        }
      }
      return {sample,step,error*1000./rate,false};
    }
    const auto step = (offset * stepsPerMinute + (offset < 0 ? -rate : rate) * 30 * span) / (rate * 60 * span);
    return {sample, step, (offset - position(step)) * 1000.0 / rate, false};
  }
};

class Analyzer {
  Grid grid{48000, {}};
  Settings settings;
  int rate = 0;
  PatternScore score{};
  int phaseSlot=0;
  bool tracking = false, segment = false;
  std::int64_t cursor = 0, origin = 0;
  bool anchored=false;
  std::int64_t firstScoredFrame=0;
  int holdoff = 0;
  OnsetDetector detector;
  HostTimeline timeline;

public:
  void reset(int hz, Settings s, std::int64_t start=0, std::int64_t lead=0) {
    *this = Analyzer{};
    grid = Grid(hz, s);
    settings = s;
    rate = hz;
    cursor=start;
    firstScoredFrame=0;
    if (s.mode == Mode::Internal) {
      anchored=true;
      origin = lead;
      if (s.pattern.slots && start>lead) score.cursor=grid.stepAt(start-lead-1)+1;
      if (lead > 0) {
        const auto delay = std::llround((s.offset+10*s.targetMs) * double(hz) / 10000.0);
        const auto halfStep = std::max<std::int64_t>(0, -grid.position(-1) / 2);
        const auto pre = std::min<std::int64_t>(halfStep, std::int64_t(hz) * 120 / 1000);
        firstScoredFrame = std::max<std::int64_t>(0, lead + delay - pre);
      }
    }
    detector.reset(hz, s.gateDb);
    // Keep fast sixteenths available even if the displayed grid is coarser.
    holdoff = std::min(hz * 70 / 1000, hz * 9 / s.bpm);
    if (s.pattern.slots)
      holdoff = std::min(holdoff, int(hz * 30.0 * s.pattern.beats / (double(s.bpm) * s.pattern.slots)));
  }

  std::int64_t now() const { return cursor; }
  PatternScore patternScore() const { return score; }
  int currentSlot() const { return phaseSlot; }

  // One-based sixteenth-note phase, zero before a reference is established.
  unsigned phase() const {
    if (settings.swing && (settings.mode==Mode::Host || (anchored && cursor>=origin))) {
      const double beat = timeline.nextBeat();
      const auto step=settings.mode==Mode::Host ?
        std::int64_t(2*std::floor(beat)+(beat-std::floor(beat)>=settings.split()/300.)) :
        grid.stepAt(cursor-origin);
      return 1+unsigned((step%8+8)%8)*2;
    }
    if ((settings.division==3) && (settings.mode==Mode::Host || (anchored && cursor>=origin))) {
      const auto step=settings.mode==Mode::Host ?
        std::int64_t(std::floor(timeline.nextBeat()*3)) : Grid(rate,{settings.bpm,3}).stepAt(cursor-origin);
      const int slot=int((step%12+12)%12);
      return 1+4*(slot/3)+slot%3;
    }
    if (settings.mode == Mode::Host) {
      const auto tick = static_cast<std::int64_t>(std::floor(timeline.nextBeat() * 4));
      return unsigned((tick % 16 + 16) % 16) + 1;
    }
    if (!anchored || cursor < origin) return 0;
    return unsigned(((cursor - origin) * settings.bpm / (rate * 15)) % 16) + 1;
  }

  template<class T, class Emit>
  float process(T* const* inputs, int channels, int frames, Emit emit, Transport host = {}) {
    const bool synced = settings.mode == Mode::Host;
    if (synced) {
      if (host.state(frames) != State::Running) {
        tracking = false;
        // Live monitoring continues while the DAW clock is stopped or absent.
        // Do not advance the detector or score against a frozen timeline.
        float peak=0;
        for (int ch=0;ch<channels;++ch)
          for (int i=0;i<frames;++i) {
            const float x=float(inputs[ch][i]);
            if (std::isfinite(x)) peak=std::max(peak,std::abs(x));
          }
        return peak;
      }
      if (!tracking || std::abs(timeline.nextBeat() - host.ppq) > host.bpm * 2 / (60 * rate)) {
        const auto previous=score;
        reset(rate, settings);
        score=previous;
        if (settings.pattern.slots)
          score.cursor=std::int64_t(std::ceil(host.ppq*settings.pattern.slots/settings.pattern.beats-1e-8));

        segment = true;
      }
      tracking = true;
      timeline.append(cursor, frames, rate, host);
      holdoff = std::min(rate * 70 / 1000, int(rate * 9 / host.bpm));
      if (settings.pattern.slots)
        holdoff = std::min(holdoff, int(rate * 30.0 * settings.pattern.beats / (host.bpm * settings.pattern.slots)));
    }
    const auto p=settings.pattern;
    const auto delay = std::llround((settings.targetMs*10+(settings.mode==Mode::Internal ? settings.offset : 0))*double(rate)/10000.);
    float peak = 0;
    for (int i = 0; i < frames; ++i, ++cursor) {
      if (firstScoredFrame && cursor == firstScoredFrame) detector.endCountIn();
      const auto at = detector.detect(inputs, channels, i, cursor, holdoff, peak);
      if (at < 0) continue;
      if (at < firstScoredFrame) continue;
      if (synced) {
        auto hit = timeline.match(at, rate, settings);
        if (p.slots && !score.claim(p,hit.step)) continue;
        hit.newSegment = segment;
        segment = false;
        emit(hit);
      } else if (!anchored) {
        anchored=true;
        origin = at;
        const int first=p.slots ? std::countr_zero(p.mask) : 0;
        origin-=grid.position(first);
        if (p.slots) score.cursor=first+1;
        emit(Hit{at, first, 0, true});
      } else {
        const auto hit = grid.match(origin + delay, at);
        if (firstScoredFrame > 0 && hit.step < 0) continue;
        if (p.slots && !score.claim(p,hit.step)) continue;
        emit(hit);
      }
    }
    if (p.slots && (synced || anchored)) {
      // Wait for detector lookback before closing even the last silent slot.
      const auto safe=cursor-rate/500-1;
      const auto closed=synced ? timeline.match(safe,rate,settings).step : grid.match(origin+delay,safe).step;
      score.advance(p,closed);
      phaseSlot=synced ? 1+p.index(std::int64_t(std::floor(timeline.nextBeat()*p.slots/p.beats))) :
        cursor>=origin ? 1+p.index(grid.stepAt(cursor-origin)) : 0;
    }
    return peak;
  }
};

// The editor publishes one complete configuration per take. Only the audio
// thread writes the ring, and only the editor advances the read index.
class Input {
  struct Event { unsigned take; Hit hit; };
  static constexpr unsigned capacity = 256;
  static_assert(std::atomic<unsigned>::is_always_lock_free);
  std::array<Event, capacity> events{};
  static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
  std::atomic<std::uint64_t> request{0}, status{0};
  // Tag both publications with the take. Never spin on the producer.
  std::atomic<std::uint64_t> requestedPattern{0}, progress{0};
  std::atomic<unsigned> write{0}, read{0}, overflow{0}, level{0};
  // Continuous clock for standalone capture and optional internal plug-in practice.
  std::int64_t streamFrame=-1, leadFrames=0;
  int reportedDelay=-1;
  unsigned serial = 0; // editor only
  unsigned active = 0; // audio only
  int rate = 0;
  Analyzer analyzer;
  Settings settings;
  DelayMeter delay;
  NoiseMeter noise;
  bool measuringNoise = false, loopback=false;
  float gate = 0;

public:
  std::atomic<std::uint64_t> preview{0};
  // Called before the first device callback, with the previous stream stopped.
  void preparePractice(bool countIn) {
    reportedDelay=-1;
    streamFrame=0;
    leadFrames=countIn ? -1 : 0;
  }

  void reportDelay(int tenths) {
    reportedDelay=tenths>=0 && tenths<=1500 ? tenths : -1;
  }

  struct PracticeBlock {
    std::int64_t frame=0;
    int bpm=0, division=1;
  };

  unsigned start(Settings s, bool measureNoise = false, bool loop=false, bool keepClock=false) {
    // Publish the take ID and its settings in one atomic operation.
    if (++serial >= (1u<<18)) serial=1;
    const unsigned take = serial;
    const unsigned config = s.bpm | (s.gridCode() << 8) | (-s.gateDb << 11) |
      (unsigned(s.mode) << 17) | (unsigned(s.offset + 1500) << 19) |
      (unsigned(measureNoise) << 31);
    read.store(write.load());
    level.store(0);
    overflow.store(0);
    status.store(0);
    requestedPattern.store((std::uint64_t(take)<<42)|s.pattern.pack());
    // Bits 32..49 take ID, 50..53 swing preset, 54..58 signed target biased by 15.
    request.store((std::uint64_t(s.swingIndex)<<50) |
                  (std::uint64_t(s.targetMs+15)<<54) |
                  (std::uint64_t(s.analysis & 3) << 62) |
                  (std::uint64_t(s.autoDelay) << 61) | (std::uint64_t(loop) << 60) |
                  (std::uint64_t(keepClock) << 59) | (std::uint64_t(take) << 32) | config);
    return take;
  }

  struct Progress {
    unsigned slot=0, miss=0, extra=0;
    bool operator==(const Progress&) const = default;
  };
  Progress patternProgress(unsigned take) const {
    auto v=progress.load();
    if (!take || v>>46!=take) return {};
    return {unsigned(v&63),unsigned(v>>6&0xfffff),unsigned(v>>26&0xfffff)};
  }

  struct Display {
    State state;
    unsigned phase;
    int value; // tempo in tenths of BPM or delay in tenths of ms, or negated noise dBFS
    bool operator==(const Display&) const = default;
  };

  Display display(unsigned take) const {
    const auto v = status.load();
    if ((v >> 32) != take) return {};
    return {State(v & 7), (unsigned(v) >> 3) & 31, int(unsigned(v) >> 8)};
  }

  void stop() { request.store(0); preview=0; }
  void resetAudio() { active = 0; }
  bool lost(unsigned take) const { return take != 0 && overflow.load() == take; }
  // Zero means no input callback. A silent callback reports one.
  unsigned readLevel() { return level.exchange(0); }

  template<class Emit>
  void drain(unsigned take, Emit emit) {
    auto r = read.load(std::memory_order_relaxed);
    const auto end = write.load(std::memory_order_acquire);
    while (r != end) {
      const auto& event = events[r++ % capacity];
      if (event.take == take) emit(event.hit);
    }
    read.store(r, std::memory_order_release);
  }

  template<class T>
  void process(int hz, T* const* inputs, int channels, int frames, Transport host = {},
               PracticeBlock* practice=nullptr, GuideBlock* guide=nullptr) {
    if (guide) *guide=GuideBlock::audition(preview);
    if (practice) *practice={};
    const auto command = request.load(std::memory_order_acquire);
    const unsigned take = (command >> 32) & 0x3ffff;
    if (!take || channels <= 0 || hz < 8000 || hz > 768000 || frames <= 0) return;
    if (active != take || rate != hz) {
      const auto pattern=requestedPattern.load();
      if ((pattern>>42)!=take) return;
      const bool resume=active && rate==hz && ((command>>59)&1) &&
        settings.mode==Mode::Internal && settings.bpm==int(command&255);
      active = take;
      rate = hz;
      const unsigned config = unsigned(command);
      settings = {int(config & 255), int((config >> 8) & 7), -int((config >> 11) & 63),
                  Mode((config >> 17) & 3), int((config >> 19) & 4095) - 1500};
      settings.setGrid(settings.division);
      settings.pattern=Pattern::unpack(pattern);
      settings.swingIndex = (command>>50)&15;
      settings.targetMs = int((command>>54)&31)-15;
      settings.analysis = command >> 62;
      if (((command >> 61)&1) && reportedDelay>=0 && settings.mode==Mode::Internal)
        settings.offset=reportedDelay;
      loopback=(command>>60)&1;
      measuringNoise = config >> 31;
      noise = {};
      if (practice) {
        if (settings.mode!=Mode::Internal) { streamFrame=-1; leadFrames=0; }
        else if (!resume) preparePractice(true);
      }
      if (leadFrames<0) leadFrames = settings.mode==Mode::Internal ? Grid(rate,{settings.bpm,1}).position(4) : 0;
      analyzer.reset(rate, settings, streamFrame<0 ? 0 : streamFrame,leadFrames);
      delay = {};
      gate = std::pow(10.f, settings.gateDb / 20.f);
    }
    if (practice && settings.mode==Mode::Internal)
      *practice={streamFrame,settings.bpm,settings.playbackCode()};
    if (guide && settings.pattern.guide && !measuringNoise) {
      if (settings.mode==Mode::Host && host.state(frames)==State::Running)
        *guide={settings.pattern,host};
      if (settings.mode==Mode::Internal) {
        const auto relative=analyzer.now()-leadFrames;
        const int skip=int(std::clamp<std::int64_t>(-relative,0,frames));
        *guide={settings.pattern,{(relative+skip)*double(settings.bpm)/(60.*rate),double(settings.bpm),0,true}};
        guide->silentFrames=skip;
      }
    }
    if (streamFrame>=0) streamFrame+=frames;
    if (settings.analysis && (loopback || measuringNoise || settings.mode!=Mode::Measure)) {
      if (settings.analysis>unsigned(channels)) {
        status.store((std::uint64_t(take)<<32) | unsigned(State::Stereo));
        level.store(1);
        return;
      }
      inputs+=settings.analysis-1;
      channels=1;
    }
    if (measuringNoise) {
      const float peak = noise.process(inputs, channels, frames, rate);
      const auto state = !noise.done() ? State::Running :
        noise.usable() ? State::Measured : State::Unstable;
      status.store((std::uint64_t(take) << 32) | unsigned(state) |
                   (noise.progress() << 3) | (unsigned(-noise.floorDb) << 8));
      publishLevel(peak);
      return;
    }
    if (settings.mode == Mode::Measure) {
      const float measureGate = loopback ? std::min(gate, 0.008f) : gate;
      delay.process(inputs, channels, frames, rate, measureGate, loopback);
      status.store((std::uint64_t(take) << 32) | unsigned(delay.state) | (delay.progress() << 3) | (delay.offset << 8));
      level.store(1);
      return;
    }
    const float value = analyzer.process(inputs, channels, frames, [&](Hit hit) {
      const auto w = write.load(std::memory_order_relaxed);
      if (w - read.load(std::memory_order_acquire) >= capacity) {
        overflow.store(take);
        return;
      }
      events[w % capacity] = {take, hit};
      write.store(w + 1, std::memory_order_release);
    }, host);
    const bool synced = settings.mode == Mode::Host;
    const auto state = synced ? host.state(frames) : State::Running;
    const unsigned bpm = synced ? (state == State::Missing ? 0 : unsigned(std::lround(host.bpm*10))) : settings.bpm*10;
    const unsigned phase = state == State::Running ? analyzer.phase() : 0;
    status.store((std::uint64_t(take) << 32) | unsigned(state) | (phase << 3) | (bpm << 8));
    if (settings.pattern.slots) {
      const auto result=analyzer.patternScore();
      progress.store((std::uint64_t(take)<<46) | (std::uint64_t(std::min(0xfffffu,result.extra))<<26) |
        (std::uint64_t(std::min(0xfffffu,result.miss))<<6) | (state==State::Running ? analyzer.currentSlot() : 0));
    }
    publishLevel(value);
  }
private:
  void publishLevel(float value) {
    const unsigned scaled = 1 + static_cast<unsigned>(std::min(1.f, value) * 10000);
    if (scaled > level.load(std::memory_order_relaxed)) level.store(scaled);
  }
};
} // namespace bv

#pragma once
#include "Timing.h"
#include <vector>

namespace bv {
// Round up to the driver's supported granularity, aiming for 3 ms.
// Zero requests the standard shared mode when there is no shorter period.
inline unsigned shortPeriodFrames(unsigned hz, unsigned normal, unsigned step,
                                  unsigned minimum, unsigned maximum) {
  if (!step || !minimum || minimum>=normal || normal>maximum) return 0;
  const auto goal = std::max(minimum,(hz*3+999)/1000);
  const auto rounded = ((goal+step-1)/step)*step;
  return rounded<normal && rounded<=maximum ? rounded : 0;
}

inline unsigned renderTarget(unsigned capacity, unsigned period) {
  return std::min(capacity,period+(period+1)/2);
}

// Monitor channel mask (bit 0 = input 1, bit 1 = input 2). Count-in
// is always four quarter notes. The practice clicks follow the grid.
struct Playback {
  unsigned monitor = 0;
  float click = 0;
  int bpm = 120;
  bool lowLatency = true;
  int division = 1;
  bool countIn = false;
  const std::atomic<int>* liveDivision = nullptr;
  // Bits 0..2: follow, quarter, eighth, sixteenth, legacy 2+4/1, triplets, swing.
  // Bits 4..7: selected quarters, zero means no override.
  // Bit 3: mute every fourth practice bar.
  unsigned rhythm = 0;
  const std::atomic<unsigned>* liveRhythm = nullptr;
  GuideBlock guide{};
  int clickDivision(int scoring) const {
    if (rhythm>>4) return 1;
    constexpr int codes[]{0,1,2,4,1,1,3,Settings::swingCode};
    return (rhythm&7) ? (codes[rhythm&7] | (scoring & ~7)) : scoring;
  }
  bool enabled() const { return monitor || click > 0 || guide.enabled(); }
};

// Called on one audio thread. Prepare all storage before starting the
// streams. The monitor FIFO and the metronome have independent cursors.
class Mixer {
  Playback config;
  GuideVoice voice;
  std::int64_t guideStart=0;
  std::vector<float> fifo;
  std::array<std::vector<float>,2> ticks;
  unsigned read = 0, count = 0, inputRate = 0, outputRate = 0;
  unsigned leadSilence = 0, reserve = 0;
  unsigned fraction = 0;
  bool primed = false;
  Grid grid{48000,{}};
  int clickCode=1;
  void setClickGrid(int code) {
    clickCode=code;
    Settings s{config.bpm};
    s.swingIndex=code>>3;
    s.setGrid(code&7);
    config.division=s.division;
    grid=Grid(int(outputRate),s);
  }
  std::int64_t frame = 0, beat = 0, next = 0;
  unsigned tick = 0, age = 0;
  float tickGain = 1;
  std::int64_t step = 0;

  float monitorSample() {
    if (!config.monitor) return 0;
    if (leadSilence) {
      --leadSilence;
      return 0;
    }
    if (!count) {
      if (primed) ++starved;
      primed = false;
      return 0;
    }
    primed = true;
    const float a = fifo[read];
    const float b = count>1 ? fifo[(read+1)%fifo.size()] : a;
    const float sample = a + (b-a)*(float(fraction)/outputRate);
    fraction += inputRate;
    const unsigned consume = std::min(count,fraction/outputRate);
    fraction %= outputRate;
    read = (read+consume)%fifo.size();
    count -= consume;
    return sample;
  }

public:
  unsigned starved = 0, dropped = 0, trimmed = 0;
  unsigned maxQueue = 0, maxPadding = 0, blocks = 0;
  double queueSum = 0, paddingSum = 0;
  std::int64_t clicks() const { return beat; }
  std::int64_t rendered() const { return frame; }

  void prepare(Playback options, unsigned inRate, unsigned outRate,
               unsigned inPeriod = 0, unsigned outPeriod = 0) {
    config = options;
    inputRate = inRate;
    outputRate = outRate;
    read = count = fraction = starved = dropped = tick = age = 0;
    primed = false;
    step = frame = beat = next = 0;
    leadSilence = trimmed = maxQueue = maxPadding = blocks = 0;
    queueSum = paddingSum = 0;
    // Keep up to one period of slack for unsynchronised device clocks.
    reserve = std::max(inPeriod, unsigned(std::ceil(double(outPeriod)*inRate/outRate)));
    if (!reserve) reserve = inRate/100;
    fifo.resize(config.monitor ? inRate/16 : 0);
    guideStart=options.countIn ? Grid(outRate,{options.bpm,1}).position(4) : 0;
    voice.begin({},outRate);
    voice.begin(options.guide,outRate);
    if (config.click <= 0) return;
    setClickGrid(config.clickDivision(options.division));
    // Short, decaying metronome pulses. Accent beat one of each group of four.
    for (int accent=0; accent<2; ++accent) {
      auto& sound = ticks[accent];
      sound.resize(outRate*12/1000);
      for (unsigned i=0; i<sound.size(); ++i) {
        const double t = double(i)/outRate;
        const double phase = 2*std::numbers::pi*(accent ? 1760 : 1170)*t;
        sound[i] = float(config.click*(accent ? 1. : .75)*std::sin(phase)*std::exp(-550*t));
      }
    }
  }

  void push(float* const* in, unsigned channels, unsigned frames) {
    if (!config.monitor) return;
    for (unsigned i=0; i<frames; ++i) {
      float x = 0;
      for (unsigned ch=0; ch<std::min(2u,channels); ++ch)
        if ((config.monitor & (1u<<ch)) && std::isfinite(in[ch][i])) x += in[ch][i];
      if (count == fifo.size()) {
        read = (read+1)%fifo.size();
        --count;
        ++dropped;
      }
      fifo[(read+count)%fifo.size()] = .8f*std::clamp(x,-1.f,1.f);
      ++count;
    }
  }

  // Account for a complete render request, independent of the sample rate.
  // If capture is late, put silence BEFORE the available audio rather than
  // waiting another whole callback. Never change the metronome clock.
  // Retain the quarter-note clock across live changes. Only move the next
  // unsent tick, never rewind or retrigger a click already sent to the device.
  void updateGrid() {
    if (config.liveRhythm && !config.guide.token) voice.setGap(bool(config.liveRhythm->load()&8));
    if (config.click<=0 || !config.liveDivision) return;
    updateGrid(config.liveDivision->load(std::memory_order_relaxed),
               config.liveRhythm ? config.liveRhythm->load(std::memory_order_relaxed) : config.rhythm);
  }

  // The host calls prepare once outside process(). Reuse those pulse buffers.
  void restartClick(int bpm,int division,unsigned rhythm) {
    config.bpm=bpm;
    config.rhythm=rhythm;
    setClickGrid(config.clickDivision(division));
    frame=beat=step=next=0;
    tick=age=0;
  }

  void updateGrid(int division,unsigned rhythm) {
    config.rhythm=rhythm;
    const int code=config.clickDivision(division);
    if (code==clickCode || (code&7)<1 || (code&7)>Settings::swingCode) return;
    setClickGrid(code);
    const int div=config.division;
    step=frame ? grid.stepAt(frame-1)+1 : 0;
    if (config.countIn && step<4*div) step=(step+div-1)/div*div;
    next=grid.position(step);
  }

  void beginBlock(unsigned frames, unsigned padding) {
    updateGrid();
    if (!config.monitor) return;
    const auto needed = unsigned(std::ceil(double(frames)*inputRate/outputRate));
    if (config.lowLatency && count > needed + reserve) {
      const unsigned skip = count - needed - reserve;
      // Crossfade up to 1 ms at the join to avoid a hard step in the bass.
      const unsigned fade = std::min({skip, count-skip, inputRate/1000});
      for (unsigned i=0; i<fade; ++i) {
        const float old = fifo[(read+i)%fifo.size()];
        float& recent = fifo[(read+skip+i)%fifo.size()];
        recent = old + (recent-old)*float(i+1)/fade;
      }
      read = (read+skip)%fifo.size();
      count -= skip;
      trimmed += skip;
    }
    const auto available = std::uint64_t(count)*outputRate;
    const auto playable = available > fraction ? (available-fraction)/inputRate : 0;
    leadSilence = playable < frames ? frames-unsigned(playable) : 0;
    if (leadSilence && primed) {
      ++starved;
      primed = false;
    }
    const unsigned queued = count > needed ? count-needed : 0;
    maxQueue = std::max(maxQueue,queued);
    maxPadding = std::max(maxPadding,padding);
    queueSum += queued;
    paddingSum += padding;
    ++blocks;
  }

  float sample() {
    float out = monitorSample();
    if (config.guide.enabled() && frame>=guideStart) out+=voice.sample();
    if (config.click > 0) {
      if (frame == next) {
        const int div=config.division;
        tick = step%(4*div)==0;
        tickGain = step%div==0 ? 1.f : .46f;
        age = 0;
        const auto q=step/div-(config.countIn ? 4 : 0);
        const auto pattern=config.rhythm&7;
        const unsigned mask=(config.rhythm>>4)&15;
        if (q>=0 && ((mask && !(mask&(1u<<(q%4)))) || ((config.rhythm&8) && q/4%4==3) ||
                     (pattern==4 && q%2==0) || (pattern==5 && q%4!=0)))
          tickGain=0;
        else ++beat;
        step += config.countIn && step<4*div ? div : 1;
        next = grid.position(step);
      }
      if (age < ticks[tick].size()) out += tickGain*ticks[tick][age++];
    }
    ++frame;
    return std::clamp(out,-.98f,.98f);
  }
};
} // namespace bv

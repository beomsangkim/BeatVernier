#pragma once
#include "Reference.h"
#include <atomic>
#include <numbers>

namespace bv {
// Shared by the native playback mixer and the plug-in output buses.
// Only the audio thread advances a voice. Preview never starts a scoring take.
struct GuideBlock {
  Pattern pattern{};
  Transport clock{};
  std::atomic<std::uint64_t>* preview=nullptr;
  std::uint64_t token=0;
  bool gap=false;
  int silentFrames=0;
  bool enabled() const { return pattern.slots && (token || (pattern.guide && clock.playing)); }
  static GuideBlock audition(std::atomic<std::uint64_t>& command) {
    const auto v=command.load();
    return {Pattern::unpack(v),{0,double(v>>42&255),0,true},&command,v};
  }
};

class GuideVoice {
  GuideBlock block;
  std::int64_t frame=0;
  int rate=0, age=-1, beatAge=-1;
  bool active=false;
  double prevPos=0, prevSlot=0;
  float tap(int& cursor,int frequency,float gain) {
    if (cursor<0) return 0;
    const double t=double(cursor++)/rate;
    if (t>=.016) { cursor=-1; return 0; }
    const double env=1-t/.016;
    return float(gain*env*env*env*std::sin(2*std::numbers::pi*frequency*t));
  }
public:
  void reset() { *this={}; }
  void begin(GuideBlock next,int hz) {
    if (next.token!=block.token || next.pattern!=block.pattern || !next.enabled() || rate!=hz)
      age=beatAge=-1;
    if (!next.token || next.token!=block.token) frame=0;
    block=next;
    rate=hz;
    active=rate>0 && block.enabled();
    if (active) {
      prevPos=block.clock.position(frame-.5,rate);
      prevSlot=prevPos*block.pattern.slots/block.pattern.beats;
    }
  }

  void setGap(bool on) { block.gap=on; }
  float sample() {
    if (block.silentFrames>0) { --block.silentFrames; return 0; }
    if (!active) return 0;
    const auto& p=block.pattern;
    // Evaluate cell crossings at half-sample boundaries. The host may ramp
    // tempo or seek without having to replay skipped cells.
    const double start=prevPos;
    const double startSlot=prevSlot;
    const double end=block.clock.position(frame+.5,rate);
    ++frame;
    if (block.token && end>=p.beats) {
      auto token=block.token;
      block.preview->compare_exchange_strong(token,0);
      block={};
      active=false;
      return 0;
    }
    const double endSlot=end*p.slots/p.beats;
    prevPos=end;
    prevSlot=endSlot;
    const auto step=std::int64_t(std::floor(endSlot));
    if (startSlot<step && p.plays(step) &&
        !(block.gap && ((p.quarter(step)%16+16)%16)>=12)) age=0;
    // Preview includes a quiet quarter reference even for a syncopated phrase.
    if (block.token && std::floor(start)!=std::floor(end)) beatAge=0;
    return tap(age,650,.065f)+tap(beatAge,1760,.031f);
  }
};
}

#include "Playback.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #cond); std::exit(1); } } while (0)

// Reproduce the user's 48 kHz / 480-frame packets and 1056-frame
// endpoint buffer. This measures sample placement, not physical latency.
void checkLatency(unsigned period) {
  bv::Mixer m;
  m.prepare({1,0,120},48000,48000,period,period);
  const unsigned target = bv::renderTarget(1056,period);
  std::array<float,480> buf{};
  float* ch[]{buf.data()};
  unsigned matches=0;
  for (unsigned k=0;k<100;++k) {
    buf[10] = k==40 ? .3f : 0.f;
    m.push(ch,1,period);
    const unsigned n = k ? period : target;
    m.beginBlock(n,target-n);
    for (unsigned i=0;i<n;++i) {
      const auto frame = m.rendered();
      if (m.sample()>.1f) {
        CHECK(frame==40*period+10+period/2);
        ++matches;
      }
    }
  }
  CHECK(matches==1 && !m.dropped && !m.trimmed && !m.starved);
  // After a burst never play the entire backlog. Preserve recent audio.
  for (int i=0;i<6;++i) m.push(ch,1,period);
  m.beginBlock(period,target-period);
  CHECK(m.trimmed==4*period && m.maxQueue==period);
  for (unsigned i=0;i<period;++i) m.sample();
  m.beginBlock(period,target-period);
  for (unsigned i=0;i<period;++i) m.sample();
  m.beginBlock(period,target-period);
  CHECK(m.starved==1);
  for (unsigned i=0;i<period;++i) CHECK(m.sample()==0);
  buf[0]=.3f;
  m.push(ch,1,period);
  m.beginBlock(period,target-period);
  CHECK(m.sample()>.1f);
}

void checkSubdivisions() {
  for (int rate:{44100,48000,96000}) for (int bpm:{40,90,120,137,240}) {
    for (int div:{1,2,4}) {
      bv::Mixer m;
      m.prepare({0,.2f,bpm,true,div,true},rate,rate);
      bv::Grid grid(rate,{bpm,div});
      int count=0;
      for (int i=0;i<8*div;++i) {
        const bool tick=i>=4*div || i%div==0;
        if (tick) ++count;
        const auto end=grid.position(i+1);
        while (m.rendered()<end) {
          auto pos=m.rendered();
          const float v=m.sample();
          CHECK(m.clicks()==count);
          if (pos==grid.position(i)+1) CHECK((v!=0)==tick);
        }
      }
      CHECK(count==4+4*div);
    }
  }
  std::atomic<int> div{1};
  bv::Mixer m;
  m.prepare({0,.2f,120,true,1,true,&div},48000,48000);
  for (int i=0;i<144000;++i) {
    if (i==27136) div=2;   // still four count-in ticks
    if (i==110144) div=4;  // between beats, preserve the phase
    if (i==127104) div=1;
    if (!(i%64)) m.updateGrid();
    const auto before=m.clicks();
    m.sample();
    CHECK((m.clicks()!=before)==(i%24000==0 || i==108000 || i==114000 || i==126000));
  }
}

static void patternAudio() {
  using namespace bv;
  Pattern p{2,3,7,true};
  Playback o{0,0,120,true,1,true};
  o.guide={p,{0,120,0,true},nullptr,0,true};
  CHECK(o.enabled());
  Mixer mix;
  mix.prepare(o,48000,48000);
  for (int i=0;i<96000+24*16000;++i) {
    const auto y=mix.sample();
    if (i<96000 || i>=96000+18*16000) CHECK(y==0);
    else if ((i-96000)%16000==1) CHECK(y>0);
    else if ((i-96000)%16000>768) CHECK(y==0);
  }
  // A buffer that straddles the end of the count-in must keep the first tap.
  Input in;
  Settings s{120,1,-36,Mode::Internal};
  s.pattern=p;
  in.start(s);
  GuideVoice voice;
  Input::PracticeBlock clock;
  float x[127]{};
  float* ptr[]{x};
  for (int i=0;i<145000;i+=127) {
    GuideBlock b;
    in.process(48000,ptr,1,127,{},&clock,&b);
    voice.begin(b,48000);
    for (int j=0;j<127;++j) {
      float y=voice.sample();
      if (i+j<96000) CHECK(y==0);
      if ((i+j-96000)%16000==1 && i+j>96000) CHECK(y>0);
    }
  }
  CHECK(in.patternProgress(1).miss==3);
  p.mask=5;
  std::atomic<std::uint64_t> preview{p.pack()|(120ull<<42)};
  voice.begin(GuideBlock::audition(preview),48000);
  for (int i=0;i<49000;++i) {
    const float y=voice.sample();
    if (i==1 || i==24001 || i==32001) CHECK(y>0);
    if ((i>=16000 && i<24000) || i>=48000) CHECK(y==0);
  }
  CHECK(!preview);
  std::puts("PASS guide, count-in, GAP and one-cycle preview");
}

int main() {
  patternAudio();
  bv::Mixer custom;
  bv::Settings s;
  s.swing=true;
  s.swingIndex=6;
  custom.prepare({0,.1f,120,true,s.playbackCode()},48000,48000);
  for (int i=0;i<14400;++i) custom.sample();
  CHECK(custom.clicks()==1);
  custom.sample();
  CHECK(custom.clicks()==2);
  CHECK(bv::restoreRhythm(12)==168 && bv::restoreRhythm(5)==16);
  for (unsigned mask=1;mask<=15;++mask) {
    bv::Playback opts{0,.1f,120,true,4,true};
    opts.rhythm=(mask<<4)|8;
    bv::Mixer m;
    m.prepare(opts,48000,48000);
    for (int q=0;q<24;++q) {
      auto before=m.clicks();
      for (int i=0;i<24000;++i) m.sample();
      const bool audible=q<4 || (q/4!=4 && (mask&(1u<<(q%4))));
      CHECK(m.clicks()-before==int(audible));
    }
  }
  for (int code:{3,5}) for (bool follow:{true,false}) {
    bv::Playback opts{0,.1f,120,true,follow ? code : 1,false};
    opts.rhythm=follow ? 0 : code==3 ? 6 : 7;
    bv::Mixer m;
    m.prepare(opts,48000,48000);
    for (int i=0;i<48000;++i) {
      auto before=m.clicks();
      m.sample();
      const bool expected=i%8000==0 && (code==3 || i%24000!=8000);
      CHECK((m.clicks()!=before)==expected);
    }
  }
  for (unsigned pattern=0;pattern<6;++pattern) {
    bv::Playback sound{0,.1f,120,true,4,true};
    sound.rhythm=pattern|8;
    bv::Mixer mix;
    mix.prepare(sound,48000,48000);
    for (int step=0;step<96;++step) {
      const int s=step-16;
      bool audible=false;
      for (int n=0;n<6000;++n) audible |= mix.sample()!=0;
      const bool expected[]{true,s%4==0,s%2==0,true,s%8==4,s%16==0};
      CHECK(audible==(s<0 ? step%4==0 : (s/16!=3 && expected[pattern])));
    }
  }
  checkSubdivisions();
  CHECK(bv::shortPeriodFrames(48000,480,48,96,480)==144);
  CHECK(bv::shortPeriodFrames(44100,441,1,220,441)==220);
  CHECK(bv::shortPeriodFrames(48000,480,0,96,480)==0);
  CHECK(bv::shortPeriodFrames(48000,480,48,480,480)==0);
  CHECK(bv::renderTarget(480,480)==480);
  checkLatency(480);
  checkLatency(144);
  bv::Mixer mix;
  for (int hz : {44100,48000,96000}) {
    for (int bpm : {40,120,137,240}) {
      mix.prepare({0,.2f,bpm},48000,hz);
      for (int beat=0; beat<24; ++beat) {
        const auto end = std::llround((beat+1)*60.*hz/bpm);
        float peak = 0;
        for (int age=0; mix.rendered()<end; ++age) {
          const float x = std::abs(mix.sample());
          CHECK(mix.clicks() == beat+1);
          if (age==1) CHECK(x>0);
          if (age>=hz*12/1000) CHECK(x==0);
          peak = std::max(peak,x);
        }
        CHECK(beat%4 ? peak>.10f && peak<=.15f : peak>.17f && peak<=.20f);
      }
    }
  }

  std::array<float,960> a{}, b{};
  float* in[]{a.data(),b.data()};
  a.fill(.25f);
  b.fill(-.125f);
  for (unsigned mask : {0,1,2,3}) {
    mix.prepare({mask,0,120},48000,48000);
    mix.push(in,2,960);
    for (int i=0;i<960;++i) {
      const float expected = (mask&1 ? .2f : 0.f) - (mask&2 ? .1f : 0.f);
      CHECK(std::abs(mix.sample()-expected) < 1e-6f);
    }
    CHECK(mix.sample()==0 && mix.clicks()==0);
    CHECK(mix.starved==(mask ? 1u : 0u));
  }

  // Continuous offline duplex with different device rates.
  for (unsigned hz : {44100,48000,96000}) {
    mix.prepare({1,0,120},48000,hz);
    mix.push(in,1,480);
    for (int block=0;block<500;++block) {
      mix.push(in,1,480);
      mix.beginBlock(hz/100,0);
      for (unsigned i=0;i<hz/100;++i) CHECK(std::abs(mix.sample()-.2f)<1e-6f);
    }
    CHECK(!mix.starved && !mix.dropped);
  }
  mix.prepare({3,.2f,120},48000,48000);
  a.fill(1.f);
  b.fill(1.f);
  a[0] = std::numeric_limits<float>::quiet_NaN();
  for (int i=0;i<6;++i) mix.push(in,2,960);
  CHECK(mix.dropped>0);
  for (int i=0;i<48000;++i) CHECK(std::abs(mix.sample())<=.98f);
  CHECK(mix.clicks()==2);
  mix.prepare({},48000,48000);
  CHECK(mix.sample()==0 && mix.clicks()==0 && !mix.dropped && !mix.starved);
}

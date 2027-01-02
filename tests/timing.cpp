#include "Timing.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <limits>

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #cond); std::exit(1); } } while (0)

using namespace bv;

void checkGrid() {
  std::int64_t tested = 0;
  for (int hz : {44100, 48000, 96000}) {
    for (int bpm : {40, 73, 119, 120, 137, 199, 240}) {
      for (int div : {1, 2, 3, 4}) {
        Grid g(hz, {bpm, div});
        for (int i = 0; i <= 1440 * bpm * div; ++i) {
          auto pos = g.position(i);
          CHECK(g.stepAt(pos)==i);
          if (pos) CHECK(g.stepAt(pos-1)==i-1);
          auto error = pos * bpm * div - std::int64_t(i) * hz * 60;
          CHECK(std::abs(error) * 2 <= bpm * div);
          const auto h = g.match(1001, 1001 + pos);
          CHECK(h.step == i && h.deltaMs == 0);
          ++tested;
        }
      }
    }
  }
  std::printf("%lld positions checked over 24h per grid\n", (long long)tested);
}

void checkInput(int hz, int block) {
  // Start at a non-aligned origin. Include opposite polarities, skipped beats,
  // a quiet floor and a second edge 5 ms after each attack.
  Settings s{137, 2, -36};
  const int start = 1023;
  std::vector<float> a(3*hz, 0.0002f), b(a.size());
  const int steps[]{0, 1, 2, 4, 5, 7, 9};
  const int ms[]{0, -15, 25, -8, 0, 5, -2};
  std::vector<int> expected;
  for (int i = 0; i < 7; ++i) {
    int at = start + std::lround(steps[i] * hz * 30. / s.bpm + ms[i] * hz / 1000.);
    a[at] = i % 2 ? 0 : -0.4f;
    b[at] = 0.4f;
    b[at+hz/200] = -0.35f;
    expected.push_back(at);
  }
  Input device;
  unsigned take = device.start(s);
  for (int i = 0; i < int(a.size()); i += block) {
    float* channels[]{a.data()+i, b.data()+i};
    device.process(hz, channels, 2, std::min(block, int(a.size())-i));
  }
  CHECK(!device.lost(take) && device.readLevel() == 4001);
  int index = 0;
  device.drain(take, [&](Hit hit) {
    CHECK(index < 7 && hit.sample == expected[index]);
    CHECK(hit.reference == (index == 0));
    CHECK(hit.step == steps[index]);
    CHECK(std::abs(hit.deltaMs - ms[index]) <= 1000./hz);
    ++index;
  });
  CHECK(index == 7);
}

void checkDetector() {
  Analyzer analyzer;
  analyzer.reset(48000, {240, 4});
  std::vector<double> data(48000);
  for (int i = 0; i < 16; ++i) data[i*3000] = -0.25;
  double* in[]{data.data()};
  int n = 0;
  analyzer.process(in, 1, data.size(), [&](Hit hit) {
    CHECK(hit.sample == 3000*n && hit.deltaMs == 0);
    ++n;
  });
  CHECK(n == 16);
  analyzer.reset(48000, {});
  std::fill(data.begin(), data.end(), 0.002);
  data[42] = std::numeric_limits<double>::quiet_NaN();
  analyzer.process(in, 1, data.size(), [](Hit) { CHECK(false); });
  // A rising edge across two buffers, followed by a long held level.
  std::fill(data.begin(), data.end(), 0.23);
  data[0] = 0.01;
  analyzer.process(in, 1, 1, [](Hit) { CHECK(false); });
  ++in[0];
  n = 0;
  analyzer.process(in, 1, data.size()-1, [&](Hit h) {
    CHECK(h.sample == 48000 && h.reference);
    ++n;
  });
  CHECK(n == 1);
}

void checkNoiseMeter() {
  for (int hz : {44100,48000,96000,44101}) {
    Input input;
    Settings mic;
    mic.selectMic(true);
    // The louder channel sets the gate. A 50 ms click, a non-finite sample
    // and the partial final block must not bias the result.
    auto take = input.start(mic,true);
    std::vector<float> l(hz*3+128,.002f), r(l.size(),.023f);
    std::fill_n(l.begin(),hz/20,.95f);
    l[hz] = std::numeric_limits<float>::quiet_NaN();
    const int last = 3*hz-1;
    for (int i=0; i<last; i+=127) {
      float* in[]{l.data()+i,r.data()+i};
      input.process(hz,in,2,std::min(last-i,127));
    }
    CHECK(input.display(take).state == State::Running);
    float* final[]{l.data()+last,r.data()+last};
    input.process(hz,final,2,128);
    const auto result = input.display(take);
    CHECK(result.state == State::Measured && result.phase == 5 && result.value == 32);
    input.drain(take,[](Hit) { CHECK(false); });
    mic.gateDb = NoiseMeter::gateDb(-result.value);
    CHECK(mic.gateDb == -23);
    take = input.start(mic);
    // Ten seconds of the measured noise, then eight isolated peaks.
    std::vector<float> x(hz*14);
    unsigned rnd = 4;
    for (float& v : x) {
      rnd = 1664525u*rnd + 1013904223u;
      v = (int(rnd>>16)-32768)*.023f/32768;
    }
    for (int j=0; j<8; ++j) x[10*hz+j*hz/2] = .3f;
    float* in[]{x.data()};
    input.process(hz,in,1,int(x.size()));
    int hits = 0;
    input.drain(take,[&](Hit h){ CHECK(h.sample==10*hz+hits*hz/2); ++hits; });
    CHECK(hits==8);
  }
}

void checkSessions() {
  Input device;
  std::array<float, 4800> data{};
  float* in[]{data.data()};
  data[0] = 0.1f;
  auto send = [&](int hz) { device.process(hz, in, 1, data.size()); };
  auto take = device.start({});
  for (int i = 0; i < 257; ++i) send(48000);
  CHECK(device.lost(take));
  device.stop();
  take = device.start({120, 1, -6});
  send(48000);
  device.drain(take, [](Hit) { CHECK(false); });
  take = device.start({});
  send(48000);
  send(44100);
  device.resetAudio();
  send(44100);
  device.stop();
  send(44100);
  int count = 0;
  device.drain(take, [&](Hit h) {
    CHECK(h.reference && h.sample == 0);
    ++count;
  });
  CHECK(count == 3 && !device.lost(take));
}

void checkCountIn() {
  for (int hz:{44100,48000,96000}) for (int bpm:{90,120,137,240}) {
    // First hit skips count-in completely even when preparePractice(true) was called.
    {
      Settings s{bpm,2,-36,Mode::First};
      Input input;
      input.preparePractice(true);
      unsigned take=input.start(s);
      std::vector<float> samples(hz/2);
      samples[100]=.8f;
      for (int i=0;i<int(samples.size());i+=127) {
        float* in[]{samples.data()+i};
        input.process(hz,in,1,std::min(127,int(samples.size())-i));
      }
      int hits=0;
      input.drain(take,[&](Hit h) {
        CHECK(h.sample==100 && h.step==0 && h.deltaMs==0 && h.reference);
        ++hits;
      });
      CHECK(hits==1);
    }
    // Internal mode pre-warms detector during count-in, suppresses held count-in notes,
    // and scores Beat-1 Rush (-15 ms) and dead-on Beat 1 with offset 0 and +7.9 ms.
    for (int offset : {0, 79}) {
      Settings s{bpm,2,-36,Mode::Internal,offset};
      Grid grid(hz,s);
      const int start=int(grid.position(8));
      const int delay=int(std::llround(offset*hz/10000.0));
      const int beat1=start+delay;
      {
        Input input;
        input.preparePractice(true);
        unsigned take=input.start(s);
        std::vector<float> samples(beat1+hz/4);
        samples[100]=.8f;
        std::fill(samples.begin()+start/2, samples.end(), 0.25f);
        for (int i=0;i<int(samples.size());i+=127) {
          float* in[]{samples.data()+i};
          input.process(hz,in,1,std::min(127,int(samples.size())-i));
        }
        int hits=0;
        input.drain(take,[&](Hit) { ++hits; });
        CHECK(hits==0);
      }
      {
        Input input;
        input.preparePractice(true);
        unsigned take=input.start(s);
        const int rush=beat1-int(std::lround(hz*15./1000.));
        std::vector<float> samples(beat1+hz/4);
        samples[100]=.8f;
        samples[rush]=.7f;
        for (int i=0;i<int(samples.size());i+=127) {
          float* in[]{samples.data()+i};
          input.process(hz,in,1,std::min(127,int(samples.size())-i));
        }
        int hits=0;
        input.drain(take,[&](Hit h) {
          CHECK(h.sample==rush && h.step==0 && !h.reference &&
                std::abs(h.deltaMs-(-15.0))<=1000./hz+1e-6);
          ++hits;
        });
        CHECK(hits==1);
      }
      {
        Input input;
        input.preparePractice(true);
        unsigned take=input.start(s);
        std::vector<float> samples(beat1+hz/4);
        samples[100]=.8f;
        samples[beat1]=.5f;
        for (int i=0;i<int(samples.size());i+=127) {
          float* in[]{samples.data()+i};
          input.process(hz,in,1,std::min(127,int(samples.size())-i));
        }
        int hits=0;
        input.drain(take,[&](Hit h) {
          CHECK(h.sample==beat1 && h.step==0 && h.deltaMs==0 && !h.reference);
          ++hits;
        });
        CHECK(hits==1);
      }
    }
  }
}

void checkPattern() {
  Settings s{120,1,-36,Mode::Internal};
  for (int beats=1;beats<=4;++beats) for (int n=1;n<=32;++n) {
    s.pattern={beats,n,Pattern::all(n),true};
    CHECK(Pattern::unpack(s.pattern.pack())==s.pattern);
    Grid g(44100,s);
    for (int k:{-12,0,1,31,1024,1000001}) {
      const auto x=g.position(k);
      CHECK(std::abs(x-s.beatForStep(k)*22050.)<=.50001);
      CHECK(g.match(0,x).step==k);
      if (k>0) CHECK(g.stepAt(x-1)==k-1 && g.stepAt(x)==k);
    }
  }
  CHECK(!Pattern::unpack(~0ull).valid());
  s.pattern={2,3,5,true}; // X - X
  CHECK(s.quarter(-1)==-1 && s.quarter(2)==1);
  for (auto mode:{Mode::Internal,Mode::Host}) {
    Input bus;
    s.mode=mode;
    const unsigned take=bus.start(s);
    std::vector<float> x(48000);
    x[0]=x[6000]=x[16000]=.8f; // hit, double, rest, then a miss
    int n=0;
    for (int i=0;i<48000;i+=127) {
      float* ptr[]{x.data()+i};
      bus.process(48000,ptr,1,std::min(127,48000-i),{i/24000.,120,0,true});
      bus.drain(take,[&](Hit h){ CHECK(h.step==0 && h.deltaMs==0); ++n; });
    }
    auto r=bus.patternProgress(take);
    CHECK(n==1 && r.miss==1 && r.extra==2);
    if (mode==Mode::Host) {
      float* ptr[]{x.data()};
      bus.process(48000,ptr,1,64,{2,120,0,false});
      CHECK(bus.patternProgress(take).slot==0);
      bus.process(48000,ptr,1,64,{200,120,0,true});
      CHECK(bus.patternProgress(take).miss==1); // seek, no phantom misses
    }
  }
  s.mode=Mode::First;
  s.pattern={2,3,6};
  Analyzer a;
  a.reset(48000,s);
  std::vector<float> x(48000);
  x[0]=x[16000]=x[32000]=.8f;
  float* ptr[]{x.data()};
  int n=0;
  a.process(ptr,1,40000,[&](Hit h){
    CHECK(h.step==++n && h.reference==(n==1));
  });
  CHECK(n==2 && !a.patternScore().miss && a.patternScore().extra==1);
  std::puts("PASS arbitrary grids, rests, first hit, silent misses, duplicate hits and seeks");
}

int main() {
  checkPattern();
  for (int ratio=0;ratio<=13;++ratio) for (int target:{-15,0,10,15}) {
    Settings s{120,2,-36,Mode::Internal};
    s.swing=true;
    s.swingIndex=ratio;
    s.targetMs=target;
    Grid g(48000,s);
    const int offbeat=ratio ? 240*(54+ratio) : 16000;
    CHECK(g.position(1)==offbeat && g.position(-1)==offbeat-24000);
    CHECK(g.stepAt(offbeat-1)==0 && g.stepAt(offbeat)==1);
    for (auto mode:{Mode::Internal,Mode::Host,Mode::First}) {
      s.mode=mode;
      Input bus;
      auto take=bus.start(s);
      std::vector<float> samples(24000);
      if (mode==Mode::First) samples[0]=.7f;
      samples[offbeat+48*target]=.7f;
      float* p[]{samples.data()};
      bus.process(48000,p,1,24000,{0,120,0,true});
      int n=0;
      bus.drain(take,[&](Hit h) {
        if (!h.reference) { CHECK(h.step==1 && std::abs(h.deltaMs)<1e-6); ++n; }
      });
      CHECK(n==1);
    }
  }
  for (int gap:{35,55}) {
    Analyzer a;
    a.reset(48000,{120,4,-36,Mode::Internal});
    std::vector<float> x(98000);
    x[0]=x[gap*48]=.6f;
    float* p[]{x.data()};
    int n=0;
    a.process(p,1,4800,[&](Hit){++n;});
    CHECK(n==(gap==55 ? 2 : 1));
    a.reset(48000,{120,4,-36,Mode::Internal},0,96000);
    x[96000-64*48]=.1f;
    x[96000-15*48]=.5f;
    n=0;
    a.process(p,1,int(x.size()),[&](Hit h){CHECK(h.deltaMs==-15); ++n;});
    CHECK(n==1);
  }
  for (int rate:{44100,48000,96000}) for (int bpm:{40,120,137,240}) {
    Settings s{bpm};
    s.setGrid(Settings::swingCode);
    Grid grid(rate,s);
    for (int k=-20;k<=2000;++k) {
      const auto sample=grid.position(k);
      CHECK(std::abs(sample-(std::floor(k/2.)+(k%2?2./3:0))*rate*60./bpm)<=.50001);
      CHECK(grid.match(0,sample).step==k && grid.match(0,sample).deltaMs==0);
      if (k>0) CHECK(grid.stepAt(sample)==k && grid.stepAt(sample-1)==k-1);
    }
  }
  for (int code:{3,Settings::swingCode}) {
    Settings s{120,1,-36,Mode::Internal};
    s.setGrid(code);
    Input bus;
    auto take=bus.start(s);
    std::vector<float> x(24000);
    x[0]=x[16000]=.8f;
    if (code==3) x[8000]=.8f;
    float* ptr[]{x.data()};
    bus.process(48000,ptr,1,24000);
    int n=0;
    bus.drain(take,[&](Hit h){ CHECK(h.deltaMs==0 && h.step==n); ++n; });
    CHECK(n==s.division);
  }
  {
    Input stream;
    Settings s{120,1,-36,Mode::Internal};
    Input::PracticeBlock clock;
    auto take=stream.start(s);
    std::vector<float> audio(48000);
    float* in[]{audio.data()};
    audio[0]=.5f;
    stream.process(48000,in,1,48000,{},&clock);
    CHECK(clock.frame==0 && stream.readLevel()>1);
    stream.drain(take,[](Hit){CHECK(false);});
    s.division=4;
    take=stream.start(s,false,false,true);
    stream.process(48000,in,1,48000,{},&clock);
    CHECK(clock.frame==48000 && clock.division==4);
    stream.drain(take,[](Hit){CHECK(false);});
    stream.process(48000,in,1,48000,{},&clock);
    int hits=0;
    stream.drain(take,[&](Hit h){++hits; CHECK(h.step==0 && h.deltaMs==0);});
    CHECK(clock.frame==96000 && hits==1);
    stream.stop();
    stream.process(48000,in,1,64,{},&clock);
    CHECK(!clock.bpm);
  }
  for (int hz : {44100,48000,96000}) {
    Input in;
    Settings s;
    s.mode=Mode::Measure;
    s.analysis=2;
    unsigned take=in.start(s,false,true);
    std::vector<float> left(hz*4),right(hz*4);
    for (int j=0;j<6;++j) right[hz*j/2+hz/100]=.03f;
    float* pair[]{left.data(),right.data()};
    in.process(hz,pair,2,hz*4);
    CHECK(in.display(take).state==State::Measured && in.display(take).value==100);
    take=in.start(s,false,true);
    std::fill(right.begin(),right.end(),0.f);
    in.process(hz,pair,2,hz*4);
    CHECK(in.display(take).state==State::Unstable);
    s.gateDb=-18;
    take=in.start(s,false,true);
    std::fill(right.begin(),right.end(),0.f);
    for (int j=0;j<6;++j) right[hz*j/2+hz/100]=.015f;
    in.process(hz,pair,2,hz*4);
    CHECK(in.display(take).state==State::Measured && in.display(take).value==100);
  }
  for (unsigned channel=0;channel<=2;++channel) {
    Input in;
    Settings s{120,4,-36,Mode::Internal};
    s.analysis=channel;
    s.autoDelay=true;
    in.preparePractice(false);
    in.reportDelay(80);
    auto take=in.start(s);
    float a[2048]{},b[2048]{};
    float* pair[]{a,b};
    b[384]=.8f;
    in.process(48000,pair,2,2048);
    int hits=0;
    in.drain(take,[&](Hit h){CHECK(h.deltaMs==0); ++hits;});
    CHECK(hits==(channel==1 ? 0 : 1));
    if (channel==2) {
      in.process(48000,pair,1,2048);
      CHECK(in.display(take).state==State::Stereo);
    }
  }
  checkCountIn();
  checkGrid();
  for (int hz : {44100, 48000, 96000})
    for (int block : {1, 32, 64, 127, 128, 256, 512, 1024}) checkInput(hz, block);
  checkDetector();
  checkSessions();
  checkNoiseMeter();
}

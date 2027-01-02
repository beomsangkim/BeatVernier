#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifdef BV_PIXEL
#include "../Export.h"
#include "Strings.h"
#include "PatternBank.h"
#endif

// Both editors share all input, session and timing logic.
namespace bvui {
using Clock = std::chrono::steady_clock;
#ifdef BV_PIXEL
struct Box {
  int L, T, R, B;
  int W() const { return R-L; }
  int H() const { return B-T; }
  int MW() const { return (L+R)/2; }
  int MH() const { return (T+B)/2; }
  bool Contains(float x, float y) const { return x >= L && x < R && y >= T && y < B; }
};
constexpr int stepWidth = 28;

// Header (Viewing Area)
constexpr Box dawShortcut{423,9,473,33};
constexpr Box firstShortcut{236,140,404,172};
constexpr Box statusPill{180, 11, 266, 31};
constexpr Box langBtn{478, 9, 518, 33};
constexpr Box setupBtn{524, 9, 582, 33};
constexpr Box fullBtn{588, 9, 630, 33};

// Bottom 6 Controls (Interaction Area)
constexpr Box button{12, 313, 108, 347};
constexpr Box tempo{116, 313, 252, 347};
constexpr Box grid{260, 313, 346, 347};
constexpr Box editPattern{352, 313, 446, 347};
constexpr Box patternPanel{32,44,608,310}, patternClose{560,48,594,68};
constexpr Box phraseLength{46,78,198,106}, phraseSteps{206,78,366,106}, allNotes{374,78,450,106}, guideBtn{458,78,594,106};
constexpr bv::Pattern presets[]{{1,3,7},{2,3,7},{1,5,31},{4,8,0x49}};
constexpr Box phrases[]{{86,198,208,223},{214,198,336,223},{342,198,464,223},{470,198,594,223}};
constexpr Box bankSlot{46,230,184,256}, bankSave{192,230,278,256}, bankLoad{286,230,392,256};
constexpr Box audition{46,266,212,299}, freePlay{222,266,378,299}, applyPattern{388,266,594,299};
inline Box cellBox(int i,int n) {
  return {54+i*532/n,143,54+(i+1)*532/n-2,184};
}
constexpr Box clickBox{454, 313, 546, 347};
constexpr Box optionsBtn{554, 313, 628, 347};

// Options Popover (above optionsBtn)
constexpr Box popoverBox{438, 194, 628, 309};
constexpr Box optBlind{448, 204, 618, 234};
constexpr Box optReport{448, 238, 618, 268};
constexpr Box optDemo{448, 272, 618, 302};

// Collapsible 4-Tab Setup Drawer
constexpr Box drawerBox{244, 44, 634, 356};
constexpr Box drawerClose{600, 48, 628, 68};
constexpr Box tabAudio{245, 72, 342, 98};
constexpr Box tabSync{342, 72, 439, 98};
constexpr Box tabView{439, 72, 536, 98};

constexpr Box beatKeys[]{{302,5,330,39},{330,5,358,39},{358,5,386,39},{386,5,414,39}};
constexpr unsigned patternCodes[]{0,1,2,3,6,7};
constexpr Box tabRhythm{536,72,633,98};
constexpr Box analysisBtns[]{{350,312,437,340},{443,312,530,340},{536,312,622,340}};
constexpr Box autoDelayBtn{256,304,435,332};
constexpr Box loopBtn{443,304,622,332};
constexpr Box patterns[]{{256,124,374,152},{380,124,498,152},{504,124,622,152},
                         {256,158,374,186},{380,158,498,186},{504,158,622,186}};
constexpr Box routeMain{256,306,435,334}, routeAux{443,306,622,334};
constexpr Box swingAdjust{256,187,435,209}, targetAdjust{443,187,622,209};
constexpr Box gapBtn{256,210,622,238};
constexpr Box beatPresets[3]{{256, 248, 374, 276}, {380, 248, 498, 276}, {504, 248, 622, 276}};
// Tab 0: Audio
constexpr Box inDi{256, 124, 435, 152};
constexpr Box inMic{443, 124, 622, 152};
constexpr Box monBtns[4]{
  {256, 174, 343, 202}, {349, 174, 436, 202},
  {442, 174, 529, 202}, {535, 174, 622, 202}
};
constexpr Box drvBtn{256, 224, 622, 252};
constexpr Box bufBtns[5]{
  {256, 274, 326, 302}, {332, 274, 399, 302}, {405, 274, 472, 302},
  {478, 274, 545, 302}, {551, 274, 622, 302}
};

// Tab 1: Gate & Sync
constexpr Box reference{256, 124, 622, 152};
constexpr Box gate{256, 174, 514, 202};
constexpr Box autoGate{522, 174, 622, 202};
constexpr Box delay{256, 224, 622, 252};
constexpr Box asioDelayBtn{256, 266, 435, 294};
constexpr Box measure{443, 266, 622, 294};

// Tab 2: View & Tools
constexpr Box langKoBtn{256, 124, 435, 152};
constexpr Box langEnBtn{443, 124, 622, 152};
constexpr Box sizeBtns[3]{
  {256, 174, 374, 202}, {380, 174, 498, 202}, {504, 174, 622, 202}
};
constexpr Box toolDemoBtn{256, 224, 622, 252};
constexpr Box toolMarkBtn{256, 262, 435, 290};
constexpr Box toolLogsBtn{443, 262, 622, 290};
constexpr Box tolBtns[3]{
  {256, 316, 374, 344}, {380, 316, 498, 344}, {504, 316, 622, 344}
};

// Summary Report Overlay
constexpr Box reportBox{76, 58, 564, 302};
constexpr Box reportClose{528, 64, 556, 84};
constexpr Box reportRetry{438, 266, 552, 294};
constexpr Box reportOpenDir{450, 64, 522, 84};
constexpr Box reportCsv{88, 266, 146, 294};
constexpr Box reportMd{152, 266, 210, 294};
constexpr Box reportTxt{216, 266, 274, 294};
constexpr Box reportCopyAi{280, 266, 396, 294};
#else
using Box = IRECT;
constexpr int stepWidth = 40;
const IRECT mode{394, 352, 559, 398};
const IRECT button{584, 352, 728, 398};

const IRECT source{573, 16, 728, 55};
const IRECT tempo{32, 431, 214, 475};
const IRECT grid{230, 431, 337, 475};
const IRECT gate{353, 431, 527, 475};
const IRECT mic{547,431,607,475}, direct{607,431,655,475}, autoGate{660,431,728,475};
const IRECT reference{32, 497, 337, 541};
const IRECT delay{353, 497, 527, 541};
const IRECT measure{547, 497, 728, 541};
#endif
using bv::Mode;
using bv::State;
#ifdef APP_API
constexpr int options = 2;
#else
constexpr int options = 3;
#endif

class Editor
{
protected:
  bool dirty = true;
  Editor(bv::Input& stream, bv::Settings& config) : input(stream), settings(config) {}
  bv::Input& input;
  bv::Settings& settings;
  bv::Input::Display display{};
  bool calibrating = false, measuringNoise = false;
  unsigned beat = 0;
  Clock::time_point started{};

#ifdef BV_PIXEL
  Lang lang = Lang::En;
  bool setupOpen = false, optionsOpen = false, reportOpen = false, blindMode = false;
  int setupTab = 0; // 0=Audio, 1=Sync, 2=View
  bool patternOpen=false, previewing=false;
  int bank=1;
  Str patternNotice=Str::Count;
  bv::Pattern draft{2,3,7};
  bv::Input::Progress progress{};
  int previewTempo() const {
    return settings.mode==Mode::Host && display.value>=400 && display.value<=2400
      ? (display.value+5)/10 : settings.bpm;
  }
  unsigned previewID=0;
  Clock::time_point previewDeadline{}, previewStart{};
  int previewCell=-1;
  bool hasSessionData() const { return totalCount > 0 || progress.miss || progress.extra; }
  int activePreviewCell() const {
    if (!previewing || !draft.slots) return -1;
    const double elapsedMs = std::chrono::duration<double, std::milli>(Clock::now() - previewStart).count();
    const double cycleMs = 60000.0 * draft.beats / previewTempo();
    if (elapsedMs < 0 || elapsedMs >= cycleMs) return -1;
    return std::clamp(int(elapsedMs * draft.slots / cycleMs), 0, draft.slots - 1);
  }
  bool isStandalone = false;
  unsigned clickPulse=0;
  bool pluginClick=false, separateClick=false, auxReady=false;
  bool isFullscreen = false;
  int uiScale = 1;
  char driverText[56]="ASIO";
  unsigned activeFrames=0;
  int bpmEntry=-1;
  unsigned countdown=0, subBeat=0;
  // Windows supplies the play head at the speaker side of the output queue.
  bool useAudioClock=false;
  unsigned audioBeat=0;
  void showPosition(long long frame,int rate,bool lead) {
    const bool custom = settings.pattern.slots != 0;
    const bv::Grid quarterGrid(rate, {settings.bpm, 1});
    const auto step = frame < 0 ? -1 : (custom ? quarterGrid : bv::Grid(rate, settings)).stepAt(frame);
    if (custom) {
      const auto relative = frame - (lead ? quarterGrid.position(4) : 0);
      const auto slot = relative < 0 ? 0u : 1u + settings.pattern.index(bv::Grid(rate, settings).stepAt(relative));
      if (slot != progress.slot) dirty = true;
      progress.slot = slot;
    }
    const unsigned quarter=step<0 ? 0 : unsigned(step/settings.division);
    const unsigned count=lead && quarter<4 ? 4-quarter : 0;
    const unsigned sub=count || step<0 ? 0 : unsigned(step%settings.division);
    if (countdown!=count || subBeat!=sub) dirty=true;
    countdown=count;
    subBeat=sub;
    audioBeat=step<0 ? 0 : 1+quarter%4;
    useAudioClock=step<0 || count || settings.mode==Mode::Internal;
  }
  unsigned rhythm=0;
  int effectiveDelay() const {
    return settings.autoDelay && settings.mode==Mode::Internal && asioDelayTenths>=0 &&
           asioDelayTenths<=1500 ? asioDelayTenths : settings.offset;
  }
  unsigned clickLevel = 0, monitorMask = 0, bufferChoice = 2;
  bool usingAsio = false, coreAudio=false;
  int asioDelayTenths = -1;
  char statusText[24] = "READY";
  std::array<std::int64_t, 9> hitStep{};
  int totalCount = 0, totalGood = 0;
  double totalSum = 0, totalSumSq = 0;
  std::array<double, 4> beatSum{};
  std::array<int, 4> beatCount{};
  bv::ExportSession recording;
  unsigned segmentNumber=1;
  int sessionRate = 0;
  bool exportSupported = false;
  bool exportHasFolder = false;
  int exportNotice = 0; // 0=none, 1=csv, 2=md, 3=txt, 4=ai copied, -1=fail
#endif

  void resetSessionStats() {
#ifdef BV_PIXEL
    progress={};
    totalCount = totalGood = 0;
    totalSum = totalSumSq = 0;
    beatSum.fill(0);
    beatCount.fill(0);
    hitStep.fill(0);
    recording.hits.clear();
    segmentNumber=1;
    exportNotice = 0;
#endif
  }

  bool loopback=false;
  void begin(bool calibration, bool noise = false,bool loop=false) {
    loopback=loop;
    count = meter = 0;
    referenced = noStream = overflow = false;
    running = true;
    calibrating = calibration;
    measuringNoise = noise;
#ifdef BV_PIXEL
    reportOpen = false;
    optionsOpen = false;
    resetSessionStats();
#endif
    started = lastInput = Clock::now();
    beat = 0;
    display = {};
    auto config = settings;
    if (calibrating) config.mode = Mode::Measure;
    take = input.start(config, noise, loop);
    dirty = true;
  }

  void updateStatus() {
    auto next = input.display(take);
    unsigned pulse = next.phase;
    // No callback means no audio timeline. In this case only the visual
    // rehearsal clock runs. Incoming audio always uses sample time.
    if (!calibrating && settings.mode == Mode::Internal && (noStream || !pulse)) {
      const auto seconds = std::chrono::duration<double>(Clock::now() - started).count();
      pulse = 1 + (static_cast<unsigned>(seconds * settings.bpm / 15) % 16);
    }
    unsigned current = pulse ? (pulse-1)/4 + 1 : 0;
#ifdef BV_PIXEL
    if (useAudioClock && !calibrating) current=audioBeat;
    else if (!calibrating && pulse) {
      const unsigned slot=(pulse-1)%4;
      const unsigned sub=settings.swing ? unsigned(slot>=2) : settings.division==3 ?
        std::min(2u,slot) : slot*settings.division/4;
      if (sub!=subBeat) dirty=true;
      subBeat=sub;
    }
#endif
    if (next.state != display.state || next.value != display.value || current != beat ||
        (calibrating && next.phase != display.phase)) dirty = true;
    display = next;
    beat = current;
    if (calibrating && (display.state == State::Measured || display.state == State::Unstable)) {
      if (display.state == State::Measured) {
        if (measuringNoise) settings.gateDb = bv::NoiseMeter::gateDb(-display.value);
        else { settings.offset = display.value; settings.autoDelay=false; }
      }
      input.stop();
      running = false;
    }
  }

  const char* message() const {
#ifdef BV_PIXEL
    if (calibrating) {
      if (measuringNoise) {
        if (display.state == State::Measured) return tr(lang, Str::GateApplied);
        if (display.state == State::Unstable)
          return -display.value == bv::NoiseMeter::silent ? tr(lang, Str::NoSignal) : tr(lang, Str::TooLoud);
        return noStream ? tr(lang, Str::NoInput) : tr(lang, Str::Quiet3s);
      }
      if (display.state == State::Measured) return tr(lang, Str::DelayApplied);
      if (display.state == State::Unstable) return tr(lang, Str::DelayUnstable);
      if (display.state == State::Stereo) return tr(lang, Str::StereoReq);
      return noStream ? tr(lang, Str::NoInput) : tr(lang, Str::DelayPrompt);
    }
    if (!running) return tr(lang, Str::Ready);
    if (noStream) return settings.mode == Mode::Internal ? tr(lang, Str::VisualOnly) : tr(lang, Str::NoInput);
    if (settings.mode == Mode::Host) {
      if (display.state == State::Missing) return tr(lang, Str::NoDaw);
      if (display.state == State::Paused) return tr(lang, Str::StartDaw);
    }
    return referenced ? tr(lang, Str::RefSet) : tr(lang, Str::WaitingFirst);
#else
    if (calibrating) {
      if (measuringNoise) {
        if (display.state == State::Measured) return "Mic gate applied";
        if (display.state == State::Unstable)
          return -display.value == bv::NoiseMeter::silent ? "No signal - retry" : "Too loud - retry";
        return noStream ? "Check audio input" : "Stay quiet for 3s";
      }
      if (display.state == State::Measured) return "Delay applied";
      if (display.state == State::Unstable) return "Unstable delay - retry";
      if (display.state == State::Stereo) return "Stereo input required";
      return noStream ? "Check audio input" : "L direct   /   R return";
    }
    if (!running) return "Ready";
    if (noStream) return settings.mode == Mode::Internal ? "Visual only" : "Check audio input";
    if (settings.mode == Mode::Host) {
      if (display.state == State::Missing) return "No DAW timing";
      if (display.state == State::Paused) return "Start DAW playback";
    }
    return referenced ? "Reference set" : "Waiting for first hit";
#endif
  }

  unsigned take = 0;
  bool demo = false, referenced = false, overflow = false;
  std::array<double, 9> history{};
  int count = 0, meter = 0;
  bool noStream = false;
  Clock::time_point nextMeter{}, lastInput{};
  static constexpr std::array offsets{4, -6, 12, 8, -3, 1, -17, -8, 6, 3, 14, -5,
                                      -28, -12, 7, 2, -3, 11, -7, 3, 6, -2, 8, -4};
  bool running = false;
  bool smooth = false;
  long long lastStep = -1;

  long long millis() const
  {
    auto t = elapsed;
    if (running) t += Clock::now() - start;
    return std::chrono::duration_cast<std::chrono::milliseconds>(t).count();
  }
  Clock::time_point start;
  Clock::duration elapsed{};

  // Called only by the editor consumer, never on the audio thread.
  virtual void onHit(const bv::Hit&) {}
#ifdef BV_PIXEL
  virtual void onLiveChange(bool /*audioRestartNeeded*/) {}
  virtual bool confirmLoop() { return false; }
  virtual void onCycleClick() {}
  virtual void onSelectMonitor(unsigned) {}
  virtual void onChooseDriver() {}
  virtual void onSelectBuffer(unsigned) {}
  virtual void onToggleFullscreen() {}
  virtual void onSelectScale(int) {}
  virtual void onMark() {}
  virtual void onOpenLogs() {}
  virtual void onLangChanged() {}
  virtual void onToleranceChanged() {}
  virtual bool onExport(bv::ExportFormat) { return false; }
  virtual void onOpenExports() {}

  void recountPocket() {
    const int band = settings.pocketMs();
    if (!recording.hits.empty()) {
      totalGood = 0;
      for (const auto& h : recording.hits)
        if (std::abs(h.deltaMs) <= band) ++totalGood;
    } else if (totalCount > 0 && count > 0 && totalCount == count) {
      totalGood = 0;
      const int n = std::min(count, int(history.size()));
      for (int i = 0; i < n; ++i)
        if (std::abs(history[i]) <= band) ++totalGood;
    }
  }

  const bv::ExportSession& makeExportSession(const std::string& timestamp, const std::string& hostLabel) {
    auto& s=recording;
    s.timestamp = timestamp;
    s.hostLabel = hostLabel;
    s.korean = (lang == Lang::Ko);
    s.settings = settings;
    s.misses=progress.miss;
    s.extras=progress.extra;
    s.rhythm = rhythm;
    s.clickLevel = clickLevel;
    s.effectiveOffsetTenths = settings.mode==Mode::First ? 0 : effectiveDelay();
    s.sampleRate = sessionRate;
    s.actualBpm = (settings.mode == Mode::Host && display.value > 0) ? (display.value / 10.0) : double(settings.bpm);
    s.blindMode = blindMode;
    s.overflow = overflow;
    return s;
  }

  void setStatusText(const char* text) {
    if (!text) return;
    std::snprintf(statusText, sizeof statusText, "%s", text);
    dirty = true;
  }

  bool closeOverlays() {
    if (patternOpen) { endPreview(); patternOpen=false; dirty=true; return true; }
    if (optionsOpen) { optionsOpen = false; dirty = true; return true; }
    if (setupOpen) { setupOpen = false; dirty = true; return true; }
    if (reportOpen) { reportOpen = false; dirty = true; return true; }
    return false;
  }
#endif

  void collect() {
#ifdef BV_PIXEL
    if (settings.pattern.slots && !calibrating) {
      auto now=input.patternProgress(take);
      if (useAudioClock && settings.mode==Mode::Internal) now.slot=progress.slot;
      if (progress!=now) dirty=true;
      progress=now;
    }
#endif
    input.drain(take, [&](bv::Hit hit) {
      onHit(hit);
      if (hit.newSegment) {
        count = 0;
#ifdef BV_PIXEL
        if (!recording.hits.empty()) ++segmentNumber;
#endif
      }
      if (hit.reference) {
        referenced = true;
        count = 0;
        resetSessionStats();
      } else {
        std::move_backward(history.begin(), history.end()-1, history.end());
        history[0] = hit.deltaMs;
#ifdef BV_PIXEL
        std::move_backward(hitStep.begin(), hitStep.end()-1, hitStep.end());
        hitStep[0] = hit.step;
        ++totalCount;
        totalSum += hit.deltaMs;
        totalSumSq += hit.deltaMs * hit.deltaMs;
        if (std::abs(hit.deltaMs) <= settings.pocketMs()) ++totalGood;
        const int q = bv::detail::floorMod(settings.quarter(hit.step),4);
        beatSum[q] += hit.deltaMs;
        ++beatCount[q];
        if (exportSupported) {
          const double sec = sessionRate > 0 ? double(hit.sample) / sessionRate
            : std::chrono::duration<double>(Clock::now() - started).count();
          recording.hits.push_back({hit.step, hit.deltaMs, std::max(0.0, sec),segmentNumber});
        }
#endif
        count = std::min(9, count+1);
      }
      dirty = true;
    });
    if (input.lost(take) && !overflow) {
      overflow = true;
      dirty = true;
    }
  }

  void adjust(const Box& rect, float x, int& v, int step, int lo, int hi) {
    if (x < rect.L+stepWidth || x >= rect.R-stepWidth)
      v = std::clamp(v + (x < rect.MW() ? -step : step), lo, hi);
  }

  long long demoTicks() const {
#ifdef BV_PIXEL
    return millis()*settings.bpm*settings.division;
#else
    return millis()*240;
#endif
  }

  bool changed()
  {
#ifdef BV_PIXEL
    if (previewing) {
      if (!running || !input.preview.load() || Clock::now()>=previewDeadline) {
        if (input.preview.load()) patternNotice=Str::PreviewFail;
        endPreview();
      } else {
        const int cell = activePreviewCell();
        if (cell != previewCell) {
          previewCell = cell;
          dirty = true;
        }
      }
      return dirty;
    }
#endif
    if (running && !demo) {
      collect();
      updateStatus();
      if (!running) {
        meter = 0;
        noStream = false;
      } else if (Clock::now() >= nextMeter) {
        const auto level = input.readLevel();
        if (level) lastInput = Clock::now();
        const bool stale = Clock::now() - lastInput > std::chrono::milliseconds(750);
        const float amplitude = level ? (level - 1) / 10000.f : 0;
        const float db = 20 * std::log10(std::max(0.0001f, amplitude));
        const int n = std::clamp(int(std::ceil((db + 60) / 4)), 0, 15);
        if (meter != n || stale != noStream) dirty = true;
        noStream = stale;
        meter = n;
        nextMeter = Clock::now() + std::chrono::milliseconds(80);
      }
    }
    return dirty || (demo && running && (smooth || demoTicks() / 60000 != lastStep));
  }

  void resetResults() {
    calibrating = false;
    count = 0;
    resetSessionStats();
    referenced = overflow = false;
    dirty = true;
  }

#ifdef BV_PIXEL
  bool waitingForHost() const {
    return !isStandalone && running && !demo && !calibrating && !blindMode &&
      settings.mode==Mode::Host && !noStream &&
      (display.state==State::Missing || display.state==State::Paused);
  }

  void applyLiveSetting(const bv::Settings& before) {
    if (settings.mode==Mode::First) settings.pattern.guide=false;
    const bool bpmChanged = before.bpm != settings.bpm;
    const bool modeChanged = before.mode != settings.mode;
    const bool patternChanged=before.pattern!=settings.pattern;
    const bool gridChanged = patternChanged || before.gridCode() != settings.gridCode();
    const bool killMonitor = !before.mic && settings.mic && monitorMask != 0;
    if (settings.mic) monitorMask = 0;
    if (settings.mode != Mode::Internal) clickLevel = 0;
    if (bpmChanged || modeChanged || gridChanged || before.analysis!=settings.analysis ||
        before.offset!=settings.offset || before.autoDelay!=settings.autoDelay ||
        before.targetMs!=settings.targetMs || before.swingIndex!=settings.swingIndex) resetResults();
    else dirty = true;
    if (running && !demo && !calibrating) {
      const bool restartAudio = isStandalone && (killMonitor || bpmChanged || modeChanged || (patternChanged && (before.pattern.guide || settings.pattern.guide)));
      if (restartAudio) {
        onLiveChange(true);
      } else {
        take = input.start(settings,false,false,!bpmChanged && !modeChanged);
        referenced = false;
        started = Clock::now();
        onLiveChange(false);
      }
    }
  }

  bv::GuideBlock playbackGuide() {
    if (previewing) return bv::GuideBlock::audition(input.preview);
    if (calibrating || settings.mode!=Mode::Internal) return {};
    return {settings.pattern,{0,double(settings.bpm),0,true},nullptr,0,bool(rhythm&8)};
  }
  void endPreview() {
    if (previewing) {
      input.preview=0;
      running=previewing=false;
      previewCell=-1;
      dirty=true;
    }
  }
  void editRhythm(float x,float y,bool shift=false) {
    dirty=true;
    if (patternClose.Contains(x,y) || !patternPanel.Contains(x,y)) {
      endPreview();
      patternOpen=false;
      return;
    }
    if (previewing) {
      if (audition.Contains(x,y)) endPreview();
      return;
    }
    patternNotice=Str::Count;
    for (int i=0;i<4;++i) if (phrases[i].Contains(x,y)) {
      const bool g=draft.guide;
      draft=presets[i];
      draft.guide=g;
      return;
    }
    if (phraseLength.Contains(x,y)) { adjust(phraseLength,x,draft.beats,1,1,4); return; }
    if (phraseSteps.Contains(x,y)) {
      const auto old=draft.slots;
      adjust(phraseSteps,x,draft.slots,shift ? 4 : 1,1,32);
      for (int i=old;i<draft.slots;++i) draft.mask|=1u<<i;
      draft.mask&=bv::Pattern::all(draft.slots);
      return;
    }
    if (allNotes.Contains(x,y)) {
      const auto all=bv::Pattern::all(draft.slots);
      draft.mask=(draft.mask==all && draft.slots>1) ? 1u : all;
      return;
    }
    if (guideBtn.Contains(x,y)) { draft.guide=!draft.guide; return; }
    for (int i=0;i<draft.slots;++i)
      if (cellBox(i,draft.slots).Contains(x,y)) { draft.mask^=1u<<i; return; }
    if (bankSlot.Contains(x,y)) { adjust(bankSlot,x,bank,1,1,4); return; }
    if (bankLoad.Contains(x,y)) {
      patternNotice=patternSlot(bank,draft,false)?Str::LoadedSlot:Str::EmptySlot;
      return;
    }
    if (freePlay.Contains(x,y)) {
      const auto before=settings;
      settings.setGrid(1);
      patternOpen=false;
      if (before!=settings) applyLiveSetting(before);
      return;
    }
    if (bankSave.Contains(x,y)) {
      if (!draft.valid()) { patternNotice=Str::PickStep; return; }
      patternNotice=patternSlot(bank,draft,true)?Str::SavedSlot:Str::ExportFail;
      return;
    }
    if (audition.Contains(x,y)) {
      if (running) { patternNotice=Str::StopPreview; return; }
      if (!draft.valid()) { patternNotice=Str::PickStep; return; }
      const int bpm=previewTempo();
      input.preview=draft.pack() | (std::uint64_t(bpm)<<42) | (std::uint64_t(++previewID&16383)<<50);
      running=previewing=true;
      previewStart=Clock::now();
      previewCell=0;
      previewDeadline=previewStart+std::chrono::milliseconds(2500+60000*draft.beats/bpm);
      return;
    }
    if (applyPattern.Contains(x,y)) {
      if (!draft.valid()) { patternNotice=Str::PickStep; return; }
      const auto before=settings;
      settings.setGrid(1);
      settings.pattern=draft;
      if (draft.guide && settings.mode==Mode::First) settings.mode=Mode::Internal;
      patternOpen=false;
      if (before!=settings) applyLiveSetting(before);
    }
  }

  void toggleDemoMode(bool wantDemo) {
    if (demo == wantDemo) return;
    input.stop();
    demo = wantDemo;
    running = referenced = overflow = noStream = calibrating = reportOpen = optionsOpen = false;
    count = meter = 0;
    resetSessionStats();
    elapsed = {};
    dirty = true;
  }

  void clickSetup(float x, float y, bool shift, bool ctrl) {
    if (drawerClose.Contains(x, y)) { setupOpen = false; dirty = true; return; }
    if (tabAudio.Contains(x, y)) { setupTab = 0; dirty = true; return; }
    if (tabSync.Contains(x, y)) { setupTab = 1; dirty = true; return; }
    if (tabView.Contains(x, y)) { setupTab = 2; dirty = true; return; }
    if ((isStandalone || pluginClick) && tabRhythm.Contains(x,y)) { setupTab=3; dirty=true; return; }
    if (setupTab==3) {
      if (calibrating) return;
      if (swingAdjust.Contains(x,y) || targetAdjust.Contains(x,y)) {
        const auto before=settings;
        if (swingAdjust.Contains(x,y)) {
          if (x<swingAdjust.L+28) settings.swingIndex=(settings.swingIndex+13)%14;
          else if (x>=swingAdjust.R-28) settings.swingIndex=(settings.swingIndex+1)%14;
          else settings.swingIndex=0;
        } else {
          const int step=shift ? 5 : 1;
          settings.targetMs=std::clamp(x<targetAdjust.L+28 ? settings.targetMs-step :
            x>=targetAdjust.R-28 ? settings.targetMs+step : 0,-15,15);
        }
        if (before!=settings) applyLiveSetting(before);
        return;
      }
      for (unsigned i=0;i<6;++i) if (patterns[i].Contains(x,y)) rhythm=(rhythm&8)|patternCodes[i];
      if (gapBtn.Contains(x,y)) rhythm^=8;
      if (beatPresets[0].Contains(x, y)) {
        rhythm = ((rhythm >> 4) == 10u) ? (rhythm & 15) : ((rhythm & 15) | (10u << 4));
        if (!clickLevel && (rhythm >> 4)) onCycleClick();
        else onLiveChange(false);
        dirty = true;
        return;
      }
      if (beatPresets[1].Contains(x, y)) {
        rhythm = ((rhythm >> 4) == 1u) ? (rhythm & 15) : ((rhythm & 15) | (1u << 4));
        if (!clickLevel && (rhythm >> 4)) onCycleClick();
        else onLiveChange(false);
        dirty = true;
        return;
      }
      if (beatPresets[2].Contains(x, y)) {
        rhythm &= 15;
        onLiveChange(false);
        dirty = true;
        return;
      }
      if (pluginClick && routeMain.Contains(x,y)) separateClick=false;
      if (pluginClick && routeAux.Contains(x,y)) separateClick=true;
      onLiveChange(false);
      dirty=true;
      return;
    }
    const auto before = settings;
    if (setupTab == 0) {
      if (running && calibrating) return;
      for (unsigned i=0;i<3;++i)
        if (analysisBtns[i].Contains(x,y)) settings.analysis=i;
      if (inDi.Contains(x, y)) settings.selectMic(false);
      if (inMic.Contains(x, y)) settings.selectMic(true);
      if (isStandalone) {
        for (unsigned i = 0; i < 4; ++i)
          if (monBtns[i].Contains(x, y)) { onSelectMonitor(i); dirty = true; return; }
        if (drvBtn.Contains(x, y)) { onChooseDriver(); dirty = true; return; }
        if (usingAsio) {
          for (unsigned i = 0; i < 5; ++i)
            if (bufBtns[i].Contains(x, y)) { onSelectBuffer(i); dirty = true; return; }
        }
      }
      if (before != settings) {
        if (!demo && !calibrating) applyLiveSetting(before);
        else { if (settings.mic) monitorMask = 0; dirty = true; }
      }
      return;
    }
    if (setupTab == 1) {
      if (reference.Contains(x, y) && !calibrating) {
        settings.mode = Mode(std::min(options-1, int((x-reference.L)*options/reference.W())));
        if (pluginClick && !demo && settings.mode==Mode::Internal && !clickLevel)
          clickLevel=1;
      }
      if (gate.Contains(x, y) && !calibrating)
        adjust(gate, x, settings.gateDb, 3, -60, -6);
      if (settings.mic && autoGate.Contains(x, y) && !running && !demo) {
        setupOpen = false;
        begin(true, true);
        return;
      }
      if (settings.mode != Mode::First && !calibrating) {
        if (isStandalone && (usingAsio || coreAudio) && loopBtn.Contains(x,y) &&
            !running && !demo && !settings.mic && settings.analysis && confirmLoop()) {
          setupOpen=false;
          monitorMask=0;
          begin(true,false,true);
          return;
        }
        if (usingAsio && autoDelayBtn.Contains(x,y)) settings.autoDelay=!settings.autoDelay;
        if (delay.Contains(x,y) || (asioDelayBtn.Contains(x,y) && asioDelayTenths>=0))
          settings.autoDelay=false;
        if (delay.Contains(x, y))
          adjust(delay, x, settings.offset, shift ? 100 : ctrl ? 1 : 10, -1500, 1500);
        if (asioDelayBtn.Contains(x, y) && asioDelayTenths >= 0)
          settings.offset = std::clamp(asioDelayTenths, -1500, 1500);
        if (measure.Contains(x, y) && !running && !demo) {
          setupOpen = false;
          begin(true);
          return;
        }
      }
      if (before != settings) {
        if (!demo && !calibrating) applyLiveSetting(before);
        else dirty = true;
      }
      return;
    }
    // Tab 2: View & Tools
    if (langKoBtn.Contains(x, y) && lang != Lang::Ko) { lang = Lang::Ko; onLangChanged(); dirty = true; return; }
    if (langEnBtn.Contains(x, y) && lang != Lang::En) { lang = Lang::En; onLangChanged(); dirty = true; return; }
    if (sizeBtns[0].Contains(x, y)) { onSelectScale(1); dirty = true; return; }
    if (sizeBtns[1].Contains(x, y)) { onSelectScale(2); dirty = true; return; }
    if (isStandalone && sizeBtns[2].Contains(x, y)) { onToggleFullscreen(); dirty = true; return; }
    if (toolDemoBtn.Contains(x, y)) { setupOpen = false; toggleDemoMode(!demo); return; }
    if (isStandalone && toolMarkBtn.Contains(x, y)) { onMark(); return; }
    if (isStandalone && toolLogsBtn.Contains(x, y)) { onOpenLogs(); return; }
    for (int i = 0; i < 3; ++i) {
      if (tolBtns[i].Contains(x, y)) {
        const int chosen = 2 - i; // 0=Easy(2), 1=Normal(1), 2=Tight(0)
        if (settings.tolerance != chosen) {
          settings.tolerance = chosen;
          recountPocket();
          onToleranceChanged();
          dirty = true;
        }
        return;
      }
    }
  }

  void click(float x, float y, bool shift, bool ctrl)
  {
    if (calibrating && !running) calibrating=loopback=false;
    if (patternOpen) { editRhythm(x,y,shift); return; }
    // 1. Report overlay intercepts clicks when open
    if (reportOpen) {
      if (reportClose.Contains(x, y) || !reportBox.Contains(x, y)) {
        reportOpen = false;
        dirty = true;
      } else if (reportRetry.Contains(x, y)) {
        reportOpen = false;
        begin(false);
      } else if (exportHasFolder && reportOpenDir.Contains(x, y)) {
        onOpenExports();
      } else if (exportSupported && hasSessionData()) {
        if (reportCsv.Contains(x, y)) {
          exportNotice = onExport(bv::ExportFormat::Csv) ? 1 : -1;
          dirty = true;
        } else if (reportMd.Contains(x, y)) {
          exportNotice = onExport(bv::ExportFormat::Markdown) ? 2 : -1;
          dirty = true;
        } else if (reportTxt.Contains(x, y)) {
          exportNotice = onExport(bv::ExportFormat::Text) ? 3 : -1;
          dirty = true;
        } else if (reportCopyAi.Contains(x, y)) {
          exportNotice = onExport(bv::ExportFormat::AiClipboard) ? 4 : -1;
          dirty = true;
        }
      }
      return;
    }

    // Select a single quarter first, then add/remove quarters. An empty
    // selection restores the underlying click grid, including swing and GAP.
    if ((isStandalone || pluginClick) && !demo && !calibrating) {
      for (unsigned i=0;i<4;++i) if (beatKeys[i].Contains(x,y)) {
        const unsigned bit=1u<<(4+i);
        rhythm=shift ? (rhythm&15)|bit : rhythm^bit;
        if (!clickLevel && (rhythm>>4)) onCycleClick();
        else onLiveChange(false);
        dirty=true;
        return;
      }
    }

    // 2. Setup drawer intercepts clicks when open (header buttons stay clickable)
    if (setupOpen) {
      if (setupBtn.Contains(x, y)) { setupOpen = false; dirty = true; return; }
      if (langBtn.Contains(x, y)) { lang = (lang == Lang::Ko ? Lang::En : Lang::Ko); onLangChanged(); dirty = true; return; }
      if (fullBtn.Contains(x, y)) { onToggleFullscreen(); dirty = true; return; }
      if (drawerBox.Contains(x, y)) { clickSetup(x, y, shift, ctrl); return; }
      setupOpen = false;
      dirty = true;
      return;
    }

    // 3. Header controls
    if (langBtn.Contains(x, y)) { lang = (lang == Lang::Ko ? Lang::En : Lang::Ko); onLangChanged(); dirty = true; return; }
    if (setupBtn.Contains(x, y)) { optionsOpen = false; setupOpen = true; dirty = true; return; }
    if (fullBtn.Contains(x, y)) { onToggleFullscreen(); dirty = true; return; }
    if (statusPill.Contains(x, y)) { optionsOpen = false; setupOpen = true; setupTab = isStandalone ? 0 : 1; dirty = true; return; }

    // 4. Options popover
    if (optionsOpen) {
      if (optionsBtn.Contains(x, y)) { optionsOpen = false; dirty = true; return; }
      if (popoverBox.Contains(x, y)) {
        if (optBlind.Contains(x, y)) { blindMode = !blindMode; dirty = true; return; }
        if (optReport.Contains(x, y)) {
          optionsOpen = false;
          if (demo) smooth = !smooth;
          else if (hasSessionData()) { exportNotice = 0; reportOpen = true; }
          dirty = true;
          return;
        }
        if (optDemo.Contains(x, y)) { toggleDemoMode(!demo); return; }
        return;
      }
      optionsOpen = false;
      dirty = true;
      return;
    }

    if (pluginClick && !demo && !calibrating && settings.mode!=Mode::Host &&
        dawShortcut.Contains(x,y)) {
      const auto before=settings;
      settings.mode=Mode::Host;
      display={};
      applyLiveSetting(before);
      return;
    }
    if (waitingForHost() && firstShortcut.Contains(x,y)) {
      auto before=settings;
      if (display.value>=400 && display.value<=2400) settings.bpm=(display.value+5)/10;
      settings.mode=Mode::First;
      display={};
      applyLiveSetting(before);
      return;
    }

    // 5. Bottom 5 controls (ALWAYS editable even while running!)
    if (optionsBtn.Contains(x, y)) { optionsOpen = true; dirty = true; return; }

    if (!calibrating) {
      const auto before = settings;
      if (settings.mode != Mode::Host && tempo.Contains(x, y))
        adjust(tempo, x, settings.bpm, shift ? 10 : 1, 40, 240);
      if (editPattern.Contains(x,y) && !demo) {
        patternOpen=true;
        patternNotice=Str::Count;
        if (settings.pattern.slots) draft=settings.pattern;
        dirty=true;
        return;
      }
      if (grid.Contains(x,y)) {
        constexpr int next[]{1,2,4,bv::Settings::swingCode,3,1};
        settings.setGrid(settings.pattern.slots ? 1 : next[settings.gridCode()]);
      }
      if (!demo && clickBox.Contains(x, y)) {
        if (isStandalone || pluginClick) { onCycleClick(); dirty = true; return; }
        if (settings.mode != Mode::First) { setupOpen = true; setupTab = 1; dirty = true; return; }
      }
      if (before != settings) { applyLiveSetting(before); return; }
    }

    if (!button.Contains(x, y)) return;
    if (!demo) {
      noStream = false;
      lastInput = Clock::now();
      if (running) {
        const bool showReport = blindMode && !calibrating;
        input.stop();
        collect();
        meter = 0;
        running = calibrating = false;
        if (showReport && (totalCount >= 2 || progress.miss || progress.extra)) { exportNotice = 0; reportOpen = true; }
      } else {
        begin(false);
      }
      dirty = true;
      return;
    }
    const auto now = Clock::now();
    if (running) elapsed += now - start;
    else start = now;
    running = !running;
    dirty = true;
  }
#else
  void click(float x, float y, bool shift, bool ctrl)
  {
    if (source.Contains(x, y)) {
      const bool wantDemo = x >= source.MW();
      if (demo == wantDemo) return;
      input.stop();
      demo = wantDemo;
      running = referenced = overflow = noStream = calibrating = false;
      count = meter = 0;
      elapsed = {};
      dirty = true;
      return;
    }
    if (!demo && !running) {
      const auto before = settings;
      if (mic.Contains(x,y)) settings.selectMic(true);
      if (direct.Contains(x,y)) settings.selectMic(false);
      if (settings.mic && autoGate.Contains(x,y)) {
        begin(true, true);
        return;
      }
      if (reference.Contains(x,y)) {
        settings.mode = Mode(std::min(options-1, int((x-reference.L)*options/reference.W())));
      }
      if (settings.mode != Mode::First) {
        if (delay.Contains(x,y)) adjust(delay, x, settings.offset, shift ? 100 : ctrl ? 1 : 10, -1500, 1500);
        if (measure.Contains(x,y)) {
          begin(true);
          return;
        }
      }
      if (settings.mode != Mode::Host && tempo.Contains(x,y)) adjust(tempo, x, settings.bpm, shift ? 10 : 1, 40, 240);
      if (gate.Contains(x,y)) adjust(gate, x, settings.gateDb, 3, -60, -6);
      if (grid.Contains(x,y)) settings.division = settings.division == 4 ? 1 : settings.division * 2;
      if (before != settings) resetResults();
    }
    if (demo && mode.Contains(x, y)) {
      smooth = !smooth;
      dirty = true;
      return;
    }
    if (!button.Contains(x, y)) return;
    if (!demo) {
      noStream = false;
      lastInput = Clock::now();
      if (running) {
        input.stop();
        collect();
        meter = 0;
        running = calibrating = false;
      } else {
        begin(false);
      }
      dirty = true;
      return;
    }
    const auto now = Clock::now();
    if (running) elapsed += now - start;
    else start = now;
    running = !running;
    dirty = true;
  }
#endif

  struct Frame {
    int index;
    float phase;
    int visible;
    int n;
    double avg;
    int good;
    bool waiting;
#ifdef BV_PIXEL
    int totalN;
    double sessionAvg;
    double sessionSd;
    int totalGood;
#endif
  };

  double reading(int index, int age) const {
    return demo ? offsets[(index + offsets.size() - age) % offsets.size()] : history[age];
  }

  Frame snapshot() {
    dirty = false;
    const auto ticks = demo ? demoTicks() : 0;
    lastStep = ticks / 60000;
    const int index = lastStep % offsets.size();
    const float phase = smooth ? (ticks % 60000) / 60000.f : 0.f;
    const int visible = demo ? 9 : count;
    const bool waiting = !demo && running && (noStream || (settings.mode == Mode::Host &&
      !calibrating && (display.state == State::Missing || display.state == State::Paused)));
    int n = std::min(8, visible), good = 0;
    double sum = 0;
    for (int i = 0; i < n; ++i) {
      auto delta = reading(index, i);
      sum += delta;
      good += std::abs(delta) <= settings.pocketMs();
    }
#ifdef BV_PIXEL
    if (demo) {
      double sSum = 0, sSq = 0;
      int sGood = 0;
      for (int i = 0; i < n; ++i) {
        const double d = reading(index, i);
        sSum += d;
        sSq += d * d;
        sGood += std::abs(d) <= settings.pocketMs();
      }
      const double avgD = n ? sSum / n : 0.;
      const double varD = n ? std::max(0., sSq / n - avgD * avgD) : 0.;
      return {index, phase, visible, n, avgD, good, waiting, n, avgD, std::sqrt(varD), sGood};
    }
    const double sAvg = totalCount ? totalSum / totalCount : 0.;
    const double sVar = totalCount ? std::max(0., totalSumSq / totalCount - sAvg * sAvg) : 0.;
    return {index, phase, visible, n, n ? sum/n : 0., good, waiting, totalCount, sAvg, std::sqrt(sVar), totalGood};
#else
    return {index, phase, visible, n, n ? sum/n : 0., good, waiting};
#endif
  }
};
} // namespace bvui

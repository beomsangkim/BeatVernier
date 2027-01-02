#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Timing.h"
#include "ui/Editor.h"
#include "ui/PixelView.h"

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #cond); std::exit(1); } } while (0)

struct TestView : bvui::PixelView {
  int driverRequests = 0;
  void onChooseDriver() override { ++driverRequests; }
  bool liveCalled = false;
  bool lastRestart = false;
  int exportCalls = 0;
  int folderCalls = 0;
  bv::ExportFormat lastExportFmt = bv::ExportFormat::Csv;
  bool exportReturn = true;
  TestView(bv::Input& stream, bv::Settings& config) : PixelView(stream, config) {
    isStandalone = true;
    exportSupported = true;
    exportHasFolder = true;
    usingAsio = true;
    asioDelayTenths = 79;
    setStatusText("ASIO 64");
  }
  void onLiveChange(bool restart) override { liveCalled = true; lastRestart = restart; }
  bool onExport(bv::ExportFormat fmt) override { ++exportCalls; lastExportFmt = fmt; return exportReturn; }
  void onOpenExports() override { ++folderCalls; }

  void rhythms() {
    auto tap=[&](bvui::Box b){ click(b.MW(),b.MH(),false,false); };
    using namespace bvui;
    running=demo=setupOpen=reportOpen=optionsOpen=calibrating=false;
    settings={};
    tap(editPattern);
    CHECK(patternOpen);
    tap(phrases[1]);
    tap(cellBox(1,3));
    tap(guideBtn);
    CHECK(draft.mask==5 && draft.guide);
    draw();
    tap(audition);
    CHECK(previewing && input.preview && previewCell==0);
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < pixel::palette.size());
    tap(audition);
    CHECK(!input.preview && !running && previewCell==-1);
    tap(applyPattern);
    CHECK(!patternOpen && settings.pattern==draft && settings.mode==bv::Mode::Internal);
    tap(editPattern);
    tap(phrases[3]);
    CHECK(draft.mask==0x49 && draft.guide);
    tap(patternClose);
    CHECK(settings.pattern.mask==5);
    tap(editPattern);
    // Shift-clicking phraseSteps '+' jumps by 4 and turns on all newly added cells.
    tap(phrases[0]); // 1 beat / 3 slots, mask=7
    click(phraseSteps.R-4, phraseSteps.MH(), true, false);
    CHECK(draft.slots==7 && draft.mask==0x7f);
    // Smart allNotes toggle: all ON -> beat 1 only -> all ON.
    tap(allNotes);
    CHECK(draft.mask==1u);
    tap(allNotes);
    CHECK(draft.mask==0x7f);
    // Empty mask warns only on save/preview/apply, not on editing controls, and EN text fits.
    draft={1,1,0,false};
    tap(phraseLength);
    CHECK(patternNotice==Str::Count);
    tap(guideBtn);
    CHECK(patternNotice==Str::Count && draft.guide);
    tap(bankSave);
    CHECK(patternNotice==Str::PickStep);
    patternNotice=Str::Count;
    tap(audition);
    CHECK(patternNotice==Str::PickStep && !previewing);
    patternNotice=Str::Count;
    tap(applyPattern);
    CHECK(patternNotice==Str::PickStep && patternOpen);
    lang=Lang::En;
    draw();
    // Bottom bar siblings must not overlap and modal must follow instrument-first order.
    CHECK(button.R < tempo.L && tempo.R < grid.L && grid.R < editPattern.L &&
          editPattern.R < clickBox.L && clickBox.R < optionsBtn.L);
    CHECK(phraseLength.B < cellBox(0,3).T && cellBox(0,3).B < phrases[0].T &&
          phrases[0].B < bankSlot.T && bankSlot.B < applyPattern.T);
    // Ensure EN PickStep text stays within [bankLoad.R+6, patternPanel.R-6].
    CHECK(pixel::Canvas::measure(tr(Lang::En, Str::PickStep), 1) <= (patternPanel.R - 6) - (bankLoad.R + 6));
    // Clicking the dimmed GRID 1/4 button while a custom pattern is active returns to 1/4 free play.
    tap(patternClose);
    settings.setGrid(1);
    settings.pattern = {2, 3, 5, true};
    tap(grid);
    CHECK(!settings.pattern.slots && settings.division == 1);
    tap(editPattern);
    tap(freePlay);
    CHECK(!settings.pattern.slots && settings.division == 1);
    // MISS/EXTRA-only pattern session allows opening Report and exporting.
    totalCount=0;
    progress={0,2,0};
    CHECK(hasSessionData());
    exportCalls=0;
    tap(optionsBtn);
    tap(optReport);
    CHECK(reportOpen);
    tap(reportCsv);
    CHECK(exportCalls==1 && lastExportFmt==bv::ExportFormat::Csv);
    reportOpen=false;
    progress={};
  }
  void records() {
    settings={120,4,-36,bv::Mode::Host};
    sessionRate=8000;
    begin(false);
    float x[4000]={.6f};
    float* p[]{x};
    for (int loop=0;loop<2;++loop) {
      for (int beat=0;beat<4;++beat)
        input.process(sessionRate,p,1,4000,{double(beat),120,0,true});
      collect();
    }
    const auto& s=makeExportSession("test","host");
    CHECK(totalCount==8 && s.hits.size()==8 && s.hits.back().segment==2);
    CHECK(bv::formatMarkdown(s).find("#2 / 4")!=std::string::npos);
    settings.mode=bv::Mode::Internal;
    begin(false);
    for (int n=0;n<10001;++n) { input.process(sessionRate,p,1,1000); collect(); }
    CHECK(recording.hits.size()==10001 && totalCount==10001 && !overflow);
    auto before=settings;
    settings.mode=bv::Mode::First;
    settings.offset=79;
    clickLevel=0;
    lastRestart=false;
    applyLiveSetting(before);
    CHECK(lastRestart && makeExportSession("test","first").effectiveOffsetTenths==0);
  }
  void test() {
    using namespace pixel;
    // 1. Studio Graphite palette & initial render
    CHECK(changed());
    draw();
    CHECK(!changed());
    CHECK(canvas.pixels[0] == Surface);
    CHECK(canvas.pixels[100*width + 332] == Pocket);      // 0ms center line
    CHECK(canvas.pixels[100*width + 255] == PocketBg);    // ±15ms default pocket band (332-81=251)
    CHECK(canvas.pixels[100*width + 245] == Void);        // outside ±15ms band
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    // Bunny sprite rendered in header (check bright body pixel around x=24, y=20)
    CHECK(canvas.pixels[20*width + 24] == Bright);

    // 2. Double-encoded markers under default Normal (±15 ms / >30 ms alert)
    count = 5;
    history = {4, -18, 18, -35, 15};
    hitStep = {0, 1, 2, 3, 4};
    totalCount = 5;
    totalSum = 4 - 18 + 18 - 35 + 15;
    totalSumSq = 16 + 324 + 324 + 1225 + 225;
    totalGood = 2;
    beatSum = {4, -18, 18, -35};
    beatCount = {1, 1, 1, 1};
    draw();
    // py1 = 48 + 168 = 216 -> rows are 204 (i=0), 189 (i=1), 174 (i=2), 159 (i=3), 144 (i=4)
    CHECK(canvas.pixels[189*width + 235] == Rush);   // -18ms left chevron (332 - 97 = 235)
    CHECK(canvas.pixels[174*width + 429] == Drag);   // +18ms right chevron (332 + 97 = 429)
    // -35ms extreme alert chevron (hollow core, Alert edge, 332 - 189 = 143)
    bool hasAlert = false;
    for (int dx = -6; dx <= 6; ++dx) hasAlert |= (canvas.pixels[159*width + 143 + dx] == Alert);
    CHECK(hasAlert);
    CHECK(canvas.pixels[144*width + 413] == Pocket); // +15ms inclusive pocket edge (332 + 81 = 413)
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());

    // 2b. Live tolerance switching in Tab 2 updates band & totalGood without resetting hits
    recording.hits = {{0, 4.0, 0.1}, {1, -12.0, 0.5}, {2, 15.0, 1.0}, {3, -18.0, 1.5}, {4, 24.0, 2.0}};
    totalCount = 5;
    count = 5;
    history = {4, -12, 15, -18, 24};
    totalGood = 3; // Normal ±15: 4, -12, 15
    click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
    click(bvui::tabView.MW(), bvui::tabView.MH(), false, false);
    CHECK(setupOpen && setupTab == 2);
    // Tight ±10 (tolBtns[2])
    click(bvui::tolBtns[2].MW(), bvui::tolBtns[2].MH(), false, false);
    CHECK(settings.tolerance == 0 && totalCount == 5 && totalGood == 1);
    click(bvui::drawerClose.MW(), bvui::drawerClose.MH(), false, false);
    draw();
    CHECK(canvas.pixels[100*width + 265] == Void);
    CHECK(canvas.pixels[100*width + 300] == PocketBg);
    // Easy ±20 (tolBtns[0])
    click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
    click(bvui::tolBtns[0].MW(), bvui::tolBtns[0].MH(), false, false);
    CHECK(settings.tolerance == 2 && totalCount == 5 && totalGood == 4);
    click(bvui::drawerClose.MW(), bvui::drawerClose.MH(), false, false);
    draw();
    CHECK(canvas.pixels[100*width + 230] == PocketBg);
    // Restore Normal ±15 (tolBtns[1]) and verify Tab 2 KO/EN render
    click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
    click(bvui::tolBtns[1].MW(), bvui::tolBtns[1].MH(), false, false);
    CHECK(settings.tolerance == 1 && totalCount == 5 && totalGood == 3);
    lang = bvui::Lang::Ko;
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    lang = bvui::Lang::En;
    setupTab = 0;
    click(bvui::drawerClose.MW(), bvui::drawerClose.MH(), false, false);
    recording.hits.clear();

    // 3. KO / EN toggle renders Hangul cleanly within 16 colors
    click(bvui::langBtn.MW(), bvui::langBtn.MH(), false, false);
    CHECK(lang == bvui::Lang::Ko);
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    click(bvui::langBtn.MW(), bvui::langBtn.MH(), false, false);
    CHECK(lang == bvui::Lang::En);

    // 4. Options popover & Demo mode
    click(bvui::optionsBtn.MW(), bvui::optionsBtn.MH(), false, false);
    CHECK(optionsOpen);
    draw();
    click(bvui::optDemo.MW(), bvui::optDemo.MH(), false, false);
    CHECK(demo && !optionsOpen && !running);
    draw();
    auto frame = snapshot();
    CHECK(frame.n == 8 && frame.good == 8 && frame.totalN == 8); // default Normal ±15 covers all 8 initial demo offsets
    click(bvui::button.MW(), bvui::button.MH(), false, false);
    CHECK(running);
    click(bvui::button.MW(), bvui::button.MH(), false, false);
    CHECK(!running);
    click(bvui::optionsBtn.MW(), bvui::optionsBtn.MH(), false, false);
    click(bvui::optDemo.MW(), bvui::optDemo.MH(), false, false);
    CHECK(!demo && totalCount == 0);

    // 5. Setup Drawer: tabs, reference modes, live edit while running
    click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
    CHECK(setupOpen && setupTab == 0);
    click(580,325,false,false);
    CHECK(settings.analysis==2);
    click(380,325,false,false);
    CHECK(settings.analysis==0);
    click(580,85,false,false);
    click(316,21,false,false);
    CHECK(rhythm==16);
    click(316,21,false,false);
    CHECK(!rhythm);
    click(342,21,false,false);
    click(398,21,false,false);
    click(430,220,false,false);
    CHECK(rhythm==168 && setupTab==3);
    click(316,21,true,false);
    CHECK(rhythm==24);
    click(316,21,false,false);
    CHECK(rhythm==8);
    click(430,170,false,false);
    CHECK(rhythm==14);
    click(550,170,false,false);
    CHECK(rhythm==15);
    click(bvui::beatPresets[0].MW(), bvui::beatPresets[0].MH(), false, false);
    CHECK((rhythm >> 4) == 10u);
    click(bvui::beatPresets[1].MW(), bvui::beatPresets[1].MH(), false, false);
    CHECK((rhythm >> 4) == 1u);
    click(bvui::beatPresets[2].MW(), bvui::beatPresets[2].MH(), false, false);
    CHECK((rhythm >> 4) == 0u);
    lang = bvui::Lang::Ko;
    for (int t : {0, 1, 2, 3}) {
      setupTab = t;
      dirty = true;
      draw();
      CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    }
    setupTab = 3;
    lang = bvui::Lang::En;
    draw();
    click(270,85,false,false);
    click(bvui::drvBtn.MW(), bvui::drvBtn.MH(), false, false);
    CHECK(driverRequests == 1 && usingAsio && bufferChoice == 2);
    activeFrames = 128;
    draw();
    CHECK(bufferChoice == 2); // A driver fallback must not overwrite the request.
    activeFrames = 0;
    draw();
    click(bvui::tabSync.MW(), bvui::tabSync.MH(), false, false);
    CHECK(setupTab == 1);
    draw();
    // Select Internal mode (middle of 3 plugin options -> x ~ MW)
    click(bvui::reference.MW(), bvui::reference.MH(), false, false);
    CHECK(settings.mode == bv::Mode::Internal);
    click(420,316,false,false);
    CHECK(settings.autoDelay && effectiveDelay()==79);
    // Apply ASIO reported delay (+7.9 ms)
    click(bvui::asioDelayBtn.MW(), bvui::asioDelayBtn.MH(), false, false);
    CHECK(!settings.autoDelay && settings.offset == 79);
    // Fine-adjust offset (+0.1 ms with Ctrl)
    click(bvui::delay.R - 10, bvui::delay.MH(), false, true);
    CHECK(settings.offset == 80);
    click(bvui::drawerClose.MW(), bvui::drawerClose.MH(), false, false);
    CHECK(!setupOpen);

    // Header and count-in must change at the very same sample as each click.
    settings.bpm=137;
    for (int code:{1,2,3,4,5}) {
      settings.setGrid(code);
      int div=settings.division;
      bv::Grid g(44100,settings);
      for (int i=0;i<12*div;++i) {
        showPosition(g.position(i),44100,true);
        CHECK(audioBeat==unsigned(i/div%4+1));
        CHECK(countdown==unsigned(std::max(0,4-i/div)));
        CHECK(subBeat==unsigned(i<4*div?0:i%div));
      }
    }
    settings.bpm=120;
    settings.setGrid(1);
    useAudioClock=false;
    // 6. Start & edit BPM / Grid LIVE while running!
    click(bvui::button.MW(), bvui::button.MH(), false, false);
    CHECK(running);
    liveCalled = false;
    click(bvui::tempo.R - 10, bvui::tempo.MH(), true, false); // Shift +10 BPM
    CHECK(running && settings.bpm == 130 && liveCalled);
    click(bvui::grid.MW(), bvui::grid.MH(), false, false);
    CHECK(running && settings.division == 2);
    for (int code:{4,3,5,1,2}) {
      click(bvui::grid.MW(),bvui::grid.MH(),false,false);
      CHECK(settings.gridCode()==code);
    }
    monitorMask = 1;
    liveCalled = false;
    lastRestart = false;
    click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
    click(bvui::tabAudio.MW(), bvui::tabAudio.MH(), false, false);
    click(bvui::inMic.MW(), bvui::inMic.MH(), false, false);
    CHECK(settings.mic && monitorMask == 0 && liveCalled && lastRestart);
    click(bvui::inDi.MW(), bvui::inDi.MH(), false, false);
    click(bvui::drawerClose.MW(), bvui::drawerClose.MH(), false, false);
    draw();
    click(bvui::button.MW(), bvui::button.MH(), false, false);
    CHECK(!running);

    // 7. MIC/DI independent profiles + AUTO 3s noise calibration
    click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
    click(bvui::tabAudio.MW(), bvui::tabAudio.MH(), false, false);
    click(bvui::inMic.MW(), bvui::inMic.MH(), false, false);
    CHECK(settings.mic && settings.gateDb == -30 && settings.offset == 0);
    click(bvui::tabSync.MW(), bvui::tabSync.MH(), false, false);
    click(bvui::delay.R - 10, bvui::delay.MH(), false, false); // +1.0 ms
    CHECK(settings.offset == 10);
    for (float v : {0.f, .4f, .023f}) {
      click(bvui::autoGate.MW(), bvui::autoGate.MH(), false, false);
      CHECK(running && measuringNoise && calibrating);
      std::array<float, 480> samples;
      samples.fill(v);
      float* in[]{samples.data()};
      for (int i = 0; i < 300; ++i) input.process(48000, in, 1, 480);
      CHECK(changed() && !running && count == 0);
      CHECK(settings.gateDb == (v == .023f ? -23 : -30));
      CHECK(settings.offset == 10);
      draw();
      click(bvui::setupBtn.MW(), bvui::setupBtn.MH(), false, false);
      click(bvui::tabSync.MW(), bvui::tabSync.MH(), false, false);
    }
    // Switch back to DI and verify values survived
    click(bvui::tabAudio.MW(), bvui::tabAudio.MH(), false, false);
    click(bvui::inDi.MW(), bvui::inDi.MH(), false, false);
    CHECK(!settings.mic && settings.gateDb == -36 && settings.offset == 80);
    click(bvui::tabView.MW(), bvui::tabView.MH(), false, false);
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    click(bvui::drawerClose.MW(), bvui::drawerClose.MH(), false, false);

    // 8. Blind mode opens summary report automatically on Stop
    click(bvui::optionsBtn.MW(), bvui::optionsBtn.MH(), false, false);
    click(bvui::optBlind.MW(), bvui::optBlind.MH(), false, false);
    CHECK(blindMode);
    click(bvui::optionsBtn.MW(), bvui::optionsBtn.MH(), false, false);
    click(bvui::button.MW(), bvui::button.MH(), false, false);
    CHECK(running);
    // Feed 3 impulses in Internal mode (120 BPM? currently 130 BPM -> inject hits directly into take)
    totalCount = 4; totalGood = 3; totalSum = 8.0; totalSumSq = 68.0;
    beatSum = {2, -1, 4, 3}; beatCount = {1, 1, 1, 1};
    draw();
    click(bvui::button.MW(), bvui::button.MH(), false, false);
    CHECK(!running && reportOpen);
    exportCalls = folderCalls = 0;
    exportReturn = true;
    click(bvui::reportCsv.MW(), bvui::reportCsv.MH(), false, false);
    CHECK(exportCalls == 1 && lastExportFmt == bv::ExportFormat::Csv && exportNotice == 1);
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    click(bvui::reportMd.MW(), bvui::reportMd.MH(), false, false);
    CHECK(exportCalls == 2 && lastExportFmt == bv::ExportFormat::Markdown && exportNotice == 2);
    click(bvui::reportTxt.MW(), bvui::reportTxt.MH(), false, false);
    CHECK(exportCalls == 3 && lastExportFmt == bv::ExportFormat::Text && exportNotice == 3);
    click(bvui::reportCopyAi.MW(), bvui::reportCopyAi.MH(), false, false);
    CHECK(exportCalls == 4 && lastExportFmt == bv::ExportFormat::AiClipboard && exportNotice == 4);
    lang = bvui::Lang::Ko;
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    exportReturn = false;
    click(bvui::reportCsv.MW(), bvui::reportCsv.MH(), false, false);
    CHECK(exportNotice == -1);
    draw();
    CHECK(*std::max_element(canvas.pixels.begin(), canvas.pixels.end()) < palette.size());
    click(bvui::reportOpenDir.MW(), bvui::reportOpenDir.MH(), false, false);
    CHECK(folderCalls == 1);
    lang = bvui::Lang::En;
    CHECK(closeOverlays() && !reportOpen);

    // 9. Clip/bounds safety
    canvas.pixels.fill(Void);
    canvas.fill(-2, -3, 3, 4, Bright);
    canvas.fill(width - 1, height - 1, 7, 7, Bright);
    CHECK(canvas.pixels.front() == Bright && canvas.pixels.back() == Bright);
    CHECK(std::count(canvas.pixels.begin(), canvas.pixels.end(), Bright) == 2);
  }
};

int main() {
  bv::Input stream;
  bv::Settings config;
  TestView view(stream, config);
  view.test();
  view.rhythms();
  view.records();
  std::puts("PASS pixels v2");
}

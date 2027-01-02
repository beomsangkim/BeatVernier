#pragma once
#include "Pixels.h"

namespace bvui {
using namespace pixel;

class PixelView : public Editor {
  Color tint(double delta) const {
    if (std::abs(delta) <= settings.pocketMs()) return Pocket;
    if (std::abs(delta) <= settings.alertMs()) return delta < 0 ? Rush : Drag;
    return Alert;
  }

  double avgGreenMs() const { return settings.tolerance == 0 ? 5.0 : settings.tolerance == 2 ? 10.0 : 8.0; }
  double avgAlertMs() const { return settings.tolerance == 0 ? 15.0 : settings.tolerance == 2 ? 25.0 : 20.0; }

  Color sdColor(double sd) const {
    const double green = settings.tolerance == 0 ? 9.0 : settings.tolerance == 2 ? 16.0 : 12.0;
    const double amber = settings.tolerance == 0 ? 16.0 : settings.tolerance == 2 ? 28.0 : 22.0;
    return sd <= green ? Pocket : sd <= amber ? Drag : Alert;
  }

  const char* s(Str id) const { return tr(lang, id); }

  void flatButton(Box rect, const char* label, Color bgCol, Color edgeCol, Color fgCol, int size = 1) {
    canvas.box(rect.L, rect.T, rect.W(), rect.H(), edgeCol, bgCol);
    canvas.center(rect.MW(), rect.MH(), label, fgCol, size);
  }

  void pillOption(Box rect, const char* label, bool selected, bool enabled = true, Color accent = Pocket) {
    const Color bgCol = !enabled ? Base : selected ? PocketBg : Surface;
    const Color edgeCol = !enabled ? Line : selected ? accent : Border;
    const Color fgCol = !enabled ? Border : selected ? accent : Text;
    flatButton(rect, label, bgCol, edgeCol, fgCol, 1);
  }

  void drawStepper(Box rect, const char* label, bool enabled, bool quiet) {
    const Color edge = !enabled ? Line : quiet ? Line : Border;
    const Color btnBg = !enabled ? Base : quiet ? Base : Elevated;
    const Color btnFg = !enabled ? Line : quiet ? Muted : Text;
    const Color lblFg = !enabled ? Muted : quiet ? Text : Bright;
    canvas.box(rect.L, rect.T, rect.W(), rect.H(), edge, Base);
    if (enabled) {
      flatButton({rect.L+1, rect.T+1, rect.L+stepWidth, rect.B-1}, "-", btnBg, edge, btnFg, 2);
      flatButton({rect.R-stepWidth, rect.T+1, rect.R-1, rect.B-1}, "+", btnBg, edge, btnFg, 2);
    }
    canvas.center(rect.MW(), rect.MH(), label, lblFg, 1);
  }

  const char* beatSlotLabel(std::int64_t step) const {
    if (settings.pattern.slots) return bv::slotLabel(settings,step);
    static constexpr const char* qLabels[]{"1", "2", "3", "4"};
    static constexpr const char* eLabels[]{"1", "&", "2", "&", "3", "&", "4", "&"};
    static constexpr const char* sLabels[]{
      "1", "E", "&", "A", "2", "E", "&", "A", "3", "E", "&", "A", "4", "E", "&", "A"
    };
    if (settings.division==3) {
      static constexpr const char* tLabels[]{"1","TRI","LET","2","TRI","LET","3","TRI","LET","4","TRI","LET"};
      return tLabels[(step%12+12)%12];
    }
    if (settings.division == 1) return qLabels[((step % 4) + 4) % 4];
    if (settings.division == 2) return eLabels[((step % 8) + 8) % 8];
    return sLabels[((step % 16) + 16) % 16];
  }

  const char* pocketCue(double avg) const {
    const double g = avgGreenMs();
    const double a = avgAlertMs();
    if (std::abs(avg) <= g) return s(Str::Centered);
    if (avg > g && avg <= a) return s(Str::SlightlyLate);
    if (avg < -g && avg >= -a) return s(Str::SlightlyEarly);
    return avg > a ? s(Str::VeryLate) : s(Str::VeryEarly);
  }

  Color pocketCueColor(double avg) const {
    const double g = avgGreenMs();
    const double a = avgAlertMs();
    if (std::abs(avg) <= g) return Pocket;
    if (std::abs(avg) <= a) return avg > 0 ? Drag : Rush;
    return avg > 0 ? Alert : Rush;
  }

  void header() {
    auto& c = canvas;
    c.fill(0, 0, width, 42, Surface);
    c.fill(0, 41, width, 1, Line);

    // Concept 1: 32x32 Vernier Mascot Bunny (ears lift 1px on beat 1)
    const unsigned active = demo ? unsigned(lastStep/settings.division % 4) + 1 :
      running && !calibrating && (!noStream || settings.mode == Mode::Internal) ? beat : 0;
    const bool earUp = (running || demo) && active == 1;
    c.sprite32(8, 5, earUp ? bunnyBeat : bunnyIdle);

    // Wordmark
    c.text(46, 14, "BEAT", Bright, 2);
    c.text(94, 14, "VERNIER", Pocket, 2);

    if (pluginClick) c.text(47,30,"VST3 1.1",Muted,1);

    // Quiet hardware/status pill (clickable -> Setup)
    const char* pill = demo ? s(Str::DemoBadge) :
      settings.mode == Mode::Host ? "DAW" :
      pluginClick && clickPulse ? (clickPulse==1 ? s(Str::MainOut) : s(Str::AuxOut)) :
      pluginClick && settings.mode==Mode::Internal ?
        (separateClick && !auxReady ? s(Str::NoAux) : s(Str::Internal)) :
      (statusText[0] ? statusText : (usingAsio ? "ASIO" : "WASAPI"));
    flatButton(statusPill,pill,clickPulse ? PocketBg : Base,clickPulse ? Pocket : demo ? Drag : Border,
               clickPulse ? Pocket : demo ? Drag : Muted,1);

    // Clean 4-beat pulse bar (Beat 1 larger & Pocket Mint; Beats 2..4 Rush Blue)
    for (unsigned i = 1; i <= 4; ++i) {
      const bool on = i == active;
      const bool selectable=(isStandalone || pluginClick) && !demo && !calibrating;
      const bool chosen=selectable && (rhythm&(1u<<(i+3)));
      const int bx = beatKeys[i-1].L+2;
      const int bw = (i == 1) ? 24 : 20;
      const int bh = (i == 1) ? 16 : 14;
      const int by = 21 - bh/2;
      const Color fill = on ? (i == 1 ? Pocket : Rush) : (i == 1 ? Line : Elevated);
      const Color edge = chosen ? Pocket : on ? Bright : selectable ? Border : Void;
      const Color fg = on ? Void : chosen ? Pocket : Muted;
      if (chosen) c.fill(bx+2,6,bw-4,3,Pocket);
      c.box(bx, by, bw, bh, edge, fill);
      char num[2]{char('0' + i), '\0'};
      c.center(bx + bw/2, 21, num, fg, 1);
      if (on && !countdown && settings.division>1) {
        const unsigned sub=demo ? unsigned(lastStep%settings.division) : subBeat;
        const int cell=bw/settings.division;
        for (int k=0;k<settings.division;++k)
          c.fill(bx+k*cell,33,cell-1,3,unsigned(k)==sub?Bright:Border);
      }
    }

    if (settings.pattern.slots && !calibrating && !demo) {
      const auto& p=settings.pattern;
      // Show a bar when cycles tile it legibly, otherwise one cycle.
      const bool bar=4%p.beats==0 && p.slots*4/p.beats<=32;
      const int cells=bar ? p.slots*4/p.beats : p.slots;
      const int cycle=bar && active ? (active-1)/p.beats : 0;
      for (int i=0;i<cells;++i) {
        const int x=302+i*112/cells;
        const bool now=running && !countdown && progress.slot && int(progress.slot)+cycle*p.slots==i+1;
        c.fill(x,now?32:34,302+(i+1)*112/cells-x-1,now?6:3,
               now ? (p.plays(i)?Bright:Drag) : p.plays(i)?Pocket:Border);
      }
    }
    // 3 quiet flat header buttons (dim slightly during active play focus mode)
    const bool quiet = running && !setupOpen && !optionsOpen && !calibrating;
    const Color hFg = quiet ? Muted : Text;
    if (pluginClick && !demo && !calibrating && settings.mode!=Mode::Host)
      flatButton(dawShortcut,"DAW",Surface,Border,Text);
    c.center(langBtn.MW(), langBtn.MH(), s(Str::LangToggle), hFg, 1);
    c.center(setupBtn.MW(), setupBtn.MH(), s(Str::Setup), setupOpen ? Pocket : hFg, 1);
    if (isStandalone)
      c.center(fullBtn.MW(), fullBtn.MH(), isFullscreen ? s(Str::ExitFull) : s(Str::Full), isFullscreen ? Rush : hFg, 1);
    else
      c.center(fullBtn.MW(), fullBtn.MH(), uiScale == 2 ? "2X" : "1X", hFg, 1);
  }

  void scope(const Frame& f) {
    auto& c = canvas;
    constexpr int sx = 12, sy = 48, sw = 616, sh = 196;
    c.box(sx, sy, sw, sh, Border, Void);
    c.fill(sx+1, sy+1, sw-2, 34, Surface);
    c.fill(sx+1, sy+35, sw-2, 1, Line);

    // Direction anchors (double-encoded with ◀ / ▶)
    c.text(24, sy+13, s(Str::RushArrow), Rush, 1);
    c.right(sx+sw-12, sy+18, s(Str::DragArrow), Drag, 1);

    if (settings.targetMs && !calibrating && !demo && !settings.pattern.slots) {
      char goal[24];
      std::snprintf(goal,sizeof goal,"TARGET %+d MS",settings.targetMs);
      c.center(173,sy+18,goal,Pocket,1);
    }
    // Single integrated hero readout
    char buf[64];
    const bool hideLive = running && blindMode && !demo && !calibrating;
    if (running && countdown && !demo && !calibrating) {
      std::snprintf(buf,sizeof buf,"%d BPM   %s",settings.bpm,settings.gridName());
      c.center(320,sy+18,buf,Bright,1);
    } else if (hideLive) {
      c.center(320, sy+18, s(Str::BlindTitle), Pocket, 1);
    } else if (f.visible && !f.waiting) {
      const double ms = reading(f.index, 0);
      const Color col = tint(ms);
      const char* tag = std::abs(ms) <= settings.pocketMs() ? s(Str::Pocket) : (ms < 0 ? s(Str::RushShort) : s(Str::DragShort));
      std::snprintf(buf, sizeof buf, "%+.1f MS", ms);
      const int nw = Canvas::measure(buf, 2);
      const int tw = Canvas::measure(tag, 1);
      const int sepW = 12;
      const int startX = 320 - (nw + sepW + tw)/2;
      c.text(startX, sy+11, buf, col, 2);
      c.text(startX + nw + sepW, sy+13, tag, col, 1);
    } else {
      c.center(320, sy+18, demo ? s(Str::DemoData) : message(), demo ? Drag : Bright, 1);
    }

    if (settings.pattern.slots && !demo && !calibrating && !hideLive) {
      std::snprintf(buf,sizeof buf,"%s %u",s(Str::MissNote),progress.miss);
      c.center(126,sy+18,buf,progress.miss ? Drag : Muted,1);
      std::snprintf(buf,sizeof buf,"%s %u",s(Str::ExtraNote),progress.extra);
      c.center(503,sy+18,buf,progress.extra ? Drag : Muted,1);
    }

    // Scope ruler geometry (-50ms .. +50ms centered at x=332 to leave left beat rail)
    constexpr int cx0 = 332;
    constexpr int dx = 54; // pixels per 10 ms -> -50..+50 spans 62..602
    constexpr int py0 = sy + 36;
    constexpr int py1 = sy + 168;
    const int bandW = settings.pocketMs() * dx / 10;
    c.fill(cx0 - bandW, py0, bandW*2 + 1, py1 - py0, PocketBg);
    for (int i = -5; i <= 5; ++i) {
      const int x = cx0 + i*dx;
      if (!i) {
        c.fill(x - 1, py0, 2, py1 - py0 + 3, Pocket);
      } else if (std::abs(i*dx) != bandW) {
        for (int y = py0 + 2; y < py1; y += 5) c.fill(x, y, 1, 2, Line);
      }
      std::snprintf(buf, sizeof buf, i ? "%+d" : "%d", i*10);
      c.center(x, py1 + 14, buf, i ? Muted : Pocket, 1);
    }
    for (int side : {-1, 1}) {
      const int ex = cx0 + side * bandW;
      for (int y = py0 + 2; y < py1; y += 5) c.fill(ex, y, 1, 2, PocketLine);
    }

    // Horizontal row guides & ruler ticks
    for (int r = 0; r < 8; ++r) {
      const int y = py1 - 12 - r*15;
      c.fill(40, y, 578, 1, Surface);
    }
    c.fill(40, py1, 578, 1, Line);
    for (int i = -50; i <= 50; i += 2) {
      const int x = cx0 + i*dx/10;
      c.fill(x, py1 + 1, 1, (i % 10 == 0) ? 5 : (i % 5 == 0) ? 3 : 2, (i % 10 == 0) ? Muted : Line);
    }

    // Plot hits (double-encoded: ◀ Rush, ■ Pocket, ▶ Drag; >alertMs hollow Alert chevron)
    if (!hideLive) {
      for (int i = f.visible - 1; i >= 0; --i) {
        const double ms = reading(f.index, i);
        const int x = cx0 + int(std::lround(std::clamp(ms, -50.0, 50.0) * dx / 10.0));
        const int y = py1 - 12 - int((i + f.phase) * 15);
        if (y < py0 + 6 || y > py1 - 4) continue;
        const Color col = tint(ms);
        const bool isNewest = (i == 0);
        // Beat slot label on left rail
        const std::int64_t st = demo ? (f.index - i) : hitStep[i];
        c.center(26, y, beatSlotLabel(st), isNewest ? Bright : Muted, 1);

        if (std::abs(ms) <= settings.pocketMs()) {
          // Pocket: solid square
          if (isNewest) {
            c.fill(x-7, y-5, 15, 11, Void);
            c.fill(x-5, y-4, 11, 9, col);
            c.fill(x-2, y-1, 5, 3, Void);
            c.fill(x-13, y, 5, 1, col);
            c.fill(x+9, y, 5, 1, col);
          } else {
            c.box(x-4, y-3, 9, 7, Void, col);
          }
        } else {
          const int dir = ms < 0 ? -1 : 1;
          const bool hollow = std::abs(ms) > settings.alertMs();
          c.chevron(x, y, dir, isNewest ? 6 : 4, col, hollow ? col : Void, hollow);
          if (hollow) c.chevron(x, y, dir, isNewest ? 5 : 3, col, col, true);
        }
      }
    }

    // Center overlays inside scope: Blind mode, Calibration, or Idle prompt
    if (running && countdown && !demo && !calibrating) {
      c.box(207,py0+12,226,103,PocketLine,Base);
      c.center(320,py0+28,s(Str::CountIn),Muted,1);
      char digit[]{char('0'+countdown),0};
      c.center(320,py0+67,digit,countdown==1 ? Drag : Pocket,6);
      for (unsigned i=0;i<4;++i)
        c.fill(253+int(i)*35,py0+99,29,4,i<5-countdown ? Pocket : Line);
    } else if (running && display.state==State::Stereo) {
      c.center(320,py0+63,s(Str::Ch2Unavail),Alert,1);
    } else if (hideLive) {
      c.dim(sx+1, py0, sw-2, py1 - py0, Void);
      c.box(198, py0 + 22, 244, 88, PocketLine, Base);
      c.sprite32(304, py0 + 30, beat == 1 ? bunnyBeat : bunnyIdle);
      c.center(320, py0 + 78, s(Str::BlindTitle), Pocket, 1);
      c.center(320, py0 + 96, s(Str::BlindHint), Muted, 1);
    } else if (calibrating && running) {
      c.box(192, py0 + 44, 256, 44, Border, Base);
      for (unsigned i = 0; i < 5; ++i)
        c.fill(236 + i*36, py0 + 62, 26, 8, i < display.phase ? Pocket : Line);
    } else if (waitingForHost()) {
      flatButton(firstShortcut,s(Str::FirstHit),PocketBg,Pocket,Pocket,1);
    } else if (!f.visible) {
      c.box(178, py0 + 48, 284, 30, Line, Base);
      const char* hint = running ? s(Str::HintAwait) : s(Str::HintStart);
      if (calibrating && loopback) {
        if (display.state==State::Measured) {
          std::snprintf(buf,sizeof buf,"%s +%.1f MS",s(Str::LoopbackOk),display.value/10.);
          hint=buf;
        } else hint=s(Str::LoopbackFail);
      }
      if (calibrating && measuringNoise && display.state == State::Unstable)
        hint = s(Str::HintGateUnchanged);
      if (noStream)
        hint = settings.mode == Mode::Internal ? s(Str::HintVisual) : s(Str::HintNoStream);
      c.center(320, py0 + 63, hint, Muted, 1);
    }
  }

  void metrics(const Frame& f) {
    auto& c = canvas;
    char buf[40];
    const bool hideLive = running && blindMode && !demo && !calibrating;
    constexpr int my = 252, mh = 50;

    // Card 1: Session Avg Position
    c.box(12, my, 200, mh, Line, Surface);
    c.text(22, my+8, s(Str::AvgLabel), Muted, 1);
    if (f.totalN && !hideLive) {
      const Color col = pocketCueColor(f.sessionAvg);
      std::snprintf(buf, sizeof buf, "%+.1f ms", f.sessionAvg);
      c.right(202, my+15, buf, col, 1);
      c.text(22, my+29, pocketCue(f.sessionAvg), col, 1);
    } else {
      c.right(202, my+15, "-- ms", Bright, 1);
      c.text(22, my+29, s(Str::WaitingData), Muted, 1);
    }

    // Card 2: Session Steadiness (SD) & In-Pocket Count
    c.box(220, my, 200, mh, Line, Surface);
    c.text(230, my+8, s(Str::SteadyLabel), Muted, 1);
    if (f.totalN && !hideLive) {
      const Color sdCol = sdColor(f.sessionSd);
      std::snprintf(buf, sizeof buf, "±%.1f ms", f.sessionSd);
      c.right(410, my+15, buf, sdCol, 1);
      std::snprintf(buf, sizeof buf, lang == Lang::Ko ? "정박 ±%d  %d/%d" : "POCKET ±%d  %d/%d",
                    settings.pocketMs(), f.totalGood, f.totalN);
      c.text(230, my+29, buf, Text, 1);
    } else {
      c.right(410, my+15, "-- ms", Muted, 1);
      std::snprintf(buf, sizeof buf, lang == Lang::Ko ? "정박 ±%d  0/0" : "POCKET ±%d  0/0",
                    settings.pocketMs());
      c.text(230, my+29, buf, Muted, 1);
    }

    // Card 3: Input Meter + Visible Gate Threshold Marker
    c.box(428, my, 200, mh, Line, Surface);
    const char* mTitle = overflow ? s(Str::HitsLost) : noStream ? s(Str::NoInput) : s(Str::InputLabel);
    if (!isStandalone && running && !demo && !calibrating && !overflow) {
      if (noStream) mTitle=s(Str::NoAudioBlocks);
      else if (display.state==State::Stereo) mTitle=s(Str::NoCh2);
      else if (display.state!=State::Waiting) mTitle=meter ? s(Str::InputLabel) : s(Str::LowSilent);
    }
    c.text(438, my+8, mTitle, overflow || noStream ? Alert : Muted, 1);
    std::snprintf(buf, sizeof buf, "%d dB", settings.gateDb);
    c.right(618, my+15, buf, Drag, 1);

    constexpr int mx = 438, mw = 180;
    for (int i = 0; i < 15; ++i) {
      const int sx = mx + i*12;
      const Color col = i >= meter ? Line : i < 11 ? Pocket : i < 14 ? Drag : Alert;
      c.fill(sx, my+30, 9, 10, col);
    }
    // Gate marker line mapped across -60..-6 dB
    const int gateX = mx + std::clamp((settings.gateDb + 60) * mw / 54, 0, mw - 2);
    c.fill(gateX - 1, my+27, 4, 16, Void);
    c.fill(gateX, my+28, 2, 14, Drag);
  }

  void bottomBar() {
    auto& c = canvas;
    char buf[40];
    c.fill(0, 307, width, 53, Surface);
    c.fill(0, 307, width, 1, Line);

    // Playing Focus Mode: soften secondary controls while running (still clickable!)
    const bool quiet = running && !setupOpen && !optionsOpen && !calibrating;
    const Color secEdge = quiet ? Line : Border;
    const Color secFg = quiet ? Muted : Text;

    // 1. ONLY Contained Primary CTA (Start/Stop or Run/Pause Demo)
    const Color ctaBg = running ? Alert : Pocket;
    const char* ctaLbl = demo ? (running ? s(Str::Pause) : s(Str::RunDemo)) : (running ? s(Str::Stop) : s(Str::Start));
    flatButton(button, ctaLbl, ctaBg, ctaBg, Void, 1);

    // 2. BPM Stepper (always live editable!)
    const bool host = settings.mode == Mode::Host;
    if (!host) std::snprintf(buf, sizeof buf, "%d BPM", settings.bpm);
    else if (running && !calibrating && display.value) std::snprintf(buf, sizeof buf, "%.1f BPM", display.value / 10.0);
    else std::snprintf(buf, sizeof buf, "DAW BPM");
    if (bpmEntry==0) std::snprintf(buf,sizeof buf,"... BPM");
    if (bpmEntry>0) std::snprintf(buf,sizeof buf,"%d. BPM",bpmEntry);
    drawStepper(tempo, buf, !host && !calibrating, quiet);
    if (bpmEntry>=0) c.fill(tempo.L+stepWidth,tempo.B-3,tempo.W()-2*stepWidth,2,Pocket);

    // 3. Grid selector + dedicated Pattern Maker button
    std::snprintf(buf, sizeof buf, "%s %s", s(Str::GridPrefix), settings.gridName());
    const bool hasPattern = settings.pattern.slots != 0 && !demo && !calibrating;
    if (hasPattern) {
      std::snprintf(buf, sizeof buf, "%s 1/4", s(Str::GridPrefix));
      flatButton(grid, buf, Base, Line, Muted);
    } else {
      if (Canvas::measure(buf, 1) > grid.W() - 10)
        std::snprintf(buf, sizeof buf, "%s", settings.gridName());
      flatButton(grid, buf, Base, secEdge, calibrating ? Muted : secFg);
    }
    if (demo || calibrating) {
      flatButton(editPattern, s(Str::PatternBtn), Base, Line, Muted);
    } else if (settings.pattern.slots) {
      const auto& p = settings.pattern;
      std::snprintf(buf, sizeof buf, "%d / %d%s", p.beats, p.slots, p.guide ? " +G" : "");
      flatButton(editPattern, buf, PocketBg, Pocket, Pocket);
    } else {
      flatButton(editPattern, s(Str::PatternBtn), Surface, PocketLine, Pocket);
    }

    // 4. Click level or offset shortcut
    if (isStandalone || pluginClick) {
      static constexpr Str clkStr[4]{Str::ClickOff, Str::ClickLow, Str::ClickMid, Str::ClickHigh};
      const unsigned lvl = std::min(3u, clickLevel);
      if (pluginClick && !demo && !calibrating)
        flatButton(clickBox,lvl ? s(clkStr[lvl]) : s(Str::AddClick),lvl ? PocketBg : Base,
                   Pocket,lvl ? Pocket : Bright,1);
      else flatButton(clickBox,s(clkStr[lvl]),Base,secEdge,lvl==0 ? Muted : secFg,1);
    } else if (settings.mode == Mode::First) {
      flatButton(clickBox, s(Str::FirstHit), Base, Line, Muted, 1);
    } else {
      std::snprintf(buf, sizeof buf, "%s %+.1f", s(Str::OffsetPrefix), settings.offset / 10.0);
      flatButton(clickBox, buf, Base, secEdge, secFg, 1);
    }

    // 5. Options popover button
    const bool optHi = optionsOpen || blindMode;
    flatButton(optionsBtn, s(Str::Options), optionsOpen ? Elevated : Base,
               optHi ? PocketLine : secEdge, optHi ? Pocket : secFg, 1);
  }

  void drawPattern() {
    if (!patternOpen) return;
    auto& c=canvas;
    c.dim(0,42,width,height-42,Void);
    c.box(patternPanel.L,patternPanel.T,patternPanel.W(),patternPanel.H(),Border,Base);
    c.fill(patternPanel.L+1,patternPanel.T+1,patternPanel.W()-2,26,Surface);
    c.fill(patternPanel.L+1,patternPanel.T+27,patternPanel.W()-2,1,Line);
    c.text(46,52,s(Str::PatternTitle),Bright,1);
    char buf[80];
    const int bpm=previewTempo();
    std::snprintf(buf,sizeof buf,"%d BPM",bpm);
    c.right(548,58,buf,Muted,1);
    flatButton(patternClose,s(Str::Close),Base,Border,Text);

    // Row 1: Builder controls (beats, steps, smart ALL, guide)
    std::snprintf(buf,sizeof buf,"%d %s",draft.beats,s(Str::Lengths));
    drawStepper(phraseLength,buf,true,false);
    std::snprintf(buf,sizeof buf,"%d %s",draft.slots,s(Str::Slices));
    drawStepper(phraseSteps,buf,true,false);
    pillOption(allNotes,s(Str::RestoreAll),draft.mask==bv::Pattern::all(draft.slots));
    std::snprintf(buf,sizeof buf,"%s %s",s(Str::GuideTone),s(draft.guide?Str::On:Str::Off));
    pillOption(guideBtn,buf,draft.guide);

    // Row 2: Hero interactive step sequencer tray
    c.box(46,114,548,76,Border,Void);
    c.text(54,119,s(Str::PatternTip),Muted,1);
    const int activeCount=std::popcount(draft.mask);
    std::snprintf(buf,sizeof buf,"%d / %d",activeCount,draft.slots);
    c.right(586,125,buf,activeCount>0 ? Pocket : Drag,1);
    for (int i=0;i<draft.beats;++i) c.fill(54+i*532/draft.beats,135,2,6,Rush);
    for (int i=0;i<draft.slots;++i) {
      const auto r=cellBox(i,draft.slots);
      const bool on=draft.plays(i);
      const bool now=previewing && previewCell==i;
      c.box(r.L,r.T,r.W(),r.H(),
            now ? (on ? Bright : Drag) : (on ? PocketLine : Line),
            now ? (on ? PocketBg : Elevated) : (on ? PocketBg : Surface));
      if (on || now)
        c.fill(r.L+2,r.T+2,std::max(1,r.W()-4),3,now ? (on ? Bright : Drag) : Pocket);
      if (draft.slots<=16) {
        if (on) {
          std::snprintf(buf,sizeof buf,"%d",i+1);
          c.center(r.MW(),r.MH()+2,buf,Bright,1);
        } else {
          c.fill(r.MW()-3,r.MH()+1,6,2,now ? Drag : Muted);
        }
      } else {
        c.fill(r.MW()-(on?3:2),r.MH()-(on?2:0),on?6:4,on?6:2,
               now ? (on ? Bright : Drag) : (on ? Pocket : Muted));
      }
    }

    // Row 3a: Quiet examples shelf
    c.text(46,205,s(Str::PatternExamples),Muted,1);
    const char* names[]{s(Str::OneTriplet),s(Str::TwoTriplet),s(Str::FiveNotes),"3 + 3 + 2"};
    for (int i=0;i<4;++i) {
      const auto& p=presets[i];
      const bool match=draft.beats==p.beats && draft.slots==p.slots && draft.mask==p.mask;
      flatButton(phrases[i],names[i],match ? PocketBg : Base,match ? PocketLine : Line,
                 match ? Pocket : Muted,1);
    }

    // Row 3b: Saved local slots
    std::snprintf(buf,sizeof buf,"%s %d",s(Str::StepSlot),bank);
    drawStepper(bankSlot,buf,true,true);
    flatButton(bankSave,s(Str::SaveSlot),Base,draft.valid() ? Border : Line,
               draft.valid() ? Text : Border,1);
    flatButton(bankLoad,s(Str::LoadSlot),Base,Border,Text,1);
    if (patternNotice!=Str::Count)
      c.center(493,243,s(patternNotice),
               patternNotice==Str::LoadedSlot || patternNotice==Str::SavedSlot ? Pocket : Drag,1);

    // Row 4: Action footer
    pillOption(audition,s(previewing ? Str::Stop : running ? Str::StopPreview : Str::Audition),previewing,
               previewing || (!running && draft.valid()),Rush);
    const bool hasCustom=settings.pattern.slots!=0;
    flatButton(freePlay,s(Str::FreeGrid),Base,!previewing && hasCustom ? Border : Line,
               previewing ? Border : hasCustom ? Text : Muted,1);
    flatButton(applyPattern,s(Str::ApplyPattern),draft.valid()&&!previewing?Pocket:Muted,
               draft.valid()&&!previewing?Pocket:Line,Void,1);
  }

  void drawPopover() {
    if (!optionsOpen) return;
    auto& c = canvas;
    c.box(popoverBox.L, popoverBox.T, popoverBox.W(), popoverBox.H(), Border, Base);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%s: %s", s(Str::BlindOpt), blindMode ? s(Str::On) : s(Str::Off));
    pillOption(optBlind, buf, blindMode, true, Rush);
    if (demo)
      pillOption(optReport, smooth ? s(Str::SmoothOpt) : s(Str::EcoOpt), smooth, true, Pocket);
    else
      pillOption(optReport, s(Str::ReportOpt), false, hasSessionData(), Pocket);
    pillOption(optDemo, demo ? s(Str::LiveOpt) : s(Str::DemoOpt), demo, true, Drag);
  }

  void drawSetupDrawer() {
    if (!setupOpen) return;
    auto& c = canvas;
    c.dim(0, 42, width, height - 42, Void);
    c.box(drawerBox.L, drawerBox.T, drawerBox.W(), drawerBox.H(), Border, Base);

    // Header
    c.fill(drawerBox.L+1, drawerBox.T+1, drawerBox.W()-2, 27, Surface);
    c.fill(drawerBox.L+1, drawerBox.T+28, drawerBox.W()-2, 1, Line);
    c.text(drawerBox.L+12, drawerBox.T+8, s(Str::Setup), Bright, 1);
    flatButton(drawerClose, s(Str::Close), Elevated, Border, Bright, 1);

    // Setup tabs
    const Box tabs[4]{tabAudio, tabSync, tabView, tabRhythm};
    const Str tabLbls[3]{Str::TabAudio, Str::TabSync, Str::TabView};
    for (int i = 0; i < ((isStandalone || pluginClick) ? 4 : 3); ++i) {
      const bool act = (setupTab == i);
      c.fill(tabs[i].L, tabs[i].T, tabs[i].W(), tabs[i].H(), act ? Base : Surface);
      c.fill(tabs[i].L, tabs[i].B - 2, tabs[i].W(), act ? 2 : 1, act ? Pocket : Line);
      c.center(tabs[i].MW(), tabs[i].MH(), i==3 ? s(Str::TabRhythm) : s(tabLbls[i]), act ? Pocket : Muted, 1);
    }

    char buf[48];
    if (setupTab == 0) {
      // Tab 0: Audio
      c.text(256, 108, s(Str::InputType), Muted, 1);
      pillOption(inDi, s(Str::Di), !settings.mic);
      pillOption(inMic, s(Str::Mic), settings.mic);

      c.text(256, 158, s(Str::Monitor), Muted, 1);
      const char* monLbl[4]{s(Str::MonOff), "1", "2", s(Str::MonBoth)};
      const bool monEn = isStandalone && !settings.mic;
      for (unsigned i = 0; i < 4; ++i)
        pillOption(monBtns[i], monLbl[i], monitorMask == i, monEn);

      c.text(256, 208, s(Str::Driver), Muted, 1);
      if (isStandalone) {
#ifdef __APPLE__
        flatButton(drvBtn,s(Str::CoreAudioReload),PocketBg,Pocket,Pocket,1);
#else
        flatButton(drvBtn, usingAsio ? driverText : "WASAPI", PocketBg, usingAsio ? Pocket : Border,
                   usingAsio ? Pocket : Text, 1);
        c.text(605,232,"V",Muted,1);
#endif
      } else {
        flatButton(drvBtn, s(Str::DawAudioNote), Surface, Line, Drag, 1);
      }

      c.text(256, 258, s(Str::Buffer), Muted, 1);
      if (activeFrames) {
        char actual[32]{};
        std::snprintf(actual,sizeof actual,"%u SAMPLES",activeFrames);
        c.text(480,258,actual,Pocket,1);
      }
#ifdef __APPLE__
      c.text(256,284,s(Str::SysBuffer),Text,1);
#else
      const char* bufLbl[5]{s(Str::DrvDefault), "32", "64", "128", "256"};
      for (unsigned i = 0; i < 5; ++i)
        pillOption(bufBtns[i], bufLbl[i], bufferChoice == i, isStandalone && usingAsio);

#endif
      c.text(256,322,display.state==State::Stereo ? s(Str::NeedCh2) : s(Str::Analysis),Muted,1);
      const char* labels[]{s(Str::AnalysisBoth),s(Str::AnalysisCh1),s(Str::AnalysisCh2)};
      for (unsigned i=0;i<3;++i)
        pillOption(analysisBtns[i],labels[i],settings.analysis==i,!calibrating);
      return;
    }
    if (setupTab==3) {
      c.text(256,108,s(Str::ClickPattern),Muted,1);
      if (rhythm>>4) c.right(622,114,s(Str::BeatsAbove),Pocket,1);
      const char* labels[]{s(Str::FollowGrid),"1/4","1/8","1/16","1/8T","SWING"};
      for (unsigned i=0;i<6;++i) pillOption(patterns[i],labels[i],!(rhythm>>4) && (rhythm&7)==patternCodes[i],!calibrating);
      std::snprintf(buf,sizeof buf,"SWING %d%%",settings.swingIndex+54);
      pillOption(swingAdjust,settings.swingIndex ? buf : "SWING 2:1",settings.swingIndex!=0,!calibrating);
      std::snprintf(buf,sizeof buf,"TARGET %+d MS",settings.targetMs);
      pillOption(targetAdjust,buf,settings.targetMs!=0,!calibrating);
      for (auto box : {swingAdjust,targetAdjust}) {
        c.center(box.L+14,box.MH(),"-",Bright,1);
        c.center(box.R-14,box.MH(),"+",Bright,1);
      }
      pillOption(gapBtn,s(Str::GapBtn),rhythm&8,!calibrating);
      const unsigned selMask = rhythm >> 4;
      pillOption(beatPresets[0], s(Str::Backbeat24), selMask == 10u, !calibrating);
      pillOption(beatPresets[1], s(Str::Beat1Only), selMask == 1u, !calibrating);
      pillOption(beatPresets[2], s(Str::AllBeats), selMask == 0u, !calibrating);
      if (pluginClick) {
        c.text(256,285,separateClick && !auxReady ? s(Str::AuxInactive) :
               s(Str::ClickOutput),separateClick && !auxReady ? Drag : Muted,1);
        pillOption(routeMain,s(Str::RouteMain),!separateClick,!calibrating);
        pillOption(routeAux,s(Str::RouteAux),separateClick,!calibrating);
      } else {
        std::snprintf(buf,sizeof buf,"%s: %s",s(Str::ScoringGrid),settings.gridName());
        c.text(256,288,buf,Pocket,1);
        c.right(622,294,!clickLevel ? s(Str::ClickOff) : s(Str::TipBeatsAbove),!clickLevel ? Drag : Muted,1);
      }
      return;
    }

    if (setupTab == 1) {
      // Tab 1: Gate & Sync
      c.text(256, 108, s(Str::RefMode), Muted, 1);
      const Str modeLbl[3]{Str::FirstHit, Str::Internal, Str::Daw};
      for (int i = 0; i < options; ++i) {
        const int x0 = reference.L + reference.W() * i / options;
        const int x1 = reference.L + reference.W() * (i + 1) / options - (i + 1 < options ? 4 : 0);
        pillOption({x0, reference.T, x1, reference.B}, s(modeLbl[i]), settings.mode == Mode(i));
      }

      c.text(256, 158, s(Str::Gate), Muted, 1);
      std::snprintf(buf, sizeof buf, "%d dB", settings.gateDb);
      drawStepper(gate, buf, !calibrating, false);
      pillOption(autoGate, s(Str::AutoMeasure), calibrating && measuringNoise && running,
                 settings.mic && !running && !demo, Rush);

      c.text(256, 208, s(Str::Delay), Muted, 1);
      const bool delayEn = (settings.mode != Mode::First) && !calibrating;
      std::snprintf(buf, sizeof buf, "%+.1f ms", effectiveDelay() / 10.0);
      drawStepper(delay, buf, delayEn, false);

#ifndef __APPLE__
      if (asioDelayTenths >= 0)
        std::snprintf(buf, sizeof buf, "%s +%.1f", s(Str::ApplyAsio), asioDelayTenths / 10.0);
      else
        std::snprintf(buf, sizeof buf, "%s", s(Str::AsioNA));
      pillOption(asioDelayBtn, buf, false, delayEn && asioDelayTenths >= 0, Pocket);
      if (usingAsio) pillOption(autoDelayBtn,asioDelayTenths<0 ? s(Str::AutoNoData) :
        s(Str::AutoAsio),settings.autoDelay,delayEn);
#endif
      if (usingAsio || coreAudio)
        pillOption(loopBtn,settings.mic || !settings.analysis ? s(Str::LoopPickCh) : s(Str::LoopbackBtn),
                   loopback && running,delayEn && !settings.mic && settings.analysis && !running && !demo);
      pillOption(measure, s(Str::MeasureDelay), calibrating && !measuringNoise && running,
                 delayEn && !running && !demo, Rush);
      return;
    }

    // Tab 2: View & Tools
    c.text(256, 108, s(Str::Language), Muted, 1);
    pillOption(langKoBtn, s(Str::LangKoName), lang == Lang::Ko);
    pillOption(langEnBtn, "ENGLISH", lang == Lang::En);

    c.text(256, 158, s(Str::ScreenSize), Muted, 1);
    pillOption(sizeBtns[0], "1X", !isFullscreen && uiScale == 1);
    pillOption(sizeBtns[1], "2X", !isFullscreen && uiScale == 2);
    pillOption(sizeBtns[2], s(Str::Full), isFullscreen, isStandalone, Rush);

    c.text(256, 208, s(Str::Tools), Muted, 1);
    pillOption(toolDemoBtn, demo ? s(Str::LiveOpt) : s(Str::DemoOpt), demo, true, Drag);
    if (isStandalone) {
      flatButton(toolMarkBtn, s(Str::MarkF8), Surface, Border, Text, 1);
      flatButton(toolLogsBtn, s(Str::LogsF9), Surface, Border, Text, 1);
    }

    c.text(256, 300, s(Str::ToleranceLabel), Muted, 1);
    pillOption(tolBtns[0], s(Str::TolEasy), settings.tolerance == 2);
    pillOption(tolBtns[1], s(Str::TolNormal), settings.tolerance == 1);
    pillOption(tolBtns[2], s(Str::TolTight), settings.tolerance == 0);
  }

  void drawReport() {
    if (!reportOpen) return;
    auto& c = canvas;
    c.dim(0, 42, width, height - 42, Void);
    c.box(reportBox.L, reportBox.T, reportBox.W(), reportBox.H(), Pocket, Base);
    c.fill(reportBox.L+1, reportBox.T+1, reportBox.W()-2, 29, Surface);
    c.fill(reportBox.L+1, reportBox.T+30, reportBox.W()-2, 1, Line);
    c.text(reportBox.L+14, reportBox.T+9, s(Str::ReportTitle), Pocket, 1);
    if (exportHasFolder)
      flatButton(reportOpenDir, s(Str::ExportFolder), Elevated, Border, Text, 1);
    if (exportNotice != 0) {
      static constexpr Str notices[4]{Str::SavedCsv, Str::SavedMd, Str::SavedTxt, Str::CopiedAi};
      const char* msg = (exportNotice >= 1 && exportNotice <= 4) ? s(notices[exportNotice - 1]) : s(Str::ExportFail);
      c.right(exportHasFolder ? 442 : 520, reportBox.T + 15, msg, exportNotice < 0 ? Alert : Pocket, 1);
    }
    flatButton(reportClose, s(Str::Close), Elevated, Border, Bright, 1);

    const double avg = totalCount ? totalSum / totalCount : 0.0;
    const double var = totalCount ? std::max(0.0, totalSumSq / totalCount - avg * avg) : 0.0;
    const double sd = std::sqrt(var);
    const int pct = totalCount ? (totalGood * 100 / totalCount) : 0;

    char buf[32];
    const Box kpis[4]{
      {88, 96, 200, 144}, {206, 96, 318, 144}, {324, 96, 436, 144}, {442, 96, 552, 144}
    };
    const Str lbls[4]{Str::RepHits, Str::RepAvg, Str::RepSteady, Str::RepPocket};
    Color valsCol[4]{Bright, tint(avg), sdColor(sd), Pocket};
    for (int i = 0; i < 4; ++i) {
      c.box(kpis[i].L, kpis[i].T, kpis[i].W(), kpis[i].H(), Line, Surface);
      c.center(kpis[i].MW(), kpis[i].T + 14, s(lbls[i]), Muted, 1);
      if (i == 0) std::snprintf(buf, sizeof buf, "%d", totalCount);
      else if (i == 1) std::snprintf(buf, sizeof buf, totalCount ? "%+.1f" : "--", avg);
      else if (i == 2) std::snprintf(buf, sizeof buf, totalCount ? "±%.1f" : "--", sd);
      else std::snprintf(buf, sizeof buf, "%d%%", pct);
      c.center(kpis[i].MW(), kpis[i].T + 33, buf, valsCol[i], 1);
    }

    // 4-beat average bar chart (-25 .. +25 ms)
    c.box(88, 152, 464, 106, Line, Surface);
    c.text(100, 160, s(Str::RepByBeat), Text, 1);
    if (settings.pattern.slots) {
      char summary[64];
      std::snprintf(summary,sizeof summary,"%s %u   %s %u",s(Str::MissNote),progress.miss,s(Str::ExtraNote),progress.extra);
      c.right(540,166,summary,Drag,1);
    }
    constexpr int midX = 320, halfW = 140;
    for (int b = 0; b < 4; ++b) {
      const int ry = 182 + b * 18;
      char bl[2]{char('1' + b), '\0'};
      c.center(112, ry + 6, bl, Text, 1);
      c.box(midX - halfW, ry, halfW * 2, 12, Line, Void);
      c.fill(midX, ry + 1, 1, 10, Pocket);
      if (beatCount[b] > 0) {
        const double ba = beatSum[b] / beatCount[b];
        const double cl = std::clamp(ba, -25.0, 25.0);
        const int bw = std::max(3, int(std::lround(std::abs(cl) * halfW / 25.0)));
        const int bx = cl >= 0 ? midX : midX - bw;
        c.fill(bx, ry + 2, bw, 8, tint(ba));
        std::snprintf(buf, sizeof buf, "%+.1f", ba);
        c.right(542, ry + 6, buf, tint(ba), 1);
      } else {
        c.right(542, ry + 6, "--", Muted, 1);
      }
    }

    const bool canExp = exportSupported && hasSessionData();
    pillOption(reportCsv, "CSV", exportNotice == 1, canExp, Pocket);
    pillOption(reportMd, "MD", exportNotice == 2, canExp, Pocket);
    pillOption(reportTxt, "TXT", exportNotice == 3, canExp, Pocket);
    pillOption(reportCopyAi, s(Str::CopyAi), exportNotice == 4, canExp, Rush);
    flatButton(reportRetry, s(Str::Retry), Pocket, Pocket, Void, 1);
  }

protected:
  bool audibleClick = false;
  Canvas canvas;
  PixelView(bv::Input& stream, bv::Settings& config) : Editor(stream, config) {}
  void draw() {
    const auto frame = snapshot();
    canvas.pixels.fill(Base);
    header();
    scope(frame);
    metrics(frame);
    bottomBar();
    drawPopover();
    drawSetupDrawer();
    drawReport();
    drawPattern();
  }
};
} // namespace bvui

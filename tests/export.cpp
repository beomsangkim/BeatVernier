#include "Export.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #cond); std::exit(1); } } while (0)

static bool contains(const std::string& hay, const std::string& needle) {
  return hay.find(needle) != std::string::npos;
}

int main() {
  using namespace bv;

  {
    ExportSession phrase;
    phrase.settings.pattern={2,3,5,true};
    phrase.misses=2; phrase.extras=1;
    phrase.hits={{0,0,0},{2,4,.666},{3,-6,1}};
    const auto st=computeStats(phrase);
    CHECK(st.beatCount[0]==1 && st.beatCount[1]==1 && st.beatCount[2]==1);
    CHECK(contains(formatCsv(phrase),"X-X") && contains(formatCsv(phrase),"extra,1"));
    CHECK(contains(formatMarkdown(phrase),"MISS 2") && contains(formatMarkdown(phrase),"EXTRA 1"));
  }
  // 1. Empty session safety
  {
    ExportSession empty;
    empty.korean = true;
    const auto st = computeStats(empty);
    CHECK(st.count == 0 && st.worstIndices.empty() && !st.hasDrift);
    CHECK(formatCsv(empty).rfind("\xEF\xBB\xBF", 0) == 0);
    CHECK(contains(formatMarkdown(empty), "기록된 타점이 없습니다"));
    CHECK(contains(formatText(empty), "기록된 타점이 없습니다"));
    empty.korean = false;
    CHECK(contains(formatMarkdown(empty), "No scored hits"));
  }

  // 2. Filename sanitization
  {
    ExportSession s;
    s.settings.bpm = 120;
    s.settings.setGrid(4); // 1/16
    CHECK(makeFilename("20261227-224510", s, ExportFormat::Csv) == "BeatVernier_20261227-224510_120bpm_1-16.csv");
    CHECK(makeFilename("20261227-224510", s, ExportFormat::Markdown) == "BeatVernier_20261227-224510_120bpm_1-16.md");
    CHECK(makeFilename("20261227-224510", s, ExportFormat::Text) == "BeatVernier_20261227-224510_120bpm_1-16.txt");
    s.settings.setGrid(Settings::swingCode);
    s.actualBpm = 98.4;
    CHECK(makeFilename("stamp", s, ExportFormat::Markdown) == "BeatVernier_stamp_98bpm_SWING.md");
  }

  // 3. Detailed statistics incl. negative step, on-beat vs off-beat, drift, outliers
  {
    ExportSession s;
    s.timestamp = "2026-12-27 22:45:10";
    s.hostLabel = "Windows Standalone (ASIO 64)";
    s.korean = true;
    s.settings.bpm = 120;
    s.settings.setGrid(2); // 1/8 (2 steps/beat)
    s.settings.mode = Mode::Internal;
    s.settings.gateDb = -36;
    s.effectiveOffsetTenths = 79;
    s.sampleRate = 48000;
    s.clickLevel = 1;
    s.rhythm = (10u << 4) | 8u; // 2+4 backbeat + GAP
    s.hits = {
      {-1, -2.0, 0.02}, // negative step -> bar 0, beat 4, off-beat
      {0,  0.0, 0.25}, // beat 1 on-beat
      {1,  4.0, 0.50}, // beat 1 off-beat
      {2, -18.0, 0.75}, // beat 2 on-beat (rush)
      {3, 18.0, 1.00}, // beat 2 off-beat (drag)
      {4, 32.0, 1.25}, // beat 3 on-beat (alert >30)
      {5, -34.0, 1.50}, // beat 3 off-beat (alert <-30)
      {6,  12.0, 1.75}, // beat 4 on-beat (pocket under Normal ±15)
    };
    const auto st = computeStats(s);
    CHECK(st.count == 8);
    CHECK(st.pocketMs == 15 && st.alertMs == 30);
    CHECK(std::abs(st.avgMs - 1.5) < 1e-9);
    CHECK(std::abs(st.medianMs - 2.0) < 1e-9);
    CHECK(st.tightCount == 3);  // -2, 0, 4
    CHECK(st.pocketCount == 4); // -2, 0, 4, 12
    CHECK(st.rushCount == 2);   // -18, -34
    CHECK(st.dragCount == 2);   // 18, 32
    CHECK(st.alertCount == 2);  // 32, -34
    CHECK(st.bucket[0] == 1 && st.bucket[1] == 1 && st.bucket[2] == 4 && st.bucket[3] == 1 && st.bucket[4] == 1);
    CHECK(st.beatCount[0] == 2 && st.beatCount[1] == 2 && st.beatCount[2] == 2 && st.beatCount[3] == 2);
    CHECK(std::abs(st.beatAvg[0] - 2.0) < 1e-9);
    CHECK(std::abs(st.beatAvg[1] - 0.0) < 1e-9);
    CHECK(std::abs(st.beatAvg[2] - (-1.0)) < 1e-9);
    CHECK(std::abs(st.beatAvg[3] - 5.0) < 1e-9);
    CHECK(st.onBeatCount == 4 && st.offBeatCount == 4);
    CHECK(std::abs(st.onBeatAvg - 6.5) < 1e-9);
    CHECK(std::abs(st.offBeatAvg - (-3.5)) < 1e-9);
    CHECK(st.hasDrift);
    CHECK(std::abs(st.firstAvg - (-4.0)) < 1e-9);
    CHECK(std::abs(st.secondAvg - 7.0) < 1e-9);
    CHECK(std::abs(st.driftMs - 11.0) < 1e-9);
    CHECK(st.worstIndices.size() == 5);
    CHECK(st.worstIndices[0] == 6 && st.worstIndices[1] == 5); // -34, +32

    // Check KO CSV (BOM + CRLF + headers + rows)
    const std::string csvKo = formatCsv(s);
    CHECK(csvKo.rfind("\xEF\xBB\xBF", 0) == 0);
    CHECK(contains(csvKo, "\r\n"));
    CHECK(contains(csvKo, "pocket_ms,15"));
    CHECK(contains(csvKo, "정박 비율(+-15ms),50.0%"));
    CHECK(contains(csvKo, "번호,시간(초),마디,박,위치,스텝,오차(ms),판정"));
    CHECK(contains(csvKo, "\"선택 박: 2,4 + 묵음 마디(3+1)\""));
    CHECK(rhythmSummary(4u | 8u, true) == "2·4 백비트 + 묵음 마디(3+1)");
    CHECK(contains(csvKo, "1,0.020,0,4,&,-1,-2.00,칼박"));
    CHECK(contains(csvKo, "7,1.500,1,3,&,5,-34.00,많이 빠름"));
    CHECK(contains(csvKo, "8,1.750,1,4,4,6,+12.00,정박"));

    // Check KO Markdown / Text / AI Prompt
    const std::string mdKo = formatMarkdown(s);
    CHECK(contains(mdKo, "# BeatVernier 연습 리포트"));
    CHECK(contains(mdKo, "판정 ±15 ms"));
    CHECK(contains(mdKo, "-15 .. +15 ms"));
    CHECK(contains(mdKo, "## 정박 vs 엇박"));
    CHECK(contains(mdKo, "## 전반부 vs 후반부"));
    CHECK(contains(mdKo, "## 가장 크게 벗어난 타점 Top 5"));
    CHECK(contains(mdKo, "## AI 리듬 코칭 질문"));

    const std::string txtKo = formatText(s);
    CHECK(contains(txtKo, "[AI 베이스 리듬 코칭 요청]"));
    CHECK(contains(txtKo, "[정박 vs 엇박]"));
    CHECK(contains(txtKo, "정박(±15ms): 4 (50.0%)"));

    const std::string aiKo = formatAiPrompt(s);
    CHECK(contains(aiKo, "전문 베이스 리듬 코치"));
    CHECK(!contains(aiKo, "## AI 리듬 코칭 질문")); // no duplicate trailing prompt block

    // Check EN outputs
    s.korean = false;
    CHECK(contains(formatCsv(s), "pocket_15ms_pct,50.0%"));
    CHECK(contains(formatCsv(s), "hit_no,time_sec,bar,beat,slot,step,delta_ms,verdict"));
    CHECK(contains(formatMarkdown(s), "# BeatVernier Practice Report"));
    CHECK(contains(formatMarkdown(s), "Band ±15 ms"));
    CHECK(contains(formatMarkdown(s), "## AI Coaching Prompt"));
    CHECK(contains(formatText(s), "[AI Bass Timing Coaching Request]"));
    CHECK(contains(formatAiPrompt(s), "bass rhythm coach"));

    // Verify Tight (0: ±10 / >25) and Easy (2: ±20 / >40) presets
    s.korean = true;
    s.settings.tolerance = 0;
    const auto tightSt = computeStats(s);
    CHECK(tightSt.pocketMs == 10 && tightSt.alertMs == 25);
    CHECK(tightSt.pocketCount == 3 && tightSt.alertCount == 2); // 12 is drag under Tight
    CHECK(contains(formatCsv(s), "pocket_ms,10"));
    CHECK(contains(formatCsv(s), "8,1.750,1,4,4,6,+12.00,늦음"));
    CHECK(contains(formatMarkdown(s), "-10 .. +10 ms"));

    s.settings.tolerance = 2;
    const auto easySt = computeStats(s);
    CHECK(easySt.pocketMs == 20 && easySt.alertMs == 40);
    CHECK(easySt.pocketCount == 6 && easySt.alertCount == 0); // -18, 18, 12 all pocket; ±32/34 not alert
    CHECK(contains(formatCsv(s), "pocket_ms,20"));
    CHECK(contains(formatCsv(s), "7,1.500,1,3,&,5,-34.00,빠름"));
    CHECK(contains(formatMarkdown(s), "-20 .. +20 ms"));
  }

  // 4. Compact bar summary mode (>120 hits)
  {
    ExportSession big;
    big.korean = true;
    big.settings.bpm = 120;
    big.settings.setGrid(1);
    for (int i = 0; i < 140; ++i) {
      big.hits.push_back({i, (i % 5 - 2) * 3.0, i * 0.5});
    }
    const std::string md = formatMarkdown(big);
    CHECK(contains(md, "마디별 요약"));
    CHECK(contains(md, "### 처음 30타"));
    CHECK(contains(md, "### 마지막 30타"));
    const std::string txt = formatText(big);
    CHECK(contains(txt, "120타 초과"));
    const std::string csv = formatCsv(big);
    CHECK(contains(csv, "140,69.500,35,4,4,139,+6.00"));
  }

  // Ties retain recording order, even when more than five values tie.
  ExportSession tied;
  for (int i=0;i<10;++i) tied.hits.push_back({i,i%2 ? -10. : 10.});
  auto st=computeStats(tied);
  CHECK(st.p90AbsMs==10 && st.medianMs==0 && st.worstIndices.size()==5);
  for (unsigned i=0;i<5;++i) CHECK(st.worstIndices[i]==i);

  // Pattern session with zero scored hits but non-zero MISS/EXTRA must export cleanly.
  {
    ExportSession emptyPat;
    emptyPat.korean = false;
    emptyPat.settings.bpm = 120;
    emptyPat.settings.pattern = {2, 3, 7, false};
    emptyPat.misses = 3;
    emptyPat.extras = 1;
    const std::string csv = formatCsv(emptyPat);
    const std::string md = formatMarkdown(emptyPat);
    const std::string txt = formatText(emptyPat);
    CHECK(contains(csv, "miss,3") && contains(csv, "extra,1") && !contains(csv, "nan"));
    CHECK(contains(md, "MISS 3") && contains(md, "EXTRA 1") && contains(md, "No scored hits recorded.") && !contains(md, "nan"));
    CHECK(contains(txt, "MISS 3") && contains(txt, "EXTRA 1") && contains(txt, "No scored hits recorded.") && !contains(txt, "nan"));
  }
  std::puts("PASS export");
  return 0;
}

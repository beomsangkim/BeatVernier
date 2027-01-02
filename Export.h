#pragma once

#include "Reference.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#ifndef BV_VERSION
#define BV_VERSION "1.1"
#endif

namespace bv {

enum class ExportFormat : std::uint8_t { Csv, Markdown, Text, AiClipboard };

struct ExportHit {
  std::int64_t step = 0;
  double deltaMs = 0.0;
  double timeSec = 0.0;
  unsigned segment=1;
};

struct ExportSession {
  std::string timestamp;
  std::string hostLabel;
  std::string version = BV_VERSION;
  bool korean = true;
  Settings settings{};
  unsigned rhythm = 0;
  unsigned clickLevel = 0;
  int effectiveOffsetTenths = 0;
  int sampleRate = 0;
  double actualBpm = 0.0;
  bool blindMode = false;
  bool overflow = false;
  std::vector<ExportHit> hits;
  unsigned misses=0, extras=0;
};

struct ExportStats {
  int count = 0;
  double avgMs = 0.0;
  double sdMs = 0.0;
  double medianMs = 0.0;
  double p90AbsMs = 0.0;
  double minMs = 0.0;
  double maxMs = 0.0;
  int pocketMs = 15;
  int alertMs = 30;
  int tightCount = 0;  // |delta| <= 5 ms
  int pocketCount = 0; // |delta| <= pocketMs
  int rushCount = 0;   // delta < -pocketMs
  int dragCount = 0;   // delta > +pocketMs
  int alertCount = 0;  // |delta| > alertMs
  // <-alert, -alert..-pocket, -pocket..+pocket, +pocket..+alert, >+alert
  std::array<int, 5> bucket{};
  std::array<int, 4> beatCount{};
  std::array<double, 4> beatAvg{};
  std::array<double, 4> beatSd{};
  std::array<int, 4> beatPocket{};
  int onBeatCount = 0;
  double onBeatAvg = 0.0;
  double onBeatSd = 0.0;
  int offBeatCount = 0;
  double offBeatAvg = 0.0;
  double offBeatSd = 0.0;
  bool hasDrift = false;
  double firstAvg = 0.0;
  double firstSd = 0.0;
  double secondAvg = 0.0;
  double secondSd = 0.0;
  double driftMs = 0.0;
  std::vector<std::size_t> worstIndices;
};

namespace detail {

inline std::int64_t floorDiv(std::int64_t a, std::int64_t b) {
  std::int64_t q = a / b;
  std::int64_t r = a % b;
  if (r < 0) --q;
  return q;
}

inline int floorMod(std::int64_t a, int m) {
  const int r = int(a % m);
  return r < 0 ? r + m : r;
}

inline std::string fmt(const char* pattern, ...) {
  char buf[512];
  va_list args;
  va_start(args, pattern);
  const int n = std::vsnprintf(buf, sizeof buf, pattern, args);
  va_end(args);
  if (n <= 0) return {};
  return std::string(buf, std::min<std::size_t>(static_cast<std::size_t>(n), sizeof(buf) - 1));
}

inline std::string csvCell(const std::string& raw) {
  bool quote = false;
  for (char c : raw) {
    if (c == ',' || c == '"' || c == '\r' || c == '\n') {
      quote = true;
      break;
    }
  }
  if (!quote) return raw;
  std::string out;
  out.reserve(raw.size() + 2);
  out.push_back('"');
  for (char c : raw) {
    if (c == '"') out.push_back('"');
    out.push_back(c);
  }
  out.push_back('"');
  return out;
}

inline void appendCsvRow(std::string& out, std::initializer_list<std::string> cols) {
  for (auto it=cols.begin();it!=cols.end();++it) {
    if (it!=cols.begin()) out.push_back(',');
    out += csvCell(*it);
  }
  out += "\r\n";
}

inline double pct(int num, int den) {
  return den > 0 ? (100.0 * num / den) : 0.0;
}

inline std::string asciiBar(double avgMs) {
  // 5-char half width around '|', 5 ms per cell (clamped to +-25 ms).
  const int cells = std::clamp(int(std::lround(std::abs(avgMs) / 5.0)), 0, 5);
  std::string left = "     ";
  std::string right = "     ";
  if (avgMs < -1.0) {
    for (int i = 0; i < cells; ++i) left[4 - i] = '<';
  } else if (avgMs > 1.0) {
    for (int i = 0; i < cells; ++i) right[i] = '>';
  }
  return left + "|" + right;
}

inline void computeMeanSd(double sum, double sumSq, int n, double& mean, double& sd) {
  if (n <= 0) {
    mean = 0.0;
    sd = 0.0;
    return;
  }
  mean = sum / n;
  sd = std::sqrt(std::max(0.0, sumSq / n - mean * mean));
}

} // namespace detail

inline const char* slotLabel(const Settings& s, std::int64_t step) {
  if (s.pattern.slots) {
    constexpr const char* labels[]{"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16",
                                   "17","18","19","20","21","22","23","24","25","26","27","28","29","30","31","32"};
    return labels[s.pattern.index(step)];
  }
  static constexpr const char* qLabels[4]{"1", "2", "3", "4"};
  static constexpr const char* eLabels[8]{"1", "&", "2", "&", "3", "&", "4", "&"};
  static constexpr const char* tLabels[12]{
    "1", "tri", "let", "2", "tri", "let", "3", "tri", "let", "4", "tri", "let"
  };
  static constexpr const char* sLabels[16]{
    "1", "e", "&", "a", "2", "e", "&", "a", "3", "e", "&", "a", "4", "e", "&", "a"
  };
  if (s.division == 1) return qLabels[detail::floorMod(step, 4)];
  if (s.division == 2) return eLabels[detail::floorMod(step, 8)];
  if (s.division == 3) return tLabels[detail::floorMod(step, 12)];
  return sLabels[detail::floorMod(step, 16)];
}

inline std::string modeSummary(Mode mode, bool ko) {
  switch (mode) {
    case Mode::First: return ko ? "첫 음 기준" : "First hit";
    case Mode::Internal: return ko ? "내부 클릭" : "Internal click";
    case Mode::Host: return ko ? "DAW 동기화" : "DAW sync";
    case Mode::Measure: return ko ? "지연 측정" : "Measure delay";
  }
  return ko ? "알 수 없음" : "Unknown";
}

inline std::string clickLevelSummary(unsigned level, bool ko) {
  switch (level) {
    case 0: return ko ? "끔" : "Off";
    case 1: return ko ? "약" : "Low";
    case 2: return ko ? "중" : "Mid";
    default: return ko ? "강" : "High";
  }
}

inline std::string rhythmSummary(unsigned rhythm, bool ko) {
  const unsigned mask = (rhythm >> 4) & 15u;
  const bool gap = (rhythm & 8u) != 0;
  std::string out;
  if (mask) {
    out = ko ? "선택 박: " : "Beats: ";
    bool first = true;
    for (int i = 0; i < 4; ++i) {
      if (mask & (1u << i)) {
        if (!first) out += ",";
        out += std::to_string(i + 1);
        first = false;
      }
    }
  } else {
    switch (rhythm & 7u) {
      case 0: out = ko ? "박자 따름" : "Follow grid"; break;
      case 1: out = "1/4"; break;
      case 2: out = "1/8"; break;
      case 3: out = "1/16"; break;
      case 4: out = ko ? "2·4 백비트" : "2+4 backbeat"; break;
      case 5: out = ko ? "1박만" : "Beat 1 only"; break;
      case 6: out = "1/8T"; break;
      case 7: out = ko ? "스윙 2:1" : "Swing 2:1"; break;
    }
  }
  if (gap) out += ko ? " + 묵음 마디(3+1)" : " + GAP(3+1)";
  return out;
}

inline const char* verdictLabel(double deltaMs, bool ko, int pocketMs = 15, int alertMs = 30) {
  const double a = std::abs(deltaMs);
  if (a <= 5.0) return ko ? "칼박" : "Tight";
  if (a <= pocketMs) return ko ? "정박" : "Pocket";
  if (deltaMs < -alertMs) return ko ? "많이 빠름" : "Very early";
  if (deltaMs < 0.0) return ko ? "빠름" : "Rush";
  if (deltaMs > alertMs) return ko ? "많이 늦음" : "Very late";
  return ko ? "늦음" : "Drag";
}

inline std::string patternSummary(const ExportSession& s) {
  auto p=s.settings.pattern;
  std::string line=std::to_string(p.beats)+" / "+std::to_string(p.slots)+"  ";
  for (int i=0;i<p.slots;++i) line+=p.plays(i)?'X':'-';
  return line+(p.guide?"  GUIDE ON":"  GUIDE OFF");
}

inline std::string makeFilename(const std::string& fileStamp, const ExportSession& s, ExportFormat fmt) {
  std::string grid = s.settings.gridName();
  for (char& c : grid) {
    if (c == '/' || c == ' ' || c == ':') c = '-';
  }
  const int bpm = s.actualBpm >= 1.0 ? int(std::lround(s.actualBpm)) : s.settings.bpm;
  const char* ext = (fmt == ExportFormat::Csv) ? ".csv" : (fmt == ExportFormat::Markdown) ? ".md" : ".txt";
  return detail::fmt("BeatVernier_%s_%dbpm_%s%s",
                     fileStamp.empty() ? "session" : fileStamp.c_str(), bpm, grid.c_str(), ext);
}

inline ExportStats computeStats(const ExportSession& s) {
  ExportStats st;
  st.pocketMs = s.settings.pocketMs();
  st.alertMs = s.settings.alertMs();
  const int n = static_cast<int>(s.hits.size());
  st.count = n;
  if (n == 0) return st;

  const int div = s.settings.pattern.slots ? s.settings.pattern.slots : s.settings.division;
  double sum = 0.0, sumSq = 0.0;
  std::array<double, 4> bSum{}, bSq{};
  double onSum = 0.0, onSq = 0.0, offSum = 0.0, offSq = 0.0;
  std::vector<double> vals;
  vals.reserve(s.hits.size());
  st.minMs = s.hits[0].deltaMs;
  st.maxMs = s.hits[0].deltaMs;

  st.worstIndices.reserve(5);
  for (std::size_t i = 0; i < s.hits.size(); ++i) {
    const auto& h = s.hits[i];
    const double d = h.deltaMs;
    const double ad = std::abs(d);
    vals.push_back(d);
    // Keep the five largest errors in time order for ties.
    auto& top=st.worstIndices;
    if (top.size()<5 || ad>std::abs(s.hits[top.back()].deltaMs)) {
      if (top.size()==5) top.pop_back();
      auto pos=top.begin();
      while (pos!=top.end() && std::abs(s.hits[*pos].deltaMs)>=ad) ++pos;
      top.insert(pos,i);
    }
    sum += d;
    sumSq += d * d;
    st.minMs = std::min(st.minMs, d);
    st.maxMs = std::max(st.maxMs, d);
    if (ad <= 5.0) ++st.tightCount;
    if (ad <= st.pocketMs) ++st.pocketCount;
    if (d < -st.pocketMs) ++st.rushCount;
    if (d > st.pocketMs) ++st.dragCount;
    if (ad > st.alertMs) ++st.alertCount;
    if (d < -st.alertMs) ++st.bucket[0];
    else if (d < -st.pocketMs) ++st.bucket[1];
    else if (d <= st.pocketMs) ++st.bucket[2];
    else if (d <= st.alertMs) ++st.bucket[3];
    else ++st.bucket[4];

    const std::int64_t qIdx = s.settings.quarter(h.step);
    const int beat = detail::floorMod(qIdx, 4);
    ++st.beatCount[beat];
    bSum[beat] += d;
    bSq[beat] += d * d;
    if (ad <= st.pocketMs) ++st.beatPocket[beat];

    if (div > 1) {
      if (detail::floorMod(h.step*s.settings.pattern.beats, div) == 0) {
        ++st.onBeatCount;
        onSum += d;
        onSq += d * d;
      } else {
        ++st.offBeatCount;
        offSum += d;
        offSq += d * d;
      }
    }
  }

  detail::computeMeanSd(sum, sumSq, n, st.avgMs, st.sdMs);
  auto mid=vals.begin()+n/2;
  std::nth_element(vals.begin(),mid,vals.end());
  st.medianMs=n%2 ? *mid : (*mid + *std::max_element(vals.begin(),mid))*.5;
  for (double& d:vals) d=std::abs(d);
  auto p90=vals.end()-1-n/10;
  std::nth_element(vals.begin(),p90,vals.end());
  st.p90AbsMs=*p90;

  for (int b = 0; b < 4; ++b)
    detail::computeMeanSd(bSum[b], bSq[b], st.beatCount[b], st.beatAvg[b], st.beatSd[b]);
  detail::computeMeanSd(onSum, onSq, st.onBeatCount, st.onBeatAvg, st.onBeatSd);
  detail::computeMeanSd(offSum, offSq, st.offBeatCount, st.offBeatAvg, st.offBeatSd);

  if (n >= 6) {
    const int half = n / 2;
    double fSum = 0.0, fSq = 0.0, sSum = 0.0, sSq = 0.0;
    for (int i = 0; i < half; ++i) {
      const double d = s.hits[i].deltaMs;
      fSum += d;
      fSq += d * d;
    }
    for (int i = half; i < n; ++i) {
      const double d = s.hits[i].deltaMs;
      sSum += d;
      sSq += d * d;
    }
    st.hasDrift = true;
    detail::computeMeanSd(fSum, fSq, half, st.firstAvg, st.firstSd);
    detail::computeMeanSd(sSum, sSq, n - half, st.secondAvg, st.secondSd);
    st.driftMs = st.secondAvg - st.firstAvg;
  }

  return st;
}

inline std::string formatCsv(const ExportSession& s) {
  const bool ko = s.korean;
  const auto st = computeStats(s);
  const double bpm = s.actualBpm >= 1.0 ? s.actualBpm : double(s.settings.bpm);

  std::string out = "\xEF\xBB\xBF";
  detail::appendCsvRow(out, {ko ? "항목" : "metric", ko ? "값" : "value"});
  detail::appendCsvRow(out, {ko ? "프로그램" : "app", "BeatVernier " + s.version});
  if (!s.timestamp.empty()) detail::appendCsvRow(out, {ko ? "일시" : "timestamp", s.timestamp});
  if (!s.hostLabel.empty()) detail::appendCsvRow(out, {ko ? "환경" : "host", s.hostLabel});
  detail::appendCsvRow(out, {ko ? "기준 모드" : "mode", modeSummary(s.settings.mode, ko)});
  if (s.settings.pattern.slots) {
    detail::appendCsvRow(out, {"pattern", patternSummary(s)});
    detail::appendCsvRow(out, {"miss", std::to_string(s.misses)});
    detail::appendCsvRow(out, {"extra", std::to_string(s.extras)});
  }
  detail::appendCsvRow(out, {"target_ms", std::to_string(s.settings.targetMs)});
  detail::appendCsvRow(out, {"pocket_ms", std::to_string(st.pocketMs)});
  detail::appendCsvRow(out, {"swing_ratio", s.settings.swingIndex ? std::to_string(s.settings.swingIndex+54)+"%" : "2:1"});
  detail::appendCsvRow(out, {"BPM", detail::fmt("%.1f", bpm)});
  detail::appendCsvRow(out, {ko ? "채점 박자" : "grid", s.settings.gridName()});
  detail::appendCsvRow(out, {ko ? "리듬 패턴" : "rhythm", rhythmSummary(s.rhythm, ko)});
  detail::appendCsvRow(out, {ko ? "클릭" : "click", clickLevelSummary(s.clickLevel, ko)});
  detail::appendCsvRow(out, {ko ? "입력 유형" : "input_type", s.settings.mic ? "MIC" : "DI"});
  detail::appendCsvRow(out, {ko ? "분석 채널" : "analysis_ch", s.settings.analysis == 0 ? (ko ? "둘 다" : "BOTH") : ("CH" + std::to_string(s.settings.analysis))});
  detail::appendCsvRow(out, {ko ? "게이트(dB)" : "gate_db", std::to_string(s.settings.gateDb)});
  detail::appendCsvRow(out, {ko ? "지연 보정(ms)" : "offset_ms", detail::fmt("%.1f", s.effectiveOffsetTenths / 10.0)});
  if (s.sampleRate > 0) detail::appendCsvRow(out, {ko ? "샘플레이트(Hz)" : "sample_rate_hz", std::to_string(s.sampleRate)});
  detail::appendCsvRow(out, {ko ? "눈감고 연습" : "blind_mode", s.blindMode ? (ko ? "켬" : "ON") : (ko ? "끔" : "OFF")});
  detail::appendCsvRow(out, {ko ? "타점 수" : "total_hits", std::to_string(st.count)});
  detail::appendCsvRow(out, {ko ? "평균 오차(ms)" : "avg_ms", detail::fmt("%+.2f", st.avgMs)});
  detail::appendCsvRow(out, {ko ? "중앙값(ms)" : "median_ms", detail::fmt("%+.2f", st.medianMs)});
  detail::appendCsvRow(out, {ko ? "흔들림 SD(ms)" : "sd_ms", detail::fmt("%.2f", st.sdMs)});
  detail::appendCsvRow(out, {ko ? "P90 절대 오차(ms)" : "p90_abs_ms", detail::fmt("%.2f", st.p90AbsMs)});
  detail::appendCsvRow(out, {ko ? "칼박 비율(+-5ms)" : "tight_5ms_pct", detail::fmt("%.1f%%", detail::pct(st.tightCount, st.count))});
  detail::appendCsvRow(out, {detail::fmt(ko ? "정박 비율(+-%dms)" : "pocket_%dms_pct", st.pocketMs), detail::fmt("%.1f%%", detail::pct(st.pocketCount, st.count))});
  detail::appendCsvRow(out, {detail::fmt(ko ? "빠름(<-%dms)" : "rush_count", st.pocketMs), std::to_string(st.rushCount)});
  detail::appendCsvRow(out, {detail::fmt(ko ? "늦음(>+%dms)" : "drag_count", st.pocketMs), std::to_string(st.dragCount)});
  detail::appendCsvRow(out, {detail::fmt(ko ? "경고(>|%d|ms)" : "alert_%dms_count", st.alertMs), std::to_string(st.alertCount)});
  if (st.hasDrift) {
    detail::appendCsvRow(out, {ko ? "전반부 평균(ms)" : "first_half_avg_ms", detail::fmt("%+.2f", st.firstAvg)});
    detail::appendCsvRow(out, {ko ? "후반부 평균(ms)" : "second_half_avg_ms", detail::fmt("%+.2f", st.secondAvg)});
    detail::appendCsvRow(out, {ko ? "드리프트(ms)" : "drift_ms", detail::fmt("%+.2f", st.driftMs)});
  }
  out += "\r\n";

  // 4-beat summary block
  detail::appendCsvRow(out, {ko ? "박" : "beat", ko ? "타점 수" : "hits", ko ? "평균(ms)" : "avg_ms", ko ? "흔들림(ms)" : "sd_ms", ko ? "정박률(%)" : "pocket_pct"});
  for (int b = 0; b < 4; ++b) {
    detail::appendCsvRow(out, {
      std::to_string(b + 1),
      std::to_string(st.beatCount[b]),
      st.beatCount[b] ? detail::fmt("%+.2f", st.beatAvg[b]) : "",
      st.beatCount[b] ? detail::fmt("%.2f", st.beatSd[b]) : "",
      st.beatCount[b] ? detail::fmt("%.1f%%", detail::pct(st.beatPocket[b], st.beatCount[b])) : ""
    });
  }
  out += "\r\n";

  // Full per-hit table
  detail::appendCsvRow(out, {
    ko ? "번호" : "hit_no",
    ko ? "시간(초)" : "time_sec",
    ko ? "마디" : "bar",
    ko ? "박" : "beat",
    ko ? "위치" : "slot",
    ko ? "스텝" : "step",
    ko ? "오차(ms)" : "delta_ms",
    ko ? "판정" : "verdict", "segment"
  });
  for (std::size_t i = 0; i < s.hits.size(); ++i) {
    const auto& h = s.hits[i];
    const std::int64_t qIdx = s.settings.quarter(h.step);
    const std::int64_t bar = detail::floorDiv(qIdx, 4) + 1;
    const int beat = detail::floorMod(qIdx, 4) + 1;
    detail::appendCsvRow(out, {
      std::to_string(i + 1),
      detail::fmt("%.3f", h.timeSec),
      std::to_string(bar),
      std::to_string(beat),
      slotLabel(s.settings, h.step),
      std::to_string(h.step),
      detail::fmt("%+.2f", h.deltaMs),
      verdictLabel(h.deltaMs, ko, st.pocketMs, st.alertMs), std::to_string(h.segment)
    });
  }
  return out;
}

inline std::string segmentReport(const ExportSession& s) {
  const int band = s.settings.pocketMs();
  std::string out=detail::fmt("Target %+d ms / Swing %s / Band ±%d ms\n\n",s.settings.targetMs,
    s.settings.swingIndex ? (std::to_string(s.settings.swingIndex+54)+"%").c_str() : "2:1", band);
  if (s.hits.empty() || s.hits.back().segment==1) return out;
  out+=detail::fmt(s.korean ? "DAW 구간별 결과 (구간, 타점, 평균 오차, SD, 정박률 ±%d ms)\n\n" :
                  "DAW segments (segment, hits, mean error, SD, pocket ±%d ms)\n\n", band);
  for (size_t i=0;i<s.hits.size();) {
    const unsigned id=s.hits[i].segment;
    double sum=0,sq=0,avg,sd;
    int n=0,good=0;
    while (i<s.hits.size() && s.hits[i].segment==id) {
      const double d=s.hits[i++].deltaMs;
      sum+=d; sq+=d*d; ++n;
      if (std::abs(d)<=band) ++good;
    }
    detail::computeMeanSd(sum,sq,n,avg,sd);
    out+=detail::fmt("- #%u / %d / %+.2f ms / %.2f ms / %.1f%%\n",id,n,avg,sd,detail::pct(good,n));
  }
  return out+"\n";
}

inline std::string formatMarkdown(const ExportSession& s, bool withAiPrompt = true) {
  const bool ko = s.korean;
  const auto st = computeStats(s);
  const int div = s.settings.pattern.slots ? s.settings.pattern.slots : s.settings.division;
  const double bpm = s.actualBpm >= 1.0 ? s.actualBpm : double(s.settings.bpm);

  std::string out;
  out += ko ? "# BeatVernier 연습 리포트\n\n" : "# BeatVernier Practice Report\n\n";

  out += ko ? "- **버전:** BeatVernier " : "- **Version:** BeatVernier ";
  out += s.version + "\n";
  if (s.settings.pattern.slots)
    out+=detail::fmt("- %s · MISS %u · EXTRA %u\n",patternSummary(s).c_str(),s.misses,s.extras);
  if (!s.timestamp.empty())
    out += (ko ? "- **일시:** " : "- **Date:** ") + s.timestamp + "\n";
  if (!s.hostLabel.empty())
    out += (ko ? "- **환경:** " : "- **Host:** ") + s.hostLabel + "\n";
  out += detail::fmt(ko ? "- **설정:** %.1f BPM · %s · %s · %s · 클릭 %s · 판정 ±%d ms\n" : "- **Setup:** %.1f BPM · %s · %s · %s · Click %s · Band ±%d ms\n",
                     bpm, s.settings.gridName(), modeSummary(s.settings.mode, ko).c_str(),
                     rhythmSummary(s.rhythm, ko).c_str(), clickLevelSummary(s.clickLevel, ko).c_str(), st.pocketMs);
  out += detail::fmt(ko ? "- **입력/보정:** %s · %s · 게이트 %d dB · 지연 보정 %+.1f ms" : "- **Input/Sync:** %s · %s · Gate %d dB · Offset %+.1f ms",
                     s.settings.mic ? "MIC" : "DI",
                     s.settings.analysis == 0 ? (ko ? "CH1+2" : "BOTH") : ("CH" + std::to_string(s.settings.analysis)).c_str(),
                     s.settings.gateDb, s.effectiveOffsetTenths / 10.0);
  if (s.sampleRate > 0) out += detail::fmt(" · %d Hz", s.sampleRate);
  if (s.blindMode) out += ko ? " · 눈감고 연습" : " · Blind mode";
  if (s.overflow) out += ko ? " · (주의: 타점 버퍼 초과)" : " · (Warning: hit buffer overflow)";
  out += "\n\n";

  out+=segmentReport(s);
  if (st.count == 0) {
    out += ko ? "> 기록된 타점이 없습니다.\n" : "> No scored hits recorded.\n";
    return out;
  }

  // KPI table
  out += ko ? "## 핵심 지표\n\n| 지표 | 값 |\n|---|---:|\n" : "## Key Metrics\n\n| Metric | Value |\n|---|---:|\n";
  out += detail::fmt(ko ? "| 총 타점 수 | %d |\n" : "| Total hits | %d |\n", st.count);
  out += detail::fmt(ko ? "| 평균 위치 | %+.2f ms (%s) |\n" : "| Mean offset | %+.2f ms (%s) |\n", st.avgMs, verdictLabel(st.avgMs, ko, st.pocketMs, st.alertMs));
  out += detail::fmt(ko ? "| 중앙값 | %+.2f ms |\n" : "| Median | %+.2f ms |\n", st.medianMs);
  out += detail::fmt(ko ? "| 흔들림 (SD) | ±%.2f ms |\n" : "| Steadiness (SD) | ±%.2f ms |\n", st.sdMs);
  out += detail::fmt(ko ? "| P90 절대 오차 | %.2f ms |\n" : "| P90 abs error | %.2f ms |\n", st.p90AbsMs);
  out += detail::fmt(ko ? "| 최소 / 최대 | %+.2f / %+.2f ms |\n" : "| Min / Max | %+.2f / %+.2f ms |\n", st.minMs, st.maxMs);
  out += detail::fmt(ko ? "| 칼박 (±5 ms) | %d회 (%.1f%%) |\n" : "| Tight (±5 ms) | %d (%.1f%%) |\n", st.tightCount, detail::pct(st.tightCount, st.count));
  out += detail::fmt(ko ? "| 정박 (±%d ms) | %d회 (%.1f%%) |\n" : "| Pocket (±%d ms) | %d (%.1f%%) |\n", st.pocketMs, st.pocketCount, detail::pct(st.pocketCount, st.count));
  out += detail::fmt(ko ? "| 빠름 (<-%d ms) | %d회 (%.1f%%) |\n" : "| Rush (<-%d ms) | %d (%.1f%%) |\n", st.pocketMs, st.rushCount, detail::pct(st.rushCount, st.count));
  out += detail::fmt(ko ? "| 늦음 (>+%d ms) | %d회 (%.1f%%) |\n\n" : "| Drag (>+%d ms) | %d (%.1f%%) |\n\n", st.pocketMs, st.dragCount, detail::pct(st.dragCount, st.count));

  // Distribution table
  out += ko ? "## 오차 분포\n\n| 구간 | 횟수 | 비율 |\n|---|---:|---:|\n" : "## Error Distribution\n\n| Range | Count | Share |\n|---|---:|---:|\n";
  const std::array<std::string, 5> rangeLabels{
    detail::fmt("< -%d ms", st.alertMs),
    detail::fmt("-%d .. -%d ms", st.alertMs, st.pocketMs),
    detail::fmt("-%d .. +%d ms", st.pocketMs, st.pocketMs),
    detail::fmt("+%d .. +%d ms", st.pocketMs, st.alertMs),
    detail::fmt("> +%d ms", st.alertMs),
  };
  for (int i = 0; i < 5; ++i) {
    out += detail::fmt("| %s | %d | %.1f%% |\n", rangeLabels[i].c_str(), st.bucket[i], detail::pct(st.bucket[i], st.count));
  }
  out += "\n";

  // 4-beat table
  out += ko ? "## 박자별 분석 (◀ 빠름 | 늦음 ▶)\n\n| 박 | 횟수 | 평균 | 흔들림 | 정박률 | 치우침 |\n|---:|---:|---:|---:|---:|---|\n"
            : "## Beat Breakdown (◀ Rush | Drag ▶)\n\n| Beat | Hits | Mean | SD | Pocket | Bias |\n|---:|---:|---:|---:|---:|---|\n";
  for (int b = 0; b < 4; ++b) {
    if (st.beatCount[b] > 0) {
      out += detail::fmt("| %d | %d | %+.2f ms | ±%.2f ms | %.1f%% | `%s` |\n",
                         b + 1, st.beatCount[b], st.beatAvg[b], st.beatSd[b],
                         detail::pct(st.beatPocket[b], st.beatCount[b]),
                         detail::asciiBar(st.beatAvg[b]).c_str());
    } else {
      out += detail::fmt("| %d | 0 | -- | -- | -- | -- |\n", b + 1);
    }
  }
  out += "\n";

  // On-beat vs off-beat
  if (div > 1 && (st.onBeatCount > 0 || st.offBeatCount > 0)) {
    out += ko ? "## 정박 vs 엇박\n\n| 구분 | 횟수 | 평균 | 흔들림 |\n|---|---:|---:|---:|\n"
              : "## On-beat vs Off-beat\n\n| Type | Hits | Mean | SD |\n|---|---:|---:|---:|\n";
    out += detail::fmt(ko ? "| 정박 (다운비트) | %d | %+.2f ms | ±%.2f ms |\n" : "| On-beat | %d | %+.2f ms | ±%.2f ms |\n",
                       st.onBeatCount, st.onBeatAvg, st.onBeatSd);
    out += detail::fmt(ko ? "| 엇박 (서브디비전) | %d | %+.2f ms | ±%.2f ms |\n\n" : "| Off-beat | %d | %+.2f ms | ±%.2f ms |\n\n",
                       st.offBeatCount, st.offBeatAvg, st.offBeatSd);
  }

  // First-half vs second-half drift
  if (st.hasDrift) {
    out += ko ? "## 전반부 vs 후반부 (지구력/드리프트)\n\n| 구간 | 평균 | 흔들림 |\n|---|---:|---:|\n"
              : "## First Half vs Second Half (Drift)\n\n| Segment | Mean | SD |\n|---|---:|---:|\n";
    out += detail::fmt(ko ? "| 전반부 (%d타) | %+.2f ms | ±%.2f ms |\n" : "| First half (%d hits) | %+.2f ms | ±%.2f ms |\n",
                       st.count / 2, st.firstAvg, st.firstSd);
    out += detail::fmt(ko ? "| 후반부 (%d타) | %+.2f ms | ±%.2f ms |\n" : "| Second half (%d hits) | %+.2f ms | ±%.2f ms |\n",
                       st.count - st.count / 2, st.secondAvg, st.secondSd);
    out += detail::fmt(ko ? "\n- **드리프트(후반−전반):** %+.2f ms\n\n" : "\n- **Drift (second − first):** %+.2f ms\n\n", st.driftMs);
  }

  // Worst 5 outliers
  out += ko ? "## 가장 크게 벗어난 타점 Top 5\n\n| # | 마디.박(위치) | 시간 | 오차 | 판정 |\n|---:|---|---:|---:|---|\n"
            : "## Top 5 Outliers\n\n| # | Bar.Beat(Slot) | Time | Offset | Verdict |\n|---:|---|---:|---:|---|\n";
  for (std::size_t idx : st.worstIndices) {
    const auto& h = s.hits[idx];
    const std::int64_t qIdx = s.settings.quarter(h.step);
    const std::int64_t bar = detail::floorDiv(qIdx, 4) + 1;
    const int beat = detail::floorMod(qIdx, 4) + 1;
    out += detail::fmt("| %zu | %lld.%d(%s) | %.2fs | %+.2f ms | %s |\n",
                       idx + 1, static_cast<long long>(bar), beat, slotLabel(s.settings, h.step),
                       h.timeSec, h.deltaMs, verdictLabel(h.deltaMs, ko, st.pocketMs, st.alertMs));
  }
  out += "\n";

  // Hit log (all if <= 120, otherwise bar summary + first 30 & last 30)
  out += ko ? "## 타점 기록\n\n" : "## Hit Log\n\n";
  auto appendHitRow = [&](std::size_t i) {
    const auto& h = s.hits[i];
    const std::int64_t qIdx = s.settings.quarter(h.step);
    const std::int64_t bar = detail::floorDiv(qIdx, 4) + 1;
    const int beat = detail::floorMod(qIdx, 4) + 1;
    out += detail::fmt("| %zu | %.2fs | %lld.%d(%s) | %+.2f ms | %s |\n",
                       i + 1, h.timeSec, static_cast<long long>(bar), beat,
                       slotLabel(s.settings, h.step), h.deltaMs, verdictLabel(h.deltaMs, ko, st.pocketMs, st.alertMs));
  };
  if (s.hits.size() <= 120) {
    out += ko ? "| # | 시간 | 위치 | 오차 | 판정 |\n|---:|---:|---|---:|---|\n"
              : "| # | Time | Pos | Offset | Verdict |\n|---:|---:|---|---:|---|\n";
    for (std::size_t i = 0; i < s.hits.size(); ++i) appendHitRow(i);
  } else {
    // Bar-by-bar summary
    out += ko ? "타점이 120개를 초과해 **마디별 요약**과 **처음 30타 / 마지막 30타**만 포함했습니다. 전체 원본은 CSV를 확인하세요.\n\n"
              : "Over 120 hits: showing **per-bar summary** plus **first 30 / last 30 hits**. Use CSV for the full raw table.\n\n";
    out += ko ? "| 마디 | 횟수 | 평균 | 흔들림 |\n|---:|---:|---:|---:|\n"
              : "| Bar | Hits | Mean | SD |\n|---:|---:|---:|---:|\n";
    std::size_t pos = 0;
    while (pos < s.hits.size()) {
      const auto start=pos;
      const std::int64_t curBar = detail::floorDiv(s.settings.quarter(s.hits[pos].step), 4) + 1;
      double bSum = 0.0, bSq = 0.0;
      int bN = 0;
      while (pos < s.hits.size() && s.hits[pos].segment == s.hits[start].segment && detail::floorDiv(s.settings.quarter(s.hits[pos].step), 4) + 1 == curBar) {
        const double d = s.hits[pos].deltaMs;
        bSum += d;
        bSq += d * d;
        ++bN;
        ++pos;
      }
      double bm = 0.0, bsd = 0.0;
      detail::computeMeanSd(bSum, bSq, bN, bm, bsd);
      out += detail::fmt("| %lld | %d | %+.2f ms | ±%.2f ms |\n", static_cast<long long>(curBar), bN, bm, bsd);
    }
    out += ko ? "\n### 처음 30타\n\n| # | 시간 | 위치 | 오차 | 판정 |\n|---:|---:|---|---:|---|\n"
              : "\n### First 30 Hits\n\n| # | Time | Pos | Offset | Verdict |\n|---:|---:|---|---:|---|\n";
    for (std::size_t i = 0; i < 30; ++i) appendHitRow(i);
    out += ko ? "\n### 마지막 30타\n\n| # | 시간 | 위치 | 오차 | 판정 |\n|---:|---:|---|---:|---|\n"
              : "\n### Last 30 Hits\n\n| # | Time | Pos | Offset | Verdict |\n|---:|---:|---|---:|---|\n";
    for (std::size_t i = s.hits.size() - 30; i < s.hits.size(); ++i) appendHitRow(i);
  }

  if (withAiPrompt) {
    out += "\n";
    if (ko) {
      out += "## AI 리듬 코칭 질문\n\n";
      out += "위 BeatVernier 연습 데이터를 바탕으로 다음을 분석해 주세요:\n";
      out += "1. 전반적인 Rush/Drag 치우침과 흔들림(SD) 수준 진단 (오인페 지연 보정 오차 가능성 포함)\n";
      out += "2. 가장 약한 박(1~4박)과 정박 vs 엇박 차이 원인 추정\n";
      out += "3. 전반부 대비 후반부 드리프트 평가\n";
      out += "4. 다음 연습에 바로 쓸 **15분 BeatVernier 루틴**(BPM, 박자, 2·4 백비트/묵음 마디 조합) 제안\n";
    } else {
      out += "## AI Coaching Prompt\n\n";
      out += "Based on the BeatVernier practice data above, please analyze:\n";
      out += "1. Overall Rush/Drag bias and steadiness (SD), including any likely interface offset bias\n";
      out += "2. Weakest beat (1-4) and on-beat vs off-beat timing gaps\n";
      out += "3. First-half vs second-half endurance drift\n";
      out += "4. A practical **15-minute BeatVernier drill routine** (BPM, grid, 2+4 backbeat / GAP settings)\n";
    }
  }
  return out;
}

inline std::string formatText(const ExportSession& s) {
  const bool ko = s.korean;
  const auto st = computeStats(s);
  const int div = s.settings.pattern.slots ? s.settings.pattern.slots : s.settings.division;
  const double bpm = s.actualBpm >= 1.0 ? s.actualBpm : double(s.settings.bpm);

  std::string out;
  if (ko) {
    out += "[AI 베이스 리듬 코칭 요청]\n";
    out += "아래 BeatVernier 연습 기록을 분석해서 Rush/Drag 편향, 약한 박, 드리프트 원인과\n";
    out += "바로 따라 할 수 있는 15분 연습 루틴을 제안해 주세요.\n\n";
  } else {
    out += "[AI Bass Timing Coaching Request]\n";
    out += "Please analyze the BeatVernier session below for Rush/Drag bias, weak beats, drift,\n";
    out += "and recommend a practical 15-minute practice routine.\n\n";
  }

  out += "========================================\n";
  out += "BeatVernier " + s.version + "\n";
  if (s.settings.pattern.slots)
    out+=detail::fmt("%s | MISS %u | EXTRA %u\n",patternSummary(s).c_str(),s.misses,s.extras);
  if (!s.timestamp.empty()) out += (ko ? "일시: " : "Date: ") + s.timestamp + "\n";
  if (!s.hostLabel.empty()) out += (ko ? "환경: " : "Host: ") + s.hostLabel + "\n";
  out += detail::fmt(ko ? "설정: %.1f BPM | %s | %s | %s | 클릭 %s | 판정 ±%d ms\n" : "Setup: %.1f BPM | %s | %s | %s | Click %s | Band ±%d ms\n",
                     bpm, s.settings.gridName(), modeSummary(s.settings.mode, ko).c_str(),
                     rhythmSummary(s.rhythm, ko).c_str(), clickLevelSummary(s.clickLevel, ko).c_str(), st.pocketMs);
  out += detail::fmt(ko ? "입력: %s | %s | 게이트 %d dB | 지연 보정 %+.1f ms\n" : "Input: %s | %s | Gate %d dB | Offset %+.1f ms\n",
                     s.settings.mic ? "MIC" : "DI",
                     s.settings.analysis == 0 ? (ko ? "CH1+2" : "BOTH") : ("CH" + std::to_string(s.settings.analysis)).c_str(),
                     s.settings.gateDb, s.effectiveOffsetTenths / 10.0);
  out += "========================================\n\n";

  out+=segmentReport(s);
  if (st.count == 0) {
    out += ko ? "기록된 타점이 없습니다.\n" : "No scored hits recorded.\n";
    return out;
  }

  out += ko ? "[요약 지표]\n" : "[Summary]\n";
  out += detail::fmt(ko ? "총 타점: %d\n평균: %+.2f ms (%s)\n중앙값: %+.2f ms\n흔들림(SD): ±%.2f ms\nP90 절대 오차: %.2f ms\n칼박(±5ms): %d (%.1f%%)\n정박(±%dms): %d (%.1f%%)\n빠름(<-%dms): %d (%.1f%%)\n늦음(>+%dms): %d (%.1f%%)\n\n"
                        : "Hits: %d\nMean: %+.2f ms (%s)\nMedian: %+.2f ms\nSD: ±%.2f ms\nP90 abs: %.2f ms\nTight (±5ms): %d (%.1f%%)\nPocket (±%dms): %d (%.1f%%)\nRush (<-%dms): %d (%.1f%%)\nDrag (>+%dms): %d (%.1f%%)\n\n",
                     st.count, st.avgMs, verdictLabel(st.avgMs, ko, st.pocketMs, st.alertMs), st.medianMs, st.sdMs, st.p90AbsMs,
                     st.tightCount, detail::pct(st.tightCount, st.count),
                     st.pocketMs, st.pocketCount, detail::pct(st.pocketCount, st.count),
                     st.pocketMs, st.rushCount, detail::pct(st.rushCount, st.count),
                     st.pocketMs, st.dragCount, detail::pct(st.dragCount, st.count));

  out += ko ? "[박자별 평균]\n" : "[By Beat]\n";
  for (int b = 0; b < 4; ++b) {
    if (st.beatCount[b] > 0) {
      out += detail::fmt(ko ? "  %d박: %d타 | 평균 %+.2f ms | SD ±%.2f ms | 정박 %.1f%% | %s\n"
                            : "  Beat %d: %d hits | avg %+.2f ms | SD ±%.2f ms | pocket %.1f%% | %s\n",
                         b + 1, st.beatCount[b], st.beatAvg[b], st.beatSd[b],
                         detail::pct(st.beatPocket[b], st.beatCount[b]),
                         detail::asciiBar(st.beatAvg[b]).c_str());
    } else {
      out += detail::fmt(ko ? "  %d박: --\n" : "  Beat %d: --\n", b + 1);
    }
  }
  out += "\n";

  if (div > 1 && (st.onBeatCount > 0 || st.offBeatCount > 0)) {
    out += ko ? "[정박 vs 엇박]\n" : "[On-beat vs Off-beat]\n";
    out += detail::fmt(ko ? "  정박: %d타 | 평균 %+.2f ms | SD ±%.2f ms\n  엇박: %d타 | 평균 %+.2f ms | SD ±%.2f ms\n\n"
                          : "  On-beat: %d | avg %+.2f ms | SD ±%.2f ms\n  Off-beat: %d | avg %+.2f ms | SD ±%.2f ms\n\n",
                       st.onBeatCount, st.onBeatAvg, st.onBeatSd,
                       st.offBeatCount, st.offBeatAvg, st.offBeatSd);
  }

  if (st.hasDrift) {
    out += ko ? "[전반부 vs 후반부 드리프트]\n" : "[Drift: First vs Second Half]\n";
    out += detail::fmt(ko ? "  전반부: %+.2f ms (SD ±%.2f ms)\n  후반부: %+.2f ms (SD ±%.2f ms)\n  차이(후반-전반): %+.2f ms\n\n"
                          : "  First half: %+.2f ms (SD ±%.2f ms)\n  Second half: %+.2f ms (SD ±%.2f ms)\n  Drift: %+.2f ms\n\n",
                       st.firstAvg, st.firstSd, st.secondAvg, st.secondSd, st.driftMs);
  }

  out += ko ? "[가장 크게 벗어난 타점 Top 5]\n" : "[Top 5 Outliers]\n";
  for (std::size_t idx : st.worstIndices) {
    const auto& h = s.hits[idx];
    const std::int64_t qIdx = s.settings.quarter(h.step);
    const std::int64_t bar = detail::floorDiv(qIdx, 4) + 1;
    const int beat = detail::floorMod(qIdx, 4) + 1;
    out += detail::fmt("  #%zu  %lld.%d(%s)  %.2fs  %+.2f ms  (%s)\n",
                       idx + 1, static_cast<long long>(bar), beat,
                       slotLabel(s.settings, h.step), h.timeSec, h.deltaMs,
                       verdictLabel(h.deltaMs, ko, st.pocketMs, st.alertMs));
  }
  out += "\n";

  out += ko ? "[타점 목록]\n" : "[Hits]\n";
  auto appendLine = [&](std::size_t i) {
    const auto& h = s.hits[i];
    const std::int64_t qIdx = s.settings.quarter(h.step);
    const std::int64_t bar = detail::floorDiv(qIdx, 4) + 1;
    const int beat = detail::floorMod(qIdx, 4) + 1;
    out += detail::fmt("  #%zu\t%.2fs\t%lld.%d(%s)\t%+.2f ms\t%s\n",
                       i + 1, h.timeSec, static_cast<long long>(bar), beat,
                       slotLabel(s.settings, h.step), h.deltaMs, verdictLabel(h.deltaMs, ko, st.pocketMs, st.alertMs));
  };
  if (s.hits.size() <= 120) {
    for (std::size_t i = 0; i < s.hits.size(); ++i) appendLine(i);
  } else {
    out += ko ? "(120타 초과: 처음 30타 / 마지막 30타 표시, 전체는 CSV 파일 사용)\n"
              : "(>120 hits: showing first 30 / last 30; use CSV for full list)\n";
    for (std::size_t i = 0; i < 30; ++i) appendLine(i);
    out += "  ...\n";
    for (std::size_t i = s.hits.size() - 30; i < s.hits.size(); ++i) appendLine(i);
  }
  return out;
}

inline std::string formatAiPrompt(const ExportSession& s) {
  std::string out;
  if (s.korean) {
    out += "당신은 전문 베이스 리듬 코치입니다. 아래 BeatVernier 타이밍 측정 리포트를 분석해 주세요.\n";
    out += "1) Rush/Drag 편향·흔들림(SD)·지연 보정 오차 가능성, 2) 약한 박(1~4)과 정박·엇박 차이, 3) 후반부 드리프트를 진단하고,\n";
    out += "다음 연습에 바로 쓸 15분 BeatVernier 루틴(BPM·박자·2·4 백비트·묵음 마디 조합)을 구체적으로 짜 주세요.\n\n";
  } else {
    out += "You are a bass rhythm coach. Please analyze this BeatVernier timing report.\n";
    out += "Diagnose: 1) Rush/Drag bias, SD, and possible latency offset error, 2) weakest beat (1-4) and on- vs off-beat gaps, 3) second-half drift,\n";
    out += "then design a concrete 15-minute BeatVernier drill routine (BPM, grid, 2+4 backbeat, GAP bars).\n\n";
  }
  out += formatMarkdown(s, false);
  return out;
}

inline std::string formatExport(const ExportSession& s, ExportFormat fmt) {
  switch (fmt) {
    case ExportFormat::Csv: return formatCsv(s);
    case ExportFormat::Markdown: return formatMarkdown(s, true);
    case ExportFormat::Text: return formatText(s);
    case ExportFormat::AiClipboard: return formatAiPrompt(s);
  }
  return {};
}

} // namespace bv

#include "BeatVernier.h"
#include "IPlug_include_in_plug_src.h"
#ifndef BV_PIXEL
#include "IControls.h"
#endif
#include "HostTime.h"
#if defined(CLAP_API)
#include <clap/helpers/plugin.hxx>
#include <clap/helpers/host-proxy.hxx>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>

using namespace iplug;
#ifndef BV_PIXEL
using namespace iplug::igraphics;
#endif
#include "ui/Editor.h"
#ifdef BV_PIXEL
#include "ui/PixelWindow.h"
#else
#include "ui/VectorView.h"
#endif

BeatVernier::BeatVernier(const InstanceInfo& info) : iplug::Plugin(info, MakeConfig(0, 1))
{
#ifdef APP_API
  settings.selectMic(true);
#endif
#if defined(CLAP_API)
  // iPlug's private process override discards CLAP validity flags. Decorate
  // this instance's dispatch table before publishing it to the host. The
  // pinned helper owns a mutable clap_plugin and returns a const view of it.
  auto* table = const_cast<clap_plugin*>(clapPlugin());
  processClap = table->process;
  table->process = [](const clap_plugin* plugin, const clap_process* data) CLAP_ABI {
    auto& self = static_cast<BeatVernier&>(iplug::ClapPluginHelper::from(plugin));
    self.transport = bv::readClap(*data);
    return self.processClap(plugin, data);
  };
#elif defined(VST3_API)
  processContextRequirements.needProjectTimeMusic().needTempo().needTransportState();
#endif
#ifndef BV_PIXEL
  mMakeGraphicsFunc = [&]() { return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS); };
  mLayoutFunc = [this](IGraphics* g) {
    g->LoadFont(DEFAULT_FONT, "Roboto-Regular.ttf");
    g->AttachControl(new bvui::AnalyzerView(g->GetBounds(), input, settings));
  };
#endif
}

#ifdef BV_PIXEL
BeatVernier::~BeatVernier() { CloseWindow(); }

void* BeatVernier::OpenWindow(void* parent)
{
  CloseWindow();
  window = std::make_unique<PixelWindow>(input, settings);
  auto child = window->attach(reinterpret_cast<uintptr_t>(parent));
  if (!child) { window.reset(); return nullptr; }
  OnUIOpen();
  return reinterpret_cast<void*>(uintptr_t(child));
}

void BeatVernier::CloseWindow()
{
  if (window) {
    window.reset();
    OnUIClose();
  }
}
#endif

#if defined(VST3_API)
Steinberg::tresult PLUGIN_API BeatVernier::process(Steinberg::Vst::ProcessData& data)
{
  transport = bv::readVst(data.processContext);
  return iplug::Plugin::process(data);
}
#endif

void BeatVernier::ProcessBlock(sample** inputs, sample** outputs, int frames)
{
  const int rate=static_cast<int>(GetSampleRate()+.5);
  bv::GuideBlock sound;
  input.process(rate, inputs, NInChansConnected(), frames, transport, nullptr, &sound);
  guide.begin(GetRenderingOffline() ? bv::GuideBlock{} : sound,rate);
  for (int ch = 0; ch < NOutChansConnected(); ++ch) {
#ifndef APP_API
    if (ch < NInChansConnected()) {
      if (inputs[ch] != outputs[ch]) std::copy_n(inputs[ch], frames, outputs[ch]);
      continue;
    }
#endif
    // Keep standalone monitoring off to avoid microphone feedback.
    std::fill_n(outputs[ch], frames, sample{});
  }
  if (sound.enabled() && !GetRenderingOffline()) {
    for (int i=0;i<frames;++i) {
      const auto y=guide.sample();
      for (int ch=0;ch<NOutChansConnected();++ch) outputs[ch][i]+=y;
    }
  }
}

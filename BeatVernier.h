#pragma once
#include <memory>
#include <cstring>
#include "Timing.h"
#include "IPlug_include_in_plug_hdr.h"

class PixelWindow;

class BeatVernier final : public iplug::Plugin
{
#ifdef BV_PIXEL
  std::unique_ptr<PixelWindow> window;
#ifdef CLAP_API
  // Under NO_IGRAPHICS the SDK opens on set_parent, then reports failure
  // on show. Keep the X11 parent across hide/show until the host destroys it.
  void* editorParent = nullptr;
  bool guiSetParent(const clap_window* parent) noexcept override {
    if (!parent || !parent->api || std::strcmp(parent->api, CLAP_WINDOW_API_X11)) return false;
    editorParent = reinterpret_cast<void*>(uintptr_t(parent->x11));
    return OpenWindow(editorParent) != nullptr;
  }
  bool guiShow() noexcept override { return window || (editorParent && OpenWindow(editorParent)); }
  bool guiHide() noexcept override { CloseWindow(); return true; }
  void guiDestroy() noexcept override { CloseWindow(); editorParent = nullptr; }
  bool guiSetScale(double factor) noexcept override { return factor == 1.; }
#endif
#endif
  bv::Input input;
  bv::GuideVoice guide;
  bv::Settings settings; // editor thread only, retained across window closes
  bv::Transport transport;
#if defined(CLAP_API)
  decltype(clap_plugin::process) processClap = nullptr;
#elif defined(VST3_API)
  Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override;
#endif

public:
#ifdef BV_PIXEL
  ~BeatVernier() override;
  void* OpenWindow(void* parent) override;
  void CloseWindow() override;
#endif
  void OnReset() override { input.resetAudio(); }
  void OnUIClose() override { input.stop(); iplug::Plugin::OnUIClose(); }
  explicit BeatVernier(const iplug::InstanceInfo& info);
  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int frames) override;
};

// Win64 and macOS single-component effect. The host owns the audio device and clock.
#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/base/ibstream.h>
#include <pluginterfaces/gui/iplugview.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <new>
#include "config.h"
#include "HostTime.h"
#include "Playback.h"
#ifndef __APPLE__
#include "Bitmap.h"
#include "ExportHost.h"
#include <commctrl.h>
#include <windowsx.h>
#endif
#include "ui/Editor.h"
#include "ui/PixelView.h"

#ifdef __APPLE__
#include "macos/PixelHost.h"
@interface BVPluginCanvas : NSView
@property(copy) void (^paintPixels)(CGContextRef,CGRect);
@property(copy) void (^pressPixel)(float,float,bool,bool);
@end
@implementation BVPluginCanvas
- (void)drawRect:(NSRect)rect {
  if (self.paintPixels) self.paintPixels(NSGraphicsContext.currentContext.CGContext,self.bounds);
}
- (void)mouseDown:(NSEvent*)event {
  NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
  if (self.pressPixel && NSWidth(self.bounds)>0 && NSHeight(self.bounds)>0)
    self.pressPixel(p.x*640/NSWidth(self.bounds),(NSHeight(self.bounds)-p.y)*360/NSHeight(self.bounds),
                    event.modifierFlags&NSEventModifierFlagShift,event.modifierFlags&NSEventModifierFlagControl);
}
@end
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {
#ifdef BV_CLICK_EDITION
constexpr TUID cid=INLINE_UID(0x09DA8C93,0xEA60424C,0xBA0D33D1,0x9834B905);
constexpr char effectName[]="BeatVernier Click";
#else
constexpr TUID cid=INLINE_UID(0x113D2247,0xFEFC4C5A,0x976F5667,0x4A927EB9);
constexpr char effectName[]="BeatVernier";
#endif
bool matches(FIDString a,FIDString b) { return a && std::memcmp(a,b,sizeof(TUID))==0; }

class View;
class Analyzer final : public IComponent, public IAudioProcessor, public IEditController,
                       public IProcessContextRequirements {
  std::atomic<uint32> refs{1};
  SpeakerArrangement layout=SpeakerArr::kStereo;
  int rate=0;
  bool offline=false;
  bv::Mixer mixer;
  bv::GuideVoice voice;
  std::atomic<bool> auxActive{false};

  template<class Sample>
  tresult render(Sample** src,Sample** dst,int count,ProcessData& data) {
    if (!src || !dst) return kInvalidArgument;
    for (int ch=0;ch<count;++ch)
      if (!src[ch] || !dst[ch]) return kInvalidArgument;

    Sample** aux=nullptr;
    if (data.numOutputs>1) {
      auto& bus=data.outputs[1];
      bus.silenceFlags=3;
      if (bus.numChannels==2) {
        if constexpr (sizeof(Sample)==4) aux=bus.channelBuffers32;
        else aux=bus.channelBuffers64;
        if (aux && (!aux[0] || !aux[1])) aux=nullptr;
      }
    }
    const bool available=aux && auxActive.load(std::memory_order_relaxed);
    auxReady.store(available,std::memory_order_relaxed);
    // Analyze the dry bus before modifying any in-place buffer.
    bv::Input::PracticeBlock block;
    bv::GuideBlock guide;
    if (!offline && data.processMode!=kOffline)
      input.process(rate,src,count,data.numSamples,bv::readVst(data.processContext),&block,&guide);

    for (int ch=0;ch<count;++ch)
      if (dst[ch]!=src[ch]) std::copy_n(src[ch],data.numSamples,dst[ch]);
    if (aux) for (int ch=0;ch<2;++ch) std::fill_n(aux[ch],data.numSamples,Sample(0));


    const unsigned controls=clickControls.load(std::memory_order_acquire);
    const unsigned pattern=(controls>>2)&255;
    const bool separate=controls&1024;
    guide.gap=bool(pattern&8) && !guide.token;
    voice.begin(guide,rate);
    if (!block.bpm && !guide.enabled()) return kResultOk;
    constexpr float gains[]{0,.04f,.10f,.20f};
    const float gain=separate && !available ? 0 : gains[controls&3];
    if (block.bpm && !block.frame) mixer.restartClick(block.bpm,block.division,pattern);
    else if (block.bpm) mixer.updateGrid(block.division,pattern);
    bool sounded=false;
    for (int i=0;i<data.numSamples;++i) {
      const auto tap=voice.sample();
      const Sample pulse=Sample((block.bpm ? gain*mixer.sample() : 0.f)+(separate && !available ? 0.f : tap));
      if (!pulse) continue;
      sounded=true;
      if (separate) aux[0][i]=aux[1][i]=pulse;
      else for (int ch=0;ch<count;++ch) dst[ch][i]+=pulse;
    }
    if (sounded) {
      data.outputs[separate?1:0].silenceFlags=0;
      // The editor flashes only for samples actually sent to a bus.
      pulseBus.store(separate ? 2u : 1u,std::memory_order_relaxed);
    }
    position.store(block.frame+data.numSamples,std::memory_order_release);
    return kResultOk;
  }
public:
  // Bits 0..1 gain, 2..9 rhythm, 10 auxiliary routing. UI writes one snapshot.
  std::atomic<unsigned> clickControls{0}, pulseBus{0};
  std::atomic<bool> auxReady{false};
  std::atomic<int> clockRate{48000};
  std::atomic<long long> position{0};
  bv::Input input;
  bv::Settings settings{.mode=bv::Mode::Host};
  IComponentHandler2* handler=nullptr;
  ~Analyzer() { setComponentHandler(nullptr); }
  View* editor=nullptr;
  unsigned savedRhythm=0, savedLevel=0;
  bool savedAux=false;

  tresult PLUGIN_API queryInterface(const TUID id,void** obj) override {
    if (matches(id,FUnknown_iid) || matches(id,IPluginBase_iid) || matches(id,IComponent_iid))
      *obj=static_cast<IComponent*>(this);
    else if (matches(id,IAudioProcessor_iid)) *obj=static_cast<IAudioProcessor*>(this);
    else if (matches(id,IEditController_iid)) *obj=static_cast<IEditController*>(this);
    else if (matches(id,IProcessContextRequirements_iid)) *obj=static_cast<IProcessContextRequirements*>(this);
    else { *obj=nullptr; return kNoInterface; }
    addRef();
    return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return ++refs; }
  uint32 PLUGIN_API release() override {
    auto n=--refs;
    if (!n) delete this;
    return n;
  }
  tresult PLUGIN_API initialize(FUnknown*) override { return kResultOk; }
  tresult PLUGIN_API terminate() override { input.stop(); return setComponentHandler(nullptr); }
  tresult PLUGIN_API getControllerClassId(TUID) override { return kResultFalse; }
  tresult PLUGIN_API setIoMode(IoMode) override { return kResultOk; }
  int32 PLUGIN_API getBusCount(MediaType type,BusDirection dir) override {
    return type==kAudio ? (dir==kOutput ? 2 : 1) : 0;
  }
  tresult PLUGIN_API getBusInfo(MediaType type,BusDirection dir,int32 i,BusInfo& bus) override {
    if (type==kAudio && dir==kOutput && i==1) {
      bus={type,dir,2,{},kAux,0};
      std::copy_n(u"Click",6,bus.name);
      return kResultOk;
    }
    if (type!=kAudio || i!=0) return kInvalidArgument;
    bus={type,dir,layout==SpeakerArr::kMono?1:2,{},kMain,BusInfo::kDefaultActive};
    const auto* name=dir==kInput?u"Input":u"Output";
    std::copy_n(name,dir==kInput?6:7,bus.name);
    return kResultOk;
  }
  tresult PLUGIN_API getRoutingInfo(RoutingInfo&,RoutingInfo&) override { return kNotImplemented; }
  tresult PLUGIN_API activateBus(MediaType type,BusDirection dir,int32 i,TBool enabled) override {
    if (type==kAudio && dir==kOutput && i==1) {
      auxActive=enabled!=0;
      if (!enabled) auxReady=false;
      return kResultOk;
    }
    return type==kAudio && i==0?kResultOk:kInvalidArgument;
  }
  tresult PLUGIN_API setActive(TBool) override { input.resetAudio(); return kResultOk; }
  tresult PLUGIN_API setState(IBStream*) override;
  tresult PLUGIN_API getState(IBStream* stream) override {
    if (!stream) return kInvalidArgument;
    const auto& s=settings;
    // Fixed little-endian 32-bit fields on Win64. Never persist audio or hit history.
    int32 data[]{0x32564242, s.bpm, s.gridCode(), s.gateDb, int(s.mode), s.offset,
      s.mic, s.otherGateDb, s.otherOffset, int(s.analysis), s.swingIndex, s.targetMs,
      int32(savedRhythm), int32(savedLevel), savedAux, s.tolerance};
    int32 n=0;
    if (s.pattern.slots) {
      data[0]=0x33564242;
      const auto word=s.pattern.pack();
      int32 extended[18]{};
      std::copy_n(data,16,extended);
      extended[16]=int32(word);
      extended[17]=int32(word>>32);
      return stream->write(extended,sizeof extended,&n)==kResultOk && n==sizeof extended ? kResultOk : kResultFalse;
    }
    return stream->write(data,sizeof data,&n)==kResultOk && n==sizeof data ? kResultOk : kResultFalse;
  }
  tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in,int32 ni,SpeakerArrangement* out,int32 no) override {
    if (ni!=1 || (no!=1 && no!=2) || !in || !out || *in!=*out ||
        (no==2 && out[1]!=SpeakerArr::kStereo) ||
        (*in!=SpeakerArr::kMono && *in!=SpeakerArr::kStereo)) return kResultFalse;
    layout=*in;
    return kResultOk;
  }
  tresult PLUGIN_API getBusArrangement(BusDirection dir,int32 i,SpeakerArrangement& arr) override {
    if (dir==kOutput && i==1) { arr=SpeakerArr::kStereo; return kResultOk; }
    if (i!=0) return kInvalidArgument;
    arr=layout;
    return kResultOk;
  }
  tresult PLUGIN_API canProcessSampleSize(int32 size) override {
    return size==kSample32 || size==kSample64?kResultOk:kResultFalse;
  }
  uint32 PLUGIN_API getLatencySamples() override { return 0; }
  uint32 PLUGIN_API getTailSamples() override { return 0; }
  uint32 PLUGIN_API getProcessContextRequirements() override {
    return kNeedProjectTimeMusic | kNeedTransportState | kNeedTempo;
  }
  tresult PLUGIN_API setupProcessing(ProcessSetup& setup) override {
    if (!(setup.sampleRate>=8000 && setup.sampleRate<=768000)) return kInvalidArgument;
    rate=int(setup.sampleRate+.5);
    offline=setup.processMode==kOffline;
    clockRate=rate;
    position=0;
    input.resetAudio();
    mixer.prepare({0,1.f,120,true,1,true},rate,rate);
    return canProcessSampleSize(setup.symbolicSampleSize);
  }
  tresult PLUGIN_API setProcessing(TBool active) override {
    if (active) input.resetAudio();
    return kResultOk;
  }
  tresult PLUGIN_API process(ProcessData& data) override {
    if (!data.numSamples || !data.numInputs || !data.numOutputs) return kResultOk;
    if (data.numSamples<0 || data.numInputs!=1 || data.numOutputs<1 || data.numOutputs>2 || !data.inputs || !data.outputs) return kInvalidArgument;
    auto& in=data.inputs[0];
    auto& out=data.outputs[0];
    if (in.numChannels!=out.numChannels || in.numChannels<1 || in.numChannels>2) return kInvalidArgument;
    out.silenceFlags=in.silenceFlags;
    if (data.symbolicSampleSize==kSample32) return render(in.channelBuffers32,out.channelBuffers32,in.numChannels,data);
    if (data.symbolicSampleSize==kSample64) return render(in.channelBuffers64,out.channelBuffers64,in.numChannels,data);
    return kInvalidArgument;
  }

  // No automatable parameters. Project state is shared with the component.
  tresult PLUGIN_API setComponentState(IBStream* stream) override { return setState(stream); }
  int32 PLUGIN_API getParameterCount() override { return 0; }
  tresult PLUGIN_API getParameterInfo(int32,ParameterInfo&) override { return kInvalidArgument; }
  tresult PLUGIN_API getParamStringByValue(ParamID,ParamValue,String128) override { return kInvalidArgument; }
  tresult PLUGIN_API getParamValueByString(ParamID,TChar*,ParamValue&) override { return kInvalidArgument; }
  ParamValue PLUGIN_API normalizedParamToPlain(ParamID,ParamValue v) override { return v; }
  ParamValue PLUGIN_API plainParamToNormalized(ParamID,ParamValue v) override { return v; }
  ParamValue PLUGIN_API getParamNormalized(ParamID) override { return 0; }
  tresult PLUGIN_API setParamNormalized(ParamID,ParamValue) override { return kInvalidArgument; }
  tresult PLUGIN_API setComponentHandler(IComponentHandler* host) override {
    void* next=nullptr;
    if (host) host->queryInterface(IComponentHandler2_iid,&next);
    if (handler) handler->release();
    handler=static_cast<IComponentHandler2*>(next);
    return kResultOk;
  }
  IPlugView* PLUGIN_API createView(FIDString name) override;
};

#ifdef __APPLE__
using HostView=mac::PixelHost;
#else
using HostView=bvui::PixelView;
#endif
class View final : public IPlugView, private HostView {
  std::atomic<uint32> refs{1};
  Analyzer& owner;
  IPlugFrame* frame=nullptr;
#ifdef __APPLE__
  BVPluginCanvas* window=nil;
  NSTimer* timer=nil;
#else
  win::Bitmap bitmap;
  HWND window=nullptr;

  std::wstring lastExportFile;

  bool onExport(bv::ExportFormat fmt) override {
    if (totalCount <= 0) return false;
    std::string stamp, fileStamp;
    win::exportTimestamps(stamp, fileStamp);
    const std::string host =
#ifdef BV_CLICK_EDITION
      "Windows VST3 (BeatVernier Click)";
#else
      "Windows VST3 (BeatVernier)";
#endif
    return win::exportSession(window, makeExportSession(stamp, host), fmt, fileStamp, lastExportFile);
  }

  void onOpenExports() override {
    win::openExportFolder(window, lastExportFile);
  }

#endif
  std::int64_t pulseUntil=0;
  void onCycleClick() override {
    const auto before=settings;
    clickLevel=(clickLevel+1)%4;
    if (clickLevel && settings.mode!=bv::Mode::Internal) {
      settings.mode=bv::Mode::Internal;
      publishClick();
      applyLiveSetting(before);
    }
    if (clickLevel && !running) begin(false);
  }

  void publishClick() {
    owner.savedRhythm=rhythm;
    owner.savedLevel=clickLevel;
    owner.savedAux=separateClick;
    const bool practicing=running && !demo && !calibrating && settings.mode==bv::Mode::Internal;
    owner.clickControls.store((practicing ? clickLevel : 0u) | (rhythm<<2) | (unsigned(separateClick)<<10),
                              std::memory_order_release);
    if (!practicing) { useAudioClock=false; countdown=0; }
  }

  void updateClock() {
    sessionRate = owner.clockRate.load();
    unsigned bus=owner.pulseBus.exchange(0,std::memory_order_relaxed);
    const auto now=std::chrono::duration_cast<std::chrono::milliseconds>(bvui::Clock::now().time_since_epoch()).count();
    if (bus) pulseUntil=now+125;
    else if (now<pulseUntil) bus=clickPulse;
    if (!running || !clickLevel || demo || calibrating) bus=0;
    if (clickPulse!=bus) { clickPulse=bus; dirty=true; }
    const bool ready=owner.auxReady.load();
    if (ready!=auxReady) { auxReady=ready; dirty=true; }
    if (running && !demo && !calibrating && settings.mode==bv::Mode::Internal) {
      const auto pos=input.display(take).state==bv::State::Waiting ? 0 : owner.position.load();
      if (noStream) { countdown=0; useAudioClock=false; }
      else showPosition(pos,owner.clockRate.load(),true);
    }
  }

  void applyScale(int factor) {
    uiScale = (factor == 2) ? 2 : 1;
    const int w = pixel::width * uiScale;
    const int h = pixel::height * uiScale;
#ifdef __APPLE__
    [window setFrameSize:NSMakeSize(w,h)];
#else
    if (window) SetWindowPos(window, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER);
#endif
    if (frame) {
      ViewRect r(0, 0, w, h);
      frame->resizeView(this, &r);
    }
    dirty = true;
  }

  void onSelectScale(int factor) override { applyScale(factor); }
  void onToggleFullscreen() override { applyScale(uiScale == 1 ? 2 : 1); }

  void press(float x,float y,bool shift,bool ctrl) {
    const auto before=settings;
    const unsigned pattern=rhythm, level=clickLevel;
    const bool aux=separateClick;
    click(x,y,shift,ctrl);
    publishClick();
    if (owner.handler && (before!=settings || pattern!=rhythm || level!=clickLevel || aux!=separateClick))
      owner.handler->setDirty(true);
  }
  void detach() {
    endPreview();
    owner.clickControls=0;
    input.stop();
    running=calibrating=measuringNoise=false;
    owner.editor=nullptr;
  }
#ifndef __APPLE__
  static LRESULT CALLBACK dispatch(HWND hwnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR ptr) {
    auto& self=*reinterpret_cast<View*>(ptr);
    switch (msg) {
      case WM_PAINT: self.bitmap.paint(hwnd,self.canvas); return 0;
      case WM_ERASEBKGND: return 1;
      case WM_LBUTTONDOWN: {
        int cx=0, cy=0;
        if (win::Bitmap::toCanvas(hwnd,GET_X_LPARAM(l),GET_Y_LPARAM(l),cx,cy))
          self.press(cx,cy,GetKeyState(VK_SHIFT)<0,GetKeyState(VK_CONTROL)<0);
        [[fallthrough]];
      }
      case WM_TIMER:
        self.updateClock();
        if (self.changed()) { self.draw(); InvalidateRect(hwnd,nullptr,FALSE); }
        return 0;
      case WM_KEYDOWN:
        if (w==VK_ESCAPE && self.closeOverlays()) { self.draw(); InvalidateRect(hwnd,nullptr,FALSE); }
        return 0;
      case WM_NCDESTROY:
        KillTimer(hwnd,1);
        RemoveWindowSubclass(hwnd,dispatch,id);
        self.detach();
        self.window=nullptr;
        break;
    }
    return DefSubclassProc(hwnd,msg,w,l);
  }
#endif
public:
  void restore() {
    endPreview();
    patternOpen=false;
    clickLevel=owner.savedLevel;
    rhythm=owner.savedRhythm;
    separateClick=owner.savedAux;
    if (!demo) begin(false);
    publishClick();
  }

#ifdef __APPLE__
  explicit View(Analyzer& a) : HostView(a.input,a.settings,"macOS VST3"),owner(a) {
#else
  explicit View(Analyzer& a) : HostView(a.input,a.settings),owner(a) {
#endif
    owner.addRef();
    isStandalone = false;
    exportSupported = true;
    exportHasFolder = true;
    pluginClick=true;
#ifdef __APPLE__
    lang=bvui::Lang::Ko;
#else
    lang = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN ? bvui::Lang::Ko : bvui::Lang::En;
#endif
  }
  ~View() { removed(); owner.release(); }
  tresult PLUGIN_API queryInterface(const TUID id,void** obj) override {
    if (!matches(id,FUnknown_iid) && !matches(id,IPlugView_iid)) { *obj=nullptr; return kNoInterface; }
    *obj=static_cast<IPlugView*>(this);
    addRef();
    return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return ++refs; }
  uint32 PLUGIN_API release() override { auto n=--refs; if (!n) delete this; return n; }
#ifdef __APPLE__
  tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override {
    return type && !std::strcmp(type,kPlatformTypeNSView) ? kResultOk : kResultFalse;
  }
  tresult PLUGIN_API attached(void* parent,FIDString type) override {
    if (!parent || owner.editor || isPlatformTypeSupported(type)!=kResultOk) return kResultFalse;
    window=[[BVPluginCanvas alloc] initWithFrame:NSMakeRect(0,0,640*uiScale,360*uiScale)];
    window.paintPixels=^(CGContextRef ctx,CGRect rect){ this->paint(ctx,rect); };
    window.pressPixel=^(float x,float y,bool shift,bool ctrl){ this->press(x,y,shift,ctrl); };
    owner.editor=this;
    owner.pulseBus=0;
    nextMeter={};
    restore();
    draw();
    [(__bridge NSView*)parent addSubview:window];
    timer=[NSTimer scheduledTimerWithTimeInterval:.02 repeats:YES block:^(NSTimer* t){
      this->updateClock();
      if (this->changed()) { this->draw(); this->window.needsDisplay=YES; }
    }];
    return kResultOk;
  }
  tresult PLUGIN_API removed() override {
    if (window) {
      [timer invalidate];
      timer=nil;
      window.paintPixels=nil;
      window.pressPixel=nil;
      [window removeFromSuperview];
      window=nil;
      detach();
    }
    return kResultOk;
  }
#else
  tresult PLUGIN_API isPlatformTypeSupported(FIDString type) override {
    return type && !std::strcmp(type,kPlatformTypeHWND)?kResultOk:kResultFalse;
  }
  tresult PLUGIN_API attached(void* parent,FIDString type) override {
    if (!parent || owner.editor || isPlatformTypeSupported(type)!=kResultOk) return kResultFalse;
    window=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|SS_NOTIFY,0,0,
                           pixel::width*uiScale,pixel::height*uiScale,
                           static_cast<HWND>(parent),nullptr,GetModuleHandleW(nullptr),nullptr);
    if (!window) return kResultFalse;
    if (!SetWindowSubclass(window,dispatch,1,reinterpret_cast<DWORD_PTR>(this))) {
      DestroyWindow(window);
      window=nullptr;
      return kResultFalse;
    }
    owner.editor=this;
    owner.pulseBus=0;
    nextMeter={};
    restore();
    draw();
    SetTimer(window,1,20,nullptr);
    ShowWindow(window,SW_SHOWNA);
    return kResultOk;
  }
  tresult PLUGIN_API removed() override { if (window) DestroyWindow(window); return kResultOk; }
#endif
  tresult PLUGIN_API getSize(ViewRect* r) override {
    if (!r) return kInvalidArgument;
    *r=ViewRect(0,0,pixel::width*uiScale,pixel::height*uiScale);
    return kResultOk;
  }
  tresult PLUGIN_API onSize(ViewRect* r) override {
    if (!r) return kInvalidArgument;
    uiScale = (r->getWidth() >= pixel::width * 2 - 80) ? 2 : 1;
    dirty = true;
#ifdef __APPLE__
    [window setFrameSize:NSMakeSize(r->getWidth(),r->getHeight())];
#else
    if (window) {
      SetWindowPos(window, nullptr, 0, 0, r->getWidth(), r->getHeight(), SWP_NOMOVE | SWP_NOZORDER);
      InvalidateRect(window, nullptr, FALSE);
    }
#endif
    return kResultOk;
  }
  tresult PLUGIN_API onWheel(float) override { return kResultFalse; }
  tresult PLUGIN_API onKeyDown(char16,int16,int16) override { return kResultFalse; }
  tresult PLUGIN_API onKeyUp(char16,int16,int16) override { return kResultFalse; }
  tresult PLUGIN_API onFocus(TBool) override { return kResultOk; }
  tresult PLUGIN_API setFrame(IPlugFrame* f) override { frame=f; return kResultOk; }
  tresult PLUGIN_API canResize() override { return kResultTrue; }
  tresult PLUGIN_API checkSizeConstraint(ViewRect* r) override {
    if (!r) return kInvalidArgument;
    const int w = r->getWidth();
    const int factor = (w >= pixel::width * 2 - 80) ? 2 : 1;
    r->right = r->left + pixel::width * factor;
    r->bottom = r->top + pixel::height * factor;
    return kResultOk;
  }
};

tresult PLUGIN_API Analyzer::setState(IBStream* stream) {
  int32 d[18]{}, n=0;
  // Some hosts fail a read that extends past an older, shorter chunk.
  if (!stream || stream->read(d,4,&n)!=kResultOk || n!=4) return kResultFalse;
  const int32 bytes=d[0]==0x33564242 ? 72 : d[0]==0x32564242 ? 64 : 60;
  if (stream->read(d+1,bytes-4,&n)!=kResultOk || n!=bytes-4) return kResultFalse;
  n+=4;
  const auto pattern=bv::Pattern::unpack((std::uint64_t(unsigned(d[17]))<<32)|unsigned(d[16]));
  const bool v3=n==int32(sizeof d) && d[0]==0x33564242 && unsigned(d[15])<=2 &&
                unsigned(d[17])<1024 && d[2]==1 && pattern.valid();
  const bool v2 = (n == int32(16*sizeof(int32)) && d[0] == 0x32564242 && unsigned(d[15]) <= 2);
  const bool v1 = (n == int32(15 * sizeof(int32)) && d[0] == 0x31564242);
  if ((!v3 && !v2 && !v1) ||
      d[1]<40 || d[1]>240 || d[2]<1 || d[2]>5 ||
      d[3]<-60 || d[3]>-6 || unsigned(d[4])>2 || d[5]<-1500 || d[5]>1500 ||
      unsigned(d[6])>1 || d[7]<-60 || d[7]>-6 || d[8]<-1500 || d[8]>1500 ||
      unsigned(d[9])>2 || unsigned(d[10])>13 || d[11]<-15 || d[11]>15 ||
      unsigned(d[12])>255 || unsigned(d[13])>3 || unsigned(d[14])>1)
    return kResultFalse;
  settings={d[1],1,d[3],bv::Mode(d[4]),d[5],bool(d[6]),d[7],d[8],unsigned(d[9])};
  settings.setGrid(d[2]);
  settings.swingIndex=d[10];
  settings.targetMs=d[11];
  if (v3) settings.pattern=pattern;
  settings.tolerance=!v1 ? d[15] : 1;
  savedRhythm=bv::restoreRhythm(d[12]);
  savedLevel=settings.mode==bv::Mode::Internal ? d[13] : 0;
  savedAux=d[14];
  if (editor) editor->restore();
  return kResultOk;
}

IPlugView* Analyzer::createView(FIDString name) {
  return name && !std::strcmp(name,ViewType::kEditor)?new(std::nothrow) View(*this):nullptr;
}

class Factory final : public IPluginFactory2 {
public:
  tresult PLUGIN_API queryInterface(const TUID id,void** obj) override {
    if (!matches(id,FUnknown_iid) && !matches(id,IPluginFactory_iid) && !matches(id,IPluginFactory2_iid)) { *obj=nullptr; return kNoInterface; }
    *obj=static_cast<IPluginFactory2*>(this);
    addRef();
    return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return 1; }
  uint32 PLUGIN_API release() override { return 1; }
  tresult PLUGIN_API getFactoryInfo(PFactoryInfo* info) override {
    *info=PFactoryInfo(PLUG_MFR,"","",0);
    return kResultOk;
  }
  int32 PLUGIN_API countClasses() override { return 1; }
  tresult PLUGIN_API getClassInfo(int32 index,PClassInfo* info) override {
    if (index!=0) return kInvalidArgument;
    *info=PClassInfo(cid,PClassInfo::kManyInstances,kVstAudioEffectClass,effectName);
    return kResultOk;
  }
  tresult PLUGIN_API getClassInfo2(int32 index,PClassInfo2* info) override {
    if (index!=0 || !info) return kInvalidArgument;
    *info=PClassInfo2(cid,PClassInfo::kManyInstances,kVstAudioEffectClass,effectName,0,
                      VST3_SUBCATEGORY,PLUG_MFR,PLUG_VERSION_STR,kVstVersionString);
    return kResultOk;
  }
  tresult PLUGIN_API createInstance(FIDString cls,FIDString id,void** obj) override {
    *obj=nullptr;
    if (!matches(cls,cid)) return kNoInterface;
    auto* effect=new(std::nothrow) Analyzer;
    if (!effect) return kOutOfMemory;
    auto result=effect->queryInterface(id,obj);
    effect->release();
    return result;
  }
};
Factory factory;
}
#ifdef __APPLE__
extern "C" bool bundleEntry(CFBundleRef) { return true; }
extern "C" bool bundleExit() { return true; }
extern "C" IPluginFactory* GetPluginFactory() { return &factory; }
#else
extern "C" __declspec(dllexport) bool InitDll() { return true; }
extern "C" __declspec(dllexport) bool ExitDll() { return true; }
extern "C" __declspec(dllexport) IPluginFactory* PLUGIN_API GetPluginFactory() { return &factory; }
#endif

#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/base/ibstream.h>
#include <pluginterfaces/gui/iplugview.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstprocesscontext.h>
#include <windows.h>
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
using namespace Steinberg;
using namespace Steinberg::Vst;

struct HostEdits final : IComponentHandler, IComponentHandler2 {
  int refs=1, edits=0;
  tresult PLUGIN_API queryInterface(const TUID id,void** obj) override {
    if (std::memcmp(id,IComponentHandler2_iid,sizeof(TUID))) return kNoInterface;
    *obj=static_cast<IComponentHandler2*>(this);
    addRef();
    return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return ++refs; }
  uint32 PLUGIN_API release() override { return --refs; }
  tresult PLUGIN_API beginEdit(ParamID) override { return kNotImplemented; }
  tresult PLUGIN_API performEdit(ParamID,ParamValue) override { return kNotImplemented; }
  tresult PLUGIN_API endEdit(ParamID) override { return kNotImplemented; }
  tresult PLUGIN_API restartComponent(int32) override { return kNotImplemented; }
  tresult PLUGIN_API setDirty(TBool state) override { if (state) ++edits; return kResultOk; }
  tresult PLUGIN_API requestOpenEditor(FIDString) override { return kNotImplemented; }
  tresult PLUGIN_API startGroupEdit() override { return kNotImplemented; }
  tresult PLUGIN_API finishGroupEdit() override { return kNotImplemented; }
};

struct MemoryStream final : IBStream {
  int32 data[18]{};
  int32 pos=0;
  int32 bytes=sizeof data;
  tresult PLUGIN_API queryInterface(const TUID,void**) override { return kNoInterface; }
  uint32 PLUGIN_API addRef() override { return 1; }
  uint32 PLUGIN_API release() override { return 1; }
  tresult PLUGIN_API read(void* p,int32 n,int32* done) override {
    if (pos+n>bytes) return kResultFalse;
    std::memcpy(p,reinterpret_cast<char*>(data)+pos,n);
    pos+=n; *done=n; return kResultOk;
  }
  tresult PLUGIN_API write(void* p,int32 n,int32* done) override {
    CHECK(n==64 || n==72); std::memcpy(data,p,n); bytes=n; *done=n; return kResultOk;
  }
  tresult PLUGIN_API seek(int64,int32,int64*) override { return kNotImplemented; }
  tresult PLUGIN_API tell(int64*) override { return kNotImplemented; }
};

template<class T> void run(IComponent* component,IAudioProcessor* p,int channels) {
  constexpr int size=sizeof(T)==4?kSample32:kSample64;
  SpeakerArrangement layout=channels==1?SpeakerArr::kMono:SpeakerArr::kStereo;
  CHECK(p->setBusArrangements(&layout,1,&layout,1)==kResultOk);
  BusInfo info{};
  CHECK(component->getBusInfo(kAudio,kInput,0,info)==kResultOk && info.channelCount==channels);
  ProcessSetup setup{kRealtime,size,512,48000};
  CHECK(p->setupProcessing(setup)==kResultOk);
  CHECK(component->setActive(true)==kResultOk && p->setProcessing(true)==kResultOk);
  CHECK(p->getLatencySamples()==0);
  T source[2][512]{},result[2][512]{},expected[2][512]{};
  T* src[]{source[0],source[1]};
  T* dst[]{result[0],result[1]};
  AudioBusBuffers in,out;
  in.numChannels=out.numChannels=channels;
  ProcessData data;
  data.symbolicSampleSize=size;
  data.numInputs=data.numOutputs=1;
  data.inputs=&in;
  data.outputs=&out;
  ProcessContext ctx{};
  ctx.sampleRate=48000;
  ctx.tempo=120;
  ctx.state=ProcessContext::kPlaying | ProcessContext::kTempoValid | ProcessContext::kProjectTimeMusicValid;
  data.processContext=&ctx;
  for (bool inplace:{false,true}) {
    if constexpr (sizeof(T)==4) { in.channelBuffers32=src; out.channelBuffers32=inplace?src:dst; }
    else { in.channelBuffers64=src; out.channelBuffers64=inplace?src:dst; }
    for (int n:{0,1,32,64,127,128,256,512}) {
      data.numSamples=n;
      ctx.projectTimeMusic=ctx.projectTimeSamples/24000.;
      for (int ch=0;ch<channels;++ch) for (int j=0;j<n;++j) {
        result[ch][j]=0;
        expected[ch][j]=source[ch][j]=T((j+7*ch+n)%67-33)/T(36);
      }
      CHECK(p->process(data)==kResultOk);
      for (int ch=0;ch<channels;++ch)
        CHECK(std::memcmp(expected[ch],inplace?src[ch]:dst[ch],n*sizeof(T))==0);
      ctx.projectTimeSamples+=n;
    }
  }
  CHECK(p->setProcessing(false)==kResultOk && component->setActive(false)==kResultOk);
}

// Drive the real embedded editor, then inspect both host buses sample by sample.
void practice(IComponent* c,IAudioProcessor* p,HWND window) {
  auto press=[&](int x,int y){ SendMessageW(window,WM_LBUTTONDOWN,0,MAKELPARAM(x,y)); };
  CHECK(c->getBusCount(kAudio,kOutput)==2);
  BusInfo info{};
  CHECK(c->getBusInfo(kAudio,kOutput,1,info)==kResultOk && info.busType==kAux && !info.flags);
  SpeakerArrangement buses[]{SpeakerArr::kStereo,SpeakerArr::kStereo};
  CHECK(p->setBusArrangements(buses,1,buses,2)==kResultOk);
  CHECK(c->activateBus(kAudio,kOutput,1,true)==kResultOk);
  ProcessSetup setup{kRealtime,kSample64,240,48000};
  CHECK(p->setupProcessing(setup)==kResultOk);
  CHECK(c->setActive(true)==kResultOk && p->setProcessing(true)==kResultOk);
  double main[2][240]{},aux[2][240]{};
  double *mix[]{main[0],main[1]},*click[]{aux[0],aux[1]};
  AudioBusBuffers in,out[2];
  in.channelBuffers64=out[0].channelBuffers64=mix;
  out[1].channelBuffers64=click;
  in.numChannels=out[0].numChannels=out[1].numChannels=2;
  ProcessData d;
  d.symbolicSampleSize=kSample64;
  d.inputs=&in; d.outputs=out; d.numInputs=1; d.numOutputs=2; d.numSamples=240;
  auto process=[&](bool silent=false) {
    in.silenceFlags=silent ? 3 : 0;
    for (auto& ch:main) std::fill_n(ch,240,silent ? 0. : .125);
    CHECK(p->process(d)==kResultOk);
    for (int i=0;i<240;++i) {
      CHECK(main[0][i]==main[1][i]);
      CHECK(aux[0][i]==aux[1][i]);
    }
  };
  process();
  CHECK(main[0][1]==.125 && !aux[0][1]);
  press(460,330); // internal, low
  process(true);
  CHECK(main[0][1]>0 && main[0][1]<.04 && !out[0].silenceFlags && !aux[0][1]);
  SendMessageW(window,WM_TIMER,1,0);
  UpdateWindow(window);
  HDC dc=GetDC(window);
  CHECK(GetPixel(dc,180,16)==RGB(0x4a,0xd8,0x9d));
  ReleaseDC(window,dc);
  d.processMode=kOffline;
  process();
  CHECK(main[0][1]==.125 && !aux[0][1]);
  d.processMode=kRealtime;
  press(60,330); // stop
  press(340,330); press(340,330); // 1/16
  press(342,21); press(398,21); // select 2 and 4
  press(550,20); press(580,85); press(420,220); // gap
  press(530,320); press(610,55); // auxiliary
  press(60,330);
  for (int b=0;b<2400;++b) {
    process();
    const int q=b/100;
    const bool tick=q<4 || ((q%2)==1 && (q-4)/4%4!=3);
    for (double x:main[0]) CHECK(x==.125);
    bool pulse=false;
    for (double x:aux[0]) pulse |= x!=0;
    CHECK(pulse==(tick && b%100<3));
    CHECK(out[1].silenceFlags==(pulse ? 0 : 3));
  }
  press(60,330); press(60,330);
  d.processMode=kOffline;
  process();
  CHECK(main[0][1]==.125 && !aux[0][1] && out[1].silenceFlags==3);
  d.processMode=kRealtime;
  CHECK(c->activateBus(kAudio,kOutput,1,false)==kResultOk);
  d.numOutputs=1;
  process();
  CHECK(main[0][1]==.125); // no fallback to the main output
  press(550,20); press(330,320); press(610,55);
  press(445,20); // DAW shortcut
  d.numOutputs=2;
  process();
  CHECK(main[0][1]==.125);
  press(460,330);
  process();
  CHECK(main[0][1]>.125);
  press(60,330); // stopped preview must not start scoring or leak offline
  press(380,330); press(220,91); press(110,280);
  process(true);
  CHECK(main[0][1]>0 && !aux[0][1]);
  d.processMode=kOffline;
  process(true);
  CHECK(!main[0][1] && !aux[0][1]);
  d.processMode=kRealtime;
  press(110,280); press(520,130); press(480,280);
  MemoryStream pattern, restored;
  CHECK(c->getState(&pattern)==kResultOk && pattern.bytes==72 && pattern.data[16]==7);
  CHECK(c->setState(&pattern)==kResultOk);
  CHECK(c->getState(&restored)==kResultOk && !std::memcmp(pattern.data,restored.data,72));
  restored.data[16]=0;
  CHECK(c->setState(&restored)==kResultFalse);
  for (int b=0;b<=466;++b) process(true);
  CHECK(main[0][161]>0); // first off-beat tap at 96000 + 16000
  press(380,330); press(280,280); // back to free practice
  CHECK(p->setProcessing(false)==kResultOk && c->setActive(false)==kResultOk);
  std::puts("PASS internal click, count-in, 2+4, gap, dry main, aux unavailable, offline mute");
}

int main(int argc,char** argv) {
  CHECK(argc==2 || argc==3);
  HMODULE lib=LoadLibraryA(argv[1]);
  CHECK(lib);
  auto init=reinterpret_cast<bool(*)()>(GetProcAddress(lib,"InitDll"));
  auto factory=reinterpret_cast<IPluginFactory*(*)()>(GetProcAddress(lib,"GetPluginFactory"));
  auto leave=reinterpret_cast<bool(*)()>(GetProcAddress(lib,"ExitDll"));
  CHECK(init && factory && leave && init());
  auto* f=factory();
  PFactoryInfo vendor{};
  CHECK(f && f->getFactoryInfo(&vendor)==kResultOk && !std::strcmp(vendor.vendor,"BeatVernier"));
  IPluginFactory2* extended=nullptr;
  CHECK(f->queryInterface(IPluginFactory2_iid,(void**)&extended)==kResultOk);
  PClassInfo2 details{};
  CHECK(extended->getClassInfo2(0,&details)==kResultOk);
  CHECK(!std::strcmp(details.vendor,"BeatVernier") && !std::strcmp(details.version,"1.1"));
  extended->release();
  PClassInfo info{};
  CHECK(f && f->getClassInfo(0,&info)==kResultOk && !std::strcmp(info.name,argc==3 ? argv[2] : "BeatVernier"));
  IComponent* component=nullptr;
  CHECK(f->createInstance(info.cid,IComponent_iid,(void**)&component)==kResultOk);
  CHECK(component->initialize(nullptr)==kResultOk);
  IAudioProcessor* p=nullptr;
  IEditController* controller=nullptr;
  CHECK(component->queryInterface(IAudioProcessor_iid,(void**)&p)==kResultOk);
  CHECK(component->queryInterface(IEditController_iid,(void**)&controller)==kResultOk);
  HostEdits edits;
  CHECK(controller->setComponentHandler(&edits)==kResultOk);
  auto* view=controller->createView(ViewType::kEditor);
  ViewRect rect{};
  CHECK(view && view->getSize(&rect)==kResultOk && rect.getWidth()==640 && rect.getHeight()==360);
  auto parent=CreateWindowW(L"STATIC",L"Test",WS_POPUP|WS_VISIBLE,0,0,640,360,nullptr,nullptr,nullptr,nullptr);
  CHECK(parent);
  for (int ch:{1,2}) {
    CHECK(view->attached(parent,kPlatformTypeHWND)==kResultOk);
    auto child=GetWindow(parent,GW_CHILD);
    CHECK(child);
    UpdateWindow(child);
    // No Start click. A monitored track must meter even with stopped transport.
    SpeakerArrangement layout=ch==1 ? SpeakerArr::kMono : SpeakerArr::kStereo;
    CHECK(p->setBusArrangements(&layout,1,&layout,1)==kResultOk);
    ProcessSetup setup{kRealtime,kSample32,64,48000};
    CHECK(p->setupProcessing(setup)==kResultOk);
    CHECK(component->setActive(true)==kResultOk && p->setProcessing(true)==kResultOk);
    float samples[2][64]{};
    samples[ch-1][8]=.5f;
    float* src[]{samples[0],samples[1]};
    AudioBusBuffers bus;
    bus.numChannels=ch;
    bus.channelBuffers32=src;
    ProcessData block;
    block.numInputs=block.numOutputs=1;
    block.inputs=block.outputs=&bus;
    block.numSamples=64;
    block.symbolicSampleSize=kSample32;
    ProcessContext ctx{};
    ctx.tempo=120;
    ctx.state=ProcessContext::kTempoValid | ProcessContext::kProjectTimeMusicValid;
    block.processContext=ch==1 ? &ctx : nullptr;
    CHECK(p->process(block)==kResultOk);
    SendMessageW(child,WM_TIMER,1,0);
    UpdateWindow(child);
    HDC dc=GetDC(child);
    CHECK(GetPixel(dc,441,286)==RGB(0x4a,0xd8,0x9d));
    CHECK(GetPixel(dc,236,142)==RGB(0x4a,0xd8,0x9d));
    ReleaseDC(child,dc);
    if (ch==2) {
      SendMessageW(child,WM_LBUTTONDOWN,0,MAKELPARAM(320,156));
      UpdateWindow(child);
      dc=GetDC(child);
      CHECK(GetPixel(dc,236,142)!=RGB(0x4a,0xd8,0x9d));
      ReleaseDC(child,dc);
    }
    CHECK(p->setProcessing(false)==kResultOk && component->setActive(false)==kResultOk);
    run<float>(component,p,ch);
    run<double>(component,p,ch);
    SendMessageW(child,WM_TIMER,1,0);
    UpdateWindow(child);
    if (ch==2) practice(component,p,child);
    CHECK(view->removed()==kResultOk && !IsWindow(child));
  }
  CHECK(edits.edits>0 && edits.refs==2);
  MemoryStream saved, check;
  CHECK(component->getState(&saved)==kResultOk);
  saved.data[1]=103; saved.data[2]=5; saved.data[4]=1; saved.data[5]=79;
  saved.data[10]=6; saved.data[11]=10; saved.data[12]=160; saved.data[13]=2; saved.data[14]=1;
  saved.data[15]=2;
  CHECK(component->setState(&saved)==kResultOk);
  CHECK(view->attached(parent,kPlatformTypeHWND)==kResultOk);
  CHECK(component->getState(&check)==kResultOk && !std::memcmp(saved.data,check.data,sizeof saved.data));
  check.data[10]=99;
  CHECK(component->setState(&check)==kResultFalse);
  check=saved; check.pos=0; check.data[15]=3;
  CHECK(component->setState(&check)==kResultFalse);
  // Legacy BBV1 (15 int32) must still load and default tolerance to Normal (1).
  MemoryStream legacy;
  std::memcpy(legacy.data,saved.data,15*sizeof(int32));
  legacy.data[0]=0x31564242;
  legacy.bytes=15*sizeof(int32);
  CHECK(component->setState(&legacy)==kResultOk);
  CHECK(component->getState(&check)==kResultOk && check.data[0]==0x32564242 && check.data[15]==1);
  CHECK(view->removed()==kResultOk);
  std::puts("PASS pattern preview, guide and state round trip (BBV3 + BBV2 + legacy BBV1)");
  DestroyWindow(parent);
  view->release();
  controller->release();
  p->release();
  component->terminate();
  CHECK(edits.refs==1);
  CHECK(component->release()==0);
  f->release();
  CHECK(leave() && FreeLibrary(lib));
  std::puts("PASS Win64 VST3: 0 samples, bit-exact mono/stereo float/double incl. in-place, editor reopened");
}

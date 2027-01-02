#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <pluginterfaces/gui/iplugview.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <cassert>
#include <cstring>
using namespace Steinberg;
using namespace Steinberg::Vst;
int main(int argc,char** argv) {
  @autoreleasepool {
    [NSApplication sharedApplication];
    auto lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if (!lib) { fprintf(stderr,"%s\n",dlerror()); return 1; }
    auto factory=reinterpret_cast<IPluginFactory*(*)()>(dlsym(lib,"GetPluginFactory"))();
    PFactoryInfo vendor{};
    assert(factory && factory->getFactoryInfo(&vendor)==kResultOk && !std::strcmp(vendor.vendor,"BeatVernier"));
    IPluginFactory2* extended=nullptr;
    assert(factory->queryInterface(IPluginFactory2_iid,(void**)&extended)==kResultOk);
    PClassInfo2 details{};
    assert(extended->getClassInfo2(0,&details)==kResultOk);
    assert(!std::strcmp(details.vendor,"BeatVernier") && !std::strcmp(details.version,"1.1"));
    extended->release();
    PClassInfo info{};
    assert(factory->getClassInfo(0,&info)==kResultOk);
    IComponent* c=nullptr;
    assert(factory->createInstance(info.cid,IComponent_iid,(void**)&c)==kResultOk);
    assert(c->initialize(nullptr)==kResultOk);
    IEditController* ctrl=nullptr;
    assert(c->queryInterface(IEditController_iid,(void**)&ctrl)==kResultOk);
    auto view=ctrl->createView(ViewType::kEditor);
    NSView* parent=[[NSView alloc] initWithFrame:NSMakeRect(0,0,640,360)];
    assert(view && view->attached((__bridge void*)parent,kPlatformTypeNSView)==kResultOk);
    assert(parent.subviews.count==1);
    IAudioProcessor* p=nullptr;
    assert(c->queryInterface(IAudioProcessor_iid,(void**)&p)==kResultOk);
    ProcessSetup setup{kRealtime,kSample32,64,48000};
    assert(p->setupProcessing(setup)==kResultOk && p->getLatencySamples()==0);
    assert(c->setActive(true)==kResultOk && p->setProcessing(true)==kResultOk);
    float a[64]{.5f},b[64]{},x[64]{},y[64]{};
    float *src[]{a,b}, *dst[]{x,y};
    AudioBusBuffers in,out;
    in.numChannels=out.numChannels=2;
    in.channelBuffers32=src;
    out.channelBuffers32=dst;
    ProcessData block;
    block.numInputs=block.numOutputs=1;
    block.inputs=&in; block.outputs=&out; block.numSamples=64; block.symbolicSampleSize=kSample32;
    assert(p->process(block)==kResultOk && x[0]==.5f && y[0]==0);
    p->setProcessing(false); c->setActive(false);
    assert(view->removed()==kResultOk && parent.subviews.count==0);
    view->release(); ctrl->release(); p->release(); c->terminate(); c->release();
    puts("PASS Cocoa VST3 view and audio");
  }
}

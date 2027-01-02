#import <Cocoa/Cocoa.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>
#include "Duplex.h"
#include "ui/Editor.h"
#include "PixelHost.h"

namespace {
template<class T>
bool readProperty(AudioObjectID device,AudioObjectPropertySelector key,T& value,
                  AudioObjectPropertyScope scope=kAudioObjectPropertyScopeGlobal) {
  AudioObjectPropertyAddress addr{key,scope,0};
  UInt32 bytes=sizeof value;
  return !AudioObjectGetPropertyData(device,&addr,0,nullptr,&bytes,&value) && bytes==sizeof value;
}

struct App : mac::PixelHost {
  mac::Duplex audio;
  AudioDeviceID device=0;
  AudioDeviceIOProcID callback=nullptr;
  bool lead=false;
  unsigned outputDelay=0;
  NSString* profile=nil;
  FILE* log=nullptr;
  NSString* folder;
  App(bv::Input& stream,bv::Settings& config):PixelHost(stream,config,"macOS CoreAudio"),audio(stream) {
    isStandalone=coreAudio=true;
    settings.selectMic(true);
    setStatusText("COREAUDIO");
    lang=[[NSUserDefaults standardUserDefaults] boolForKey:@"ko"] ? bvui::Lang::Ko : bvui::Lang::En;
    if ([[NSUserDefaults standardUserDefaults] objectForKey:@"tolerance"])
      settings.tolerance=std::clamp((int)[[NSUserDefaults standardUserDefaults] integerForKey:@"tolerance"],0,2);
    folder=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Logs/BeatVernier"];
    [[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
    log=fopen([[folder stringByAppendingPathComponent:@"hits-0.7.csv"] fileSystemRepresentation],"a");
    if (log && ftell(log)==0) fprintf(log,"unix_time,take,sample,step,delta_ms,reference,bpm,division,channel,offset_ms,grid_name\n");
    selectDevice();
  }
  void save() {
    if (!profile) return;
    auto s=settings;
    s.selectMic(false);
    [[NSUserDefaults standardUserDefaults] setObject:@[@(s.gateDb),@(s.offset),@(s.otherGateDb),
      @(s.otherOffset),@(s.analysis),@(rhythm)] forKey:profile];
  }
  void selectDevice() {
    save();
    monitorMask=0;
    device=0;
    readProperty(kAudioObjectSystemObject,kAudioHardwarePropertyDefaultInputDevice,device);
    CFStringRef uid=nullptr;
    profile=readProperty(device,kAudioDevicePropertyDeviceUID,uid) && uid ? CFBridgingRelease(uid) : nil;
    NSArray* a=profile ? [[NSUserDefaults standardUserDefaults] arrayForKey:profile] : nil;
    settings.selectMic(false);
    settings.gateDb=-36; settings.offset=settings.otherOffset=0; settings.otherGateDb=-30;
    settings.analysis=rhythm=0;
    if (a.count==6) {
      settings.gateDb=std::clamp([a[0] intValue],-60,-6);
      settings.offset=std::clamp([a[1] intValue],-1500,1500);
      settings.otherGateDb=std::clamp([a[2] intValue],-60,-6);
      settings.otherOffset=std::clamp([a[3] intValue],-1500,1500);
      settings.analysis=std::min(2u,[a[4] unsignedIntValue]);
      rhythm=bv::restoreRhythm([a[5] unsignedIntValue]);
    }
    settings.selectMic(true);
    resetResults();
  }
  void onHit(const bv::Hit& h) override {
    if (log) fprintf(log,"%.3f,%u,%lld,%lld,%.4f,%d,%d,%d,%u,%.1f,%s\n",
      [[NSDate date] timeIntervalSince1970],take,(long long)h.sample,(long long)h.step,
      h.deltaMs,int(h.reference),settings.bpm,settings.pattern.slots?0:settings.division,settings.analysis,effectiveDelay()/10.,settings.gridName());
  }
  void onOpenLogs() override { [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:folder]]; }
  void onMark() override { if(log) { fprintf(log,"# mark %.3f\n",[[NSDate date] timeIntervalSince1970]); fflush(log); } }
  void onLangChanged() override { [[NSUserDefaults standardUserDefaults] setBool:lang==bvui::Lang::Ko forKey:@"ko"]; }
  void onToleranceChanged() override { [[NSUserDefaults standardUserDefaults] setInteger:settings.tolerance forKey:@"tolerance"]; }
  void onToggleFullscreen() override { [NSApp.keyWindow toggleFullScreen:nil]; }
  void onSelectScale(int n) override { uiScale=n; [NSApp.keyWindow setContentSize:NSMakeSize(640*n,360*n)]; }
  void onChooseDriver() override { if (!running) selectDevice(); }
  static OSStatus process(AudioDeviceID,const AudioTimeStamp*,const AudioBufferList* in,
                          const AudioTimeStamp*,AudioBufferList* out,const AudioTimeStamp*,void* context) {
    static_cast<App*>(context)->audio.render(in,out);
    return noErr;
  }
  void stop() {
    if (!callback) return;
    AudioDeviceStop(device,callback);
    AudioDeviceDestroyIOProcID(device,callback);
    callback=nullptr;
    countdown=activeFrames=0;
    useAudioClock=false;
    save();
    if(log) fflush(log);
    dirty=true;
  }
  void fail(const char* text) {
    stop();
    input.stop();
    running=calibrating=false;
    setStatusText(text);
  }
  void start(bool countIn) {
    if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]!=AVAuthorizationStatusAuthorized)
      return fail("MIC ACCESS");
    double rate=0;
    if (!device || !readProperty(device,kAudioDevicePropertyNominalSampleRate,rate) ||
        !(rate>=8000 && rate<=768000)) return fail("INPUT ERROR");
    constexpr float gains[]{0,.04f,.10f,.20f};
    lead=countIn && !calibrating && settings.mode==bv::Mode::Internal;
    bv::Playback sound{settings.mic || calibrating ? 0u : monitorMask,calibrating ? 0 : gains[clickLevel],
                       settings.bpm,true,settings.playbackCode(),lead};
    if (previewing) { sound={}; lead=false; countdown=0; }
    sound.guide=playbackGuide();
    sound.rhythm=rhythm;
    if (calibrating && loopback) sound={0,.12f,120};
    AudioObjectPropertyAddress addr{kAudioDevicePropertyStreams,kAudioObjectPropertyScopeOutput,0};
    UInt32 bytes=0;
    if (sound.enabled() && (AudioObjectGetPropertyDataSize(device,&addr,0,nullptr,&bytes) || !bytes))
      return fail("NO DUPLEX");
    readProperty(device,kAudioDevicePropertyBufferFrameSize,activeFrames);
    outputDelay=0;
    readProperty(device,kAudioDevicePropertyLatency,outputDelay,kAudioObjectPropertyScopeOutput);
    sessionRate=int(rate+.5);
    audio.prepare(sound,unsigned(rate+.5),-1);
    if (AudioDeviceCreateIOProcID(device,process,this,&callback) || AudioDeviceStart(device,callback))
      return fail("DEVICE ERROR");
    setStatusText("COREAUDIO");
  }
  void onLiveChange(bool restart) override {
    audio.division=settings.playbackCode();
    audio.rhythm=rhythm;
    if (restart && callback && !calibrating) {
      bool countIn=countdown>0;
      stop();
      begin(false);
      start(countIn);
    }
  }
  bool confirmLoop() override {
    NSAlert* alert=[NSAlert new];
    alert.messageText=@"Send quiet test clicks for up to 4 seconds?";
    alert.informativeText=@"Connect line out to the selected LINE input. Disable direct and software monitoring, turn off phantom power and lower the volume.";
    [alert addButtonWithTitle:@"Cancel"];
    [alert addButtonWithTitle:@"Measure"];
    return [alert runModal]==NSAlertSecondButtonReturn;
  }
  void onCycleClick() override {
    clickLevel=(clickLevel+1)%4;
    if (clickLevel) settings.mode=bv::Mode::Internal;
    onLiveChange(true);
  }
  void onSelectMonitor(unsigned mask) override {
    if (settings.mic || calibrating) return;
    monitorMask=mask;
    onLiveChange(true);
  }
  void press(float x,float y,bool shift=false,bool ctrl=false) {
    click(x,y,shift,ctrl);
    if (callback && (!running || demo)) stop();
    if (running && !demo && !callback) start(true);
  }
  void spaceKey() {
    if (patternOpen) press(bvui::audition.MW(),bvui::audition.MH());
    else { setupOpen=optionsOpen=reportOpen=false; press(bvui::button.MW(),bvui::button.MH()); }
  }
  bool escapeKey() { return closeOverlays(); }
  bool enterKey() {
    if (!patternOpen) return false;
    press(bvui::applyPattern.MW(),bvui::applyPattern.MH());
    return true;
  }
  bool tick() {
    if (callback && !calibrating && !previewing)
      showPosition(audio.cursor.load()-activeFrames-((clickLevel || settings.pattern.guide)?outputDelay:0),audio.hz,lead);
    bool redraw=changed();
    if (callback && !running) stop();
    if (redraw) draw();
    return redraw;
  }
  ~App() { stop(); save(); if(log) fclose(log); }
};
App* app;
}

@interface BeatView : NSView
@end
@implementation BeatView
- (BOOL)acceptsFirstResponder { return YES; }
- (NSRect)viewport {
  CGFloat scale=MIN(self.bounds.size.width/640,self.bounds.size.height/360);
  return NSMakeRect(NSMidX(self.bounds)-320*scale,NSMidY(self.bounds)-180*scale,640*scale,360*scale);
}
- (void)drawRect:(NSRect)rect {
  [[NSColor blackColor] setFill];
  NSRectFill(self.bounds);
  app->paint(NSGraphicsContext.currentContext.CGContext,[self viewport]);
}
- (void)mouseDown:(NSEvent*)event {
  NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
  NSRect box=[self viewport];
  app->press((point.x-box.origin.x)*640/box.size.width,(NSMaxY(box)-point.y)*360/box.size.height,
    event.modifierFlags&NSEventModifierFlagShift,event.modifierFlags&NSEventModifierFlagControl);
}
- (void)keyDown:(NSEvent*)event {
  if (event.keyCode==49) {
    app->spaceKey();
    if (app->tick()) [self setNeedsDisplay:YES];
  } else if (event.keyCode==53) {
    if (app->escapeKey() && app->tick()) [self setNeedsDisplay:YES];
  } else if (event.keyCode==36 || event.keyCode==76) {
    if (app->enterKey() && app->tick()) [self setNeedsDisplay:YES];
  } else if (event.keyCode==100) app->onMark();
  else if (event.keyCode==101) app->onOpenLogs();
  else [super keyDown:event];
}
@end

@interface Delegate : NSObject<NSApplicationDelegate>
@end
@implementation Delegate
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender { return YES; }
@end

int main() {
  @autoreleasepool {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    __attribute__((objc_precise_lifetime)) Delegate* delegate=[Delegate new];
    NSApp.delegate=delegate;
    bv::Input input;
    bv::Settings settings;
    App engine(input,settings);
    app=&engine;
    NSWindow* window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,960,540)
      styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable
      backing:NSBackingStoreBuffered defer:NO];
    window.releasedWhenClosed=NO;
    window.title=@"BeatVernier 1.1";
    window.contentMinSize=NSMakeSize(640,360);
    BeatView* view=[[BeatView alloc] initWithFrame:window.contentView.bounds];
    window.contentView=view;
    [window center];
    [window makeKeyAndOrderFront:nil];
    [window makeFirstResponder:view];
    [NSApp activateIgnoringOtherApps:YES];
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL ok){}];
    NSTimer* timer=[NSTimer scheduledTimerWithTimeInterval:1./60 repeats:YES block:^(NSTimer* t){
      if (app->tick()) view.needsDisplay=YES;
    }];
    [NSApp run];
    [timer invalidate];
  }
}

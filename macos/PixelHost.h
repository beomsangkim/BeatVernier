#pragma once
#import <Cocoa/Cocoa.h>
#include "ui/PixelView.h"

namespace mac {
struct PixelHost : bvui::PixelView {
  const char* label;
  NSString* exportFolder=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Logs/BeatVernier/Exports"];
  NSString* lastExportFile=nil;
  PixelHost(bv::Input& stream,bv::Settings& config,const char* name):PixelView(stream,config),label(name) {
    exportSupported=exportHasFolder=true;
    [[NSFileManager defaultManager] createDirectoryAtPath:exportFolder withIntermediateDirectories:YES attributes:nil error:nil];
  }
  bool onExport(bv::ExportFormat fmt) override {
    if (!hasSessionData()) return false;
    NSDateFormatter* df=[NSDateFormatter new];
    df.dateFormat=@"yyyy-MM-dd HH:mm:ss";
    NSDate* now=[NSDate date];
    std::string stamp=[[df stringFromDate:now] UTF8String];
    df.dateFormat=@"yyyyMMdd-HHmmss-SSS";
    std::string fileStamp=[[df stringFromDate:now] UTF8String];
    const auto& session=makeExportSession(stamp,label);
    std::string body=bv::formatExport(session,fmt);
    if (body.empty()) return false;
    if (fmt==bv::ExportFormat::AiClipboard) {
      NSString* nsBody=[NSString stringWithUTF8String:body.c_str()];
      if (!nsBody) return false;
      NSPasteboard* pb=[NSPasteboard generalPasteboard];
      [pb clearContents];
      return [pb setString:nsBody forType:NSPasteboardTypeString];
    }
    [[NSFileManager defaultManager] createDirectoryAtPath:exportFolder withIntermediateDirectories:YES attributes:nil error:nil];
    NSString* name=[NSString stringWithUTF8String:bv::makeFilename(fileStamp,session,fmt).c_str()];
    NSString* path=[exportFolder stringByAppendingPathComponent:name];
    NSData* data=[NSData dataWithBytes:body.data() length:body.size()];
    BOOL ok=[data writeToFile:path atomically:YES];
    if (ok) lastExportFile=path;
    return ok;
  }
  void onOpenExports() override {
    if (lastExportFile && [[NSFileManager defaultManager] fileExistsAtPath:lastExportFile]) {
      [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[[NSURL fileURLWithPath:lastExportFile]]];
    } else {
      [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:exportFolder]];
    }
  }
  void paint(CGContextRef context,CGRect rect) {
    std::vector<uint32_t> rgb(canvas.pixels.size());
    for (size_t i=0;i<rgb.size();++i) rgb[i]=pixel::palette[canvas.pixels[i]];
    auto space=CGColorSpaceCreateDeviceRGB();
    auto data=CGDataProviderCreateWithData(nullptr,rgb.data(),rgb.size()*4,nullptr);
    auto bitmap=CGImageCreate(640,360,8,32,2560,space,
      kCGBitmapByteOrder32Host|uint32_t(kCGImageAlphaNoneSkipFirst),data,nullptr,false,kCGRenderingIntentDefault);
    CGContextSetInterpolationQuality(context,kCGInterpolationNone);
    CGContextDrawImage(context,rect,bitmap);
    CGImageRelease(bitmap);
    CGDataProviderRelease(data);
    CGColorSpaceRelease(space);
  }
};
}

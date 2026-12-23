/* MIT. Shared private path for the Settings picker and SpringBoard. */
#pragma once
#import <UIKit/UIKit.h>
#import <ImageIO/ImageIO.h>
#include <errno.h>
#include <notify.h>
#include <unistd.h>
static NSString *const RWStillPath = @"/var/mobile/Library/Redwood/SettingsWallpaper/current.jpg";
#define RWStillNotify "com.redwood.settings.wallpaper.changed"

static inline NSData *RWPrepareStill(NSURL *url)
{
    CGImageSourceRef source = CGImageSourceCreateWithURL((__bridge CFURLRef)url, NULL);
    if (!source) return nil;
    NSDictionary *options = @{(__bridge NSString *)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
        (__bridge NSString *)kCGImageSourceThumbnailMaxPixelSize: @2400,
        (__bridge NSString *)kCGImageSourceCreateThumbnailWithTransform: @YES};
    CGImageRef image = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)options);
    CFRelease(source);
    if (!image) return nil;
    NSData *jpeg = UIImageJPEGRepresentation([UIImage imageWithCGImage:image], 0.9);
    CGImageRelease(image);
    return jpeg;
}

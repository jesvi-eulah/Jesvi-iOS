/* MIT. Included by cellular_settings.m, which already owns the Settings root hook.
 * Only open packages via the PreferenceLoader API, preserving its compatibility checks. */
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <sys/sysctl.h>
#include <sys/mount.h>
#include <dlfcn.h>
#import "still_wallpaper.h"
#import "tweak_entry.h"

@interface PSListController (RWPreferenceEntries)
- (NSArray *)specifiersFromEntry:(NSDictionary *)entry
    sourcePreferenceLoaderBundlePath:(NSString *)path title:(NSString *)title;
@end
@interface PSSpecifier (RWPreferenceFilter)
+ (BOOL)environmentPassesPreferenceLoaderFilter:(NSDictionary *)filter;
@end

static NSString *const RWTweaksID = @"redwood.settings.tweaks";
static PSSpecifier *rwGroup(NSString *title, NSString *footer)
{
    PSSpecifier *group = [PSSpecifier preferenceSpecifierNamed:title target:nil
        set:NULL get:NULL detail:Nil cell:0 edit:Nil];
    if (footer) [group setProperty:footer forKey:@"footerText"];
    return group;
}

@interface RWTweaksController : PSListController <UIDocumentPickerDelegate>
@property(nonatomic, strong) NSArray *cachedRows;
@end

@implementation RWTweaksController
- (void)viewDidLoad
{
    [super viewDidLoad];
    self.title = @"Tweaks";
    __weak typeof(self) weak = self;
    UIAction *choose = [UIAction actionWithTitle:@"Choose Image from Files"
        image:[UIImage systemImageNamed:@"photo"] identifier:nil handler:^(__unused UIAction *action) {
        UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc]
            initForOpeningContentTypes:@[UTTypeImage] asCopy:YES];
        picker.delegate = weak;
        [weak presentViewController:picker animated:YES completion:nil];
    }];
    UIAction *reset = [UIAction actionWithTitle:@"Use System Wallpaper"
        image:[UIImage systemImageNamed:@"arrow.counterclockwise"] identifier:nil handler:^(__unused UIAction *action) {
        BOOL ok = unlink(RWStillPath.fileSystemRepresentation) == 0 || errno == ENOENT;
        [weak didChangeWallpaper:ok];
    }];
    self.navigationItem.rightBarButtonItem = [[UIBarButtonItem alloc] initWithTitle:@"Wallpaper"
        menu:[UIMenu menuWithTitle:@"" children:@[choose,reset]]];
}

- (void)didChangeWallpaper:(BOOL)ok
{
    if (ok) notify_post(RWStillNotify);
    self.navigationItem.rightBarButtonItem.enabled = YES;
    NSString *message = ok ? @"Lock and wake the phone if the image has not refreshed yet." :
        @"Choose a readable JPEG, PNG or HEIC image in Files and try again.";
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:ok ? @"Wallpaper saved" : @"Couldn’t change wallpaper"
        message:message preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
    if (self.view.window && !self.presentedViewController) [self presentViewController:alert animated:YES completion:nil];
}
- (void)documentPicker:(UIDocumentPickerViewController *)controller didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls
{
    (void)controller;
    NSURL *url = urls.firstObject;
    if (!url.isFileURL) return;
    self.navigationItem.rightBarButtonItem.enabled = NO;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        @autoreleasepool {
            NSData *jpeg = RWPrepareStill(url);
            BOOL ok = jpeg && [NSFileManager.defaultManager createDirectoryAtPath:RWStillPath.stringByDeletingLastPathComponent
                withIntermediateDirectories:YES attributes:nil error:NULL] &&
                [jpeg writeToFile:RWStillPath options:NSDataWritingAtomic error:NULL];
            dispatch_async(dispatch_get_main_queue(), ^{ [self didChangeWallpaper:ok]; });
        }
    });
}

- (NSString *)dataVolumeSpace
{
    struct statfs fs;
    if (statfs("/private/var", &fs) != 0 || strcmp(fs.f_mntonname, "/private/var") != 0 ||
        !fs.f_bsize || !fs.f_blocks || fs.f_bavail > fs.f_blocks) return @"Unavailable";
    double gb = fs.f_bsize / 1e9;
    return [NSString stringWithFormat:@"%.1f of %.1f GB free", fs.f_bavail * gb, fs.f_blocks * gb];
}

- (NSString *)batteryTemperature
{
    int value = 0;
    size_t size = sizeof(value);
    if (sysctlbyname("kern.redwood.batt_temp", &value, &size, NULL, 0) || size != sizeof(value) ||
        value == -999 || !value) return @"Unavailable";
    return [NSString stringWithFormat:@"%.1f °C", value / 10.0];
}

- (NSString *)thermalPressure
{
    int value = -1;
    size_t size = sizeof(value);
    if (sysctlbyname("kern.redwood.thermal_pressure", &value, &size, NULL, 0) || size != sizeof(value))
        return @"Unavailable";
    switch (value) {
        case 0: return @"Nominal";
        case 20: return @"Elevated";
        case 30: return @"High";
        case 40: return @"Critical";
        default: return @"Unavailable";
    }
}
- (NSArray *)specifiers
{
    if (self.cachedRows) return self.cachedRows;
    // Take a snapshot once. No callback from a disappearing cell should
    // need the pane controller after the user swipes back.
    NSString *device = [NSString stringWithFormat:
        @"Battery temperature  %@\nData volume  %@\nThermal pressure  %@\n\nChoose Wallpaper above to set a still image.",
        [self batteryTemperature], [self dataVolumeSpace], [self thermalPressure]];
    NSMutableArray *rows = [NSMutableArray arrayWithObject:
        rwGroup(@"Device", device)];
    NSString *base = @"/var/jb/Library/PreferenceLoader/Preferences";
    NSError *readError = nil;
    NSArray *paths = [[NSFileManager.defaultManager subpathsOfDirectoryAtPath:base error:&readError]
                      sortedArrayUsingSelector:@selector(localizedStandardCompare:)];
    SEL load = @selector(specifiersFromEntry:sourcePreferenceLoaderBundlePath:title:);
    if (![self respondsToSelector:load]) {
        static dispatch_once_t once;
        dispatch_once(&once, ^{ (void)dlopen("/var/jb/usr/lib/libprefs.dylib", RTLD_NOW | RTLD_GLOBAL); });
    }
    BOOL ready = [self respondsToSelector:load] &&
        [PSSpecifier respondsToSelector:@selector(environmentPassesPreferenceLoaderFilter:)];
    NSMutableArray *panes = [NSMutableArray array];
    NSMutableSet *seen = [NSMutableSet set];
    NSUInteger failed = 0, filtered = 0;
    for (NSString *relative in paths) {
        if (!ready || ![relative.pathExtension.lowercaseString isEqual:@"plist"]) continue;
        @try {
            NSString *file = [base stringByAppendingPathComponent:relative];
            struct stat st;
            if (lstat(file.fileSystemRepresentation,&st) || !S_ISREG(st.st_mode) ||
                st.st_size > 1024*1024) { failed++; continue; }
            NSDictionary *plist = rwEntryPlist([NSData dataWithContentsOfFile:file]);
            if (!plist) { failed++; continue; }
            id raw = plist[@"entry"];
            if (!raw) continue;  // subdirectories also contain child pages and Info.plist
            if (![raw isKindOfClass:NSDictionary.class]) { failed++; continue; }
            NSMutableDictionary *entry = [raw mutableCopy];
            NSDictionary *filter = entry[@"pl_filter"] ?: plist[@"pl_filter"];
            if (filter && (![filter isKindOfClass:NSDictionary.class] ||
                ![PSSpecifier environmentPassesPreferenceLoaderFilter:filter])) { filtered++; continue; }
            // Some rootless packages still publish an absolute rootful bundle path.
            NSString *given = entry[@"bundlePath"];
            if ([given hasPrefix:@"/Library/PreferenceBundles/"]) {
                NSString *path = [@"/var/jb" stringByAppendingString:given];
                if ([NSFileManager.defaultManager fileExistsAtPath:path]) entry[@"bundlePath"] = path;
            }
            NSString *title = relative.lastPathComponent.stringByDeletingPathExtension;
            NSArray *specs = [self specifiersFromEntry:entry
                sourcePreferenceLoaderBundlePath:file.stringByDeletingLastPathComponent title:title];
            BOOL valid = NO;
            for (PSSpecifier *spec in specs) {
                if (![spec isKindOfClass:PSSpecifier.class]) continue;
                valid = YES;
                NSString *identifier = [spec propertyForKey:@"id"];
                if (![identifier isKindOfClass:NSString.class] || !identifier.length)
                    identifier = [NSString stringWithFormat:@"redwood.pane.%@.%lu", relative,
                        (unsigned long)[specs indexOfObjectIdenticalTo:spec]];
                if ([seen containsObject:identifier]) continue;
                [seen addObject:identifier];
                [spec setProperty:identifier forKey:@"id"];
                [panes addObject:spec];
            }
            if (!valid) failed++;
        } @catch (__unused NSException *exception) { failed++; }
    }
    NSString *note = nil;
    if (!ready) note = @"PreferenceLoader is unavailable. Reinstall PreferenceLoader in Sileo and reopen Settings.";
    else if (readError) note = @"Settings could not read the rootless preference directory.";
    else if (!panes.count && !failed && !filtered) note = @"No tweak settings found. Only tweaks with a preference pane appear here.";
    else if (failed || filtered) note = [NSString stringWithFormat:
        @"%lu entries could not load. %lu were excluded by compatibility filters.",
        (unsigned long)failed, (unsigned long)filtered];
    [rows addObject:rwGroup(@"Installed tweaks", note)];
    [rows addObjectsFromArray:panes];
    // Keep the same specifiers alive while a child pane or an interactive
    // back gesture can still refer to them. Preferences may edit this array.
    self.cachedRows = rows;
    store_specifiers(self, self.cachedRows);
    return self.cachedRows;
}
@end

static PSSpecifier *rwTweaksRow(void)
{
    PSSpecifier *spec = [PSSpecifier preferenceSpecifierNamed:@"Tweaks" target:nil
        set:NULL get:NULL detail:RWTweaksController.class cell:1 edit:Nil];
    [spec setProperty:RWTweaksID forKey:@"id"];
    [spec setProperty:@YES forKey:@"enabled"];
    static UIImage *icon;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(29,29)];
        icon = [renderer imageWithActions:^(__unused UIGraphicsImageRendererContext *ctx) {
            [UIColor.systemIndigoColor setFill];
            [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(0,0,29,29) cornerRadius:6] fill];
            UIImage *image = [[UIImage systemImageNamed:@"slider.horizontal.3"] imageWithTintColor:UIColor.whiteColor
                renderingMode:UIImageRenderingModeAlwaysOriginal];
            [image drawInRect:CGRectMake(5,6,19,17)];
        }];
    });
    [spec setProperty:icon forKey:@"iconImage"];
    return spec;
}

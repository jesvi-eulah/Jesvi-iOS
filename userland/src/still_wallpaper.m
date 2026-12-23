/* MIT. Still images for the port's existing wallpaper views. No new windows,
 * gesture recognizers, display links, or changes to lock-screen authentication. */
#import "still_wallpaper.h"
#import <objc/message.h>
#import <objc/runtime.h>
#include <sys/stat.h>

static UIImage *picture;
static NSHashTable<UIImageView *> *covers;
static unsigned generation;

static void attach(UIView *view, Class lock, Class home, unsigned depth)
{
    if (depth > 16) return;
    if ((lock && [view.nextResponder isKindOfClass:lock]) ||
        (home && [view.nextResponder isKindOfClass:home])) {
        UIImageView *cover = nil;
        for (UIImageView *existing in covers) {
            if (existing.superview == view) { cover = existing; break; }
        }
        if (!cover) {
            cover = [[UIImageView alloc] initWithFrame:view.bounds];
            cover.contentMode = UIViewContentModeScaleAspectFill;
            cover.clipsToBounds = YES;
            cover.userInteractionEnabled = NO;
            cover.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
            [covers addObject:cover];
            [view addSubview:cover];
        }
        if (cover.image != picture) cover.image = picture;
        return;
    }
    for (UIView *child in view.subviews) attach(child, lock, home, depth+1);
}

static void applyPicture(void)
{
    if (!picture) return;
    Class window = NSClassFromString(@"_SBWallpaperSecureWindow");
    Class lock = NSClassFromString(@"PBUIPosterLockViewController");
    Class home = NSClassFromString(@"PBUIPosterHomeViewController");
    SEL list = sel_registerName("allWindowsIncludingInternalWindows:onlyVisibleWindows:");
    if (!window || ![UIWindow.class respondsToSelector:list]) return;
    NSArray *windows = ((id(*)(id,SEL,BOOL,BOOL))objc_msgSend)(UIWindow.class, list, YES, NO);
    for (UIWindow *w in windows) if ([w isKindOfClass:window]) attach(w,lock,home,0);
}

static void readPicture(void)
{
    unsigned token = ++generation;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0), ^{
        @autoreleasepool {
            struct stat st;
            UIImage *image = nil;
            if (lstat(RWStillPath.fileSystemRepresentation,&st) == 0) {
                if (!S_ISREG(st.st_mode) || st.st_size > 32*1024*1024) return;
                image = [[UIImage imageWithContentsOfFile:RWStillPath]
                    imageByPreparingThumbnailOfSize:CGSizeMake(2400,2400)];
                if (!image) return;
            } else if (errno != ENOENT) return;
            dispatch_async(dispatch_get_main_queue(), ^{
                if (token != generation) return;
                picture = image;
                if (!picture) {
                    for (UIImageView *view in covers.allObjects) [view removeFromSuperview];
                    [covers removeAllObjects];
                    return;
                }
                applyPicture();
                // Poster views can be installed after the first window becomes visible.
                for (int delay = 1; delay <= 8; delay *= 2) {
                    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay * NSEC_PER_SEC),
                        dispatch_get_main_queue(), ^{ if (generation == token) applyPicture(); });
                }
            });
        }
    });
}

__attribute__((constructor)) static void start(void)
{
    if (strcmp(getprogname(),"SpringBoard")) return;
    dispatch_async(dispatch_get_main_queue(), ^{
        covers = [NSHashTable weakObjectsHashTable];
        static int token;
        notify_register_dispatch(RWStillNotify,&token,dispatch_get_main_queue(),^(__unused int t){ readPicture(); });
        [NSNotificationCenter.defaultCenter addObserverForName:UIWindowDidBecomeVisibleNotification
            object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note) {
            if (picture && [note.object isKindOfClass:NSClassFromString(@"_SBWallpaperSecureWindow")])
                dispatch_async(dispatch_get_main_queue(), ^{ applyPicture(); });
        }];
        readPicture();
    });
}

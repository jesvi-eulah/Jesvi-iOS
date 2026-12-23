#import "../../userland/src/tweak_entry.h"
#include <assert.h>

int main(void)
{
    @autoreleasepool {
        NSDictionary *entry = @{@"entry": @{@"cell": @"PSLinkCell", @"label": @"Example",
            @"bundle": @"ExamplePrefs", @"pl_filter": @{@"CoreFoundationVersion": @[@1600]}}};
        for (NSNumber *f in @[@(NSPropertyListXMLFormat_v1_0), @(NSPropertyListBinaryFormat_v1_0)]) {
            NSData *d = [NSPropertyListSerialization dataWithPropertyList:entry
                format:f.unsignedIntegerValue options:0 error:NULL];
            assert([rwEntryPlist(d) isEqual:entry]);
        }
        for (NSString *s in @[@"{entry = {label = Test;};}", @"entry = {label = Test;};"]) {
            NSDictionary *d = rwEntryPlist([s dataUsingEncoding:NSUTF8StringEncoding]);
            assert([d[@"entry"][@"label"] isEqual:@"Test"]);
        }
        assert(!rwEntryPlist([@"not a plist!" dataUsingEncoding:NSUTF8StringEncoding]));
        assert(!rwEntryPlist([NSMutableData dataWithLength:1024 * 1024 + 1]));
        assert(!rwEntryPlist(nil));
    }
    return 0;
}

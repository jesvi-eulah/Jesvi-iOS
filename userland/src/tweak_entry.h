/* MIT. Parse a rootless PreferenceLoader entry without loading any bundle code. */
#pragma once
#import <Foundation/Foundation.h>

static NSDictionary *rwEntryPlist(NSData *data)
{
    if (!data.length || data.length > 1024 * 1024) return nil;
    id object = [NSPropertyListSerialization propertyListWithData:data
        options:NSPropertyListImmutable format:NULL error:NULL];
    if (!object) {
        // Some packages ship the key/value assignments without outer braces.
        NSString *text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
        if (!text || ![text containsString:@"entry"]) return nil;
        NSData *wrapped = [[NSString stringWithFormat:@"{\n%@\n}", text] dataUsingEncoding:NSUTF8StringEncoding];
        object = [NSPropertyListSerialization propertyListWithData:wrapped
            options:NSPropertyListImmutable format:NULL error:NULL];
    }
    return [object isKindOfClass:NSDictionary.class] ? object : nil;
}

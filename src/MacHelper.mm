#include "MacHelper.h"
#include "ofMain.h"

#ifdef TARGET_OSX
#import <AppKit/AppKit.h>
#endif

namespace MacHelper {
    void runHostedState() {
#ifdef TARGET_OSX
        NSArray *arguments = [[NSProcessInfo processInfo] arguments];
        bool isHosted = false;
        for (NSString *arg in arguments) {
            if ([arg isEqualToString:@"-hosted"]) {
                isHosted = true;
                break;
            }
        }
        
        if (isHosted) {
            ofSetWindowPosition(-10000, -10000);
            [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        }
#endif
    }

    std::string openFileDialog(const std::string& title, const std::vector<std::string>& allowedExtensions) {
#ifdef TARGET_OSX
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        [panel setTitle:[NSString stringWithUTF8String:title.c_str()]];
        [panel setCanChooseFiles:YES];
        [panel setCanChooseDirectories:NO];
        [panel setAllowsMultipleSelection:NO];

        if (!allowedExtensions.empty()) {
            NSMutableArray *types = [NSMutableArray array];
            for (const auto& ext : allowedExtensions) {
                [types addObject:[NSString stringWithUTF8String:ext.c_str()]];
            }
            [panel setAllowedFileTypes:types];
        }

        if ([panel runModal] == NSModalResponseOK) {
            NSURL *url = [[panel URLs] firstObject];
            return [[url path] UTF8String];
        }
#endif
        return "";
    }
}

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
        [panel setCanChooseDirectories:(allowedExtensions.empty() ? YES : NO)];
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
    
    int getPDFPageCount(const std::string& path) {
#ifdef TARGET_OSX
        @try {
            NSString* nsPath = [NSString stringWithUTF8String:path.c_str()];
            if (!nsPath) return 0;
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            CGPDFDocumentRef document = CGPDFDocumentCreateWithURL((__bridge CFURLRef)url);
            if (document) {
                size_t count = CGPDFDocumentGetNumberOfPages(document);
                CGPDFDocumentRelease(document);
                return (int)count;
            }
        } @catch (NSException *e) {
            ofLogError("MacHelper") << "getPDFPageCount Exception: " << [e.reason UTF8String];
        }
#endif
        return 0;
    }

    bool getPDFPageSize(const std::string& path, int pageIndex, float& width, float& height) {
#ifdef TARGET_OSX
        @try {
            NSString* nsPath = [NSString stringWithUTF8String:path.c_str()];
            if (!nsPath) return false;
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            CGPDFDocumentRef document = CGPDFDocumentCreateWithURL((__bridge CFURLRef)url);
            if (document) {
                CGPDFPageRef page = CGPDFDocumentGetPage(document, pageIndex + 1); // 1-based
                if (page) {
                    CGRect box = CGPDFPageGetBoxRect(page, kCGPDFCropBox);
                    width = box.size.width;
                    height = box.size.height;
                    CGPDFDocumentRelease(document);
                    return true;
                }
                CGPDFDocumentRelease(document);
            }
        } @catch (NSException *e) {
            ofLogError("MacHelper") << "getPDFPageSize Exception: " << [e.reason UTF8String];
        }
#endif
        return false;
    }

    bool renderPDFPageToPixels(const std::string& path, int pageIndex, int targetWidth, int targetHeight, ofPixels& pixels) {
#ifdef TARGET_OSX
        if (targetWidth <= 0 || targetHeight <= 0) return false;

        @try {
            NSString* nsPath = [NSString stringWithUTF8String:path.c_str()];
            if (!nsPath) return false;
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            CGPDFDocumentRef document = CGPDFDocumentCreateWithURL((__bridge CFURLRef)url);
            if (!document) return false;

            CGPDFPageRef page = CGPDFDocumentGetPage(document, pageIndex + 1);
            if (!page) {
                CGPDFDocumentRelease(document);
                return false;
            }

            CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
            uint8_t* rawData = (uint8_t*)calloc(targetHeight * targetWidth * 4, sizeof(uint8_t));
            if (!rawData) {
                CGPDFDocumentRelease(document);
                CGColorSpaceRelease(colorSpace);
                return false;
            }

            CGContextRef context = CGBitmapContextCreate(rawData, targetWidth, targetHeight, 8, targetWidth * 4, colorSpace, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
            
            if (context) {
                CGContextSetRGBFillColor(context, 0, 0, 0, 0); // Transparent
                CGContextFillRect(context, CGRectMake(0, 0, targetWidth, targetHeight));

                CGRect pageRect = CGPDFPageGetBoxRect(page, kCGPDFCropBox);

                CGFloat scaleX = targetWidth / pageRect.size.width;
                CGFloat scaleY = targetHeight / pageRect.size.height;
                CGFloat scale = MIN(scaleX, scaleY);
                
                CGFloat finalW = pageRect.size.width * scale;
                CGFloat finalH = pageRect.size.height * scale;
                CGFloat finalX = (targetWidth - finalW) / 2.0;
                CGFloat finalY = (targetHeight - finalH) / 2.0;

                CGContextTranslateCTM(context, finalX, finalY);
                CGContextScaleCTM(context, scale, scale);

                CGContextDrawPDFPage(context, page);

                pixels.setFromPixels(rawData, targetWidth, targetHeight, OF_PIXELS_RGBA);

                CGContextRelease(context);
            }
            
            free(rawData);
            CGColorSpaceRelease(colorSpace);
            CGPDFDocumentRelease(document);

            return context != NULL;
        } @catch (NSException *e) {
            ofLogError("MacHelper") << "renderPDFPageToPixels Exception: " << [e.reason UTF8String];
        }
#endif
        return false;
    }
}

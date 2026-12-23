#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <unistd.h>
#include "../scene.h"

// Core Animation may still be displaying the previous frame when scene_step
// reuses its pixels. Keep an independent copy for the lifetime of the image.
static CGImageRef copyFrame(const uint8_t* pixels, int width, int height, int stride) {
    if (!pixels || stride < width * 4) return nullptr;
    NSData* data = [[NSData alloc] initWithBytes:pixels length:(size_t)stride * height];
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((__bridge CFDataRef)data);
    if (!provider) return nullptr;
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!colorSpace) {
        CGDataProviderRelease(provider);
        return nullptr;
    }
    CGBitmapInfo format = kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaPremultipliedFirst;
    CGImageRef image = CGImageCreate(width, height, 8, 32, stride, colorSpace,
                                    format, provider, nullptr, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(colorSpace);
    CGDataProviderRelease(provider);
    return image;
}

@interface AlGUIView : UIView
- (void)setRunning:(BOOL)running;
@end

@implementation AlGUIView {
    alg_mobile_scene* _scene;
    int _width, _height;
    CGFloat _scale;
    uint64_t _serial;
    BOOL _running;
    NSTimer* _timer;
    dispatch_source_t _wake;
    NSMapTable<UITouch*, NSNumber*>* _contacts;
    uint32_t _nextID;
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.multipleTouchEnabled = YES;
        _contacts = [NSMapTable weakToStrongObjectsMapTable];
    }
    return self;
}

- (void)dealloc {
    [_timer invalidate];
    if (_wake) dispatch_source_cancel(_wake);
    if (_scene) scene_destroy(_scene);
}

- (void)cancelContacts {
    if (_scene) scene_cancel(_scene);
    [_contacts removeAllObjects];
}

- (void)setRunning:(BOOL)running {
    _running = running;
    if (running) {
        [self setNeedsLayout];
    } else {
        [_timer invalidate];
        _timer = nil;
        if (_wake) {
            dispatch_source_cancel(_wake);
            _wake = nil;
        }
        [self cancelContacts];
    }
}

- (void)step {
    [_timer invalidate];
    _timer = nil;
    if (!_running || !_scene) return;

    alg_host_frame frame{};
    int delay = scene_step(_scene, &frame);
    if (delay < -1) {
        [self setRunning:NO];
        scene_destroy(_scene);
        _scene = nullptr;
        self.layer.contents = nil;
        return;
    }
    if (frame.bgra && (!self.layer.contents || frame.serial != _serial)) {
        CGImageRef image = copyFrame(frame.bgra, _width, _height, frame.stride_bytes);
        if (image) {
            self.layer.contents = (__bridge id)image;
            CGImageRelease(image);
            _serial = frame.serial;
        }
    }
    if (delay < 0) return;

    __weak AlGUIView* view = self;
    _timer = [NSTimer timerWithTimeInterval:MAX(delay, 1) * 0.001
                                    repeats:NO block:^(NSTimer*) { [view step]; }];
    [[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];
}

- (void)watchWakeup {
    if (_wake) return;
    int fd = scene_wake_fd(_scene);
    if (fd < 0) return;
    // The engine owns fd. Dispatch may finish cancelling after scene_destroy.
    int watched = dup(fd);
    if (watched < 0) return;
    _wake = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, watched, 0, dispatch_get_main_queue());
    if (!_wake) {
        close(watched);
        return;
    }
    __weak AlGUIView* view = self;
    dispatch_source_set_cancel_handler(_wake, ^{ close(watched); });
    dispatch_source_set_event_handler(_wake, ^{ [view step]; });
    dispatch_activate(_wake);
}

- (void)layoutSubviews {
    [super layoutSubviews];
    if (!_running || !self.window) return;
    CGFloat scale = self.contentScaleFactor;
    int width = (int)lround(self.bounds.size.width * scale);
    int height = (int)lround(self.bounds.size.height * scale);
    if (width <= 0 || height <= 0) return;
    if (!_scene) {
        _scene = scene_create(width, height, (float)scale);
        if (!_scene) {
            NSLog(@"AlGUI scene creation failed");
            return;
        }
    } else if (_width != width || _height != height || _scale != scale) {
        [self cancelContacts];
        if (!scene_resize(_scene, width, height, (float)scale)) {
            NSLog(@"AlGUI scene resize failed");
            [self setRunning:NO];
            return;
        }
        self.layer.contents = nil;
    }
    _width = width;
    _height = height;
    _scale = scale;
    [self watchWakeup];
    [self step];
}

- (void)sendTouches:(NSSet<UITouch*>*)touches phase:(alg_pointer_phase)phase {
    if (!_running || !_scene) return;
    for (UITouch* touch in touches) {
        if (touch.type != UITouchTypeDirect && touch.type != UITouchTypePencil) continue;
        NSNumber* key = phase == ALG_POINTER_DOWN ? @(++_nextID) : [_contacts objectForKey:touch];
        if (!key) continue;
        CGPoint point = [touch locationInView:self];
        alg_pointer_event event{};
        event.struct_size = sizeof event;
        event.device = touch.type == UITouchTypePencil ? ALG_POINTER_PEN : ALG_POINTER_TOUCH;
        event.phase = phase;
        event.pointer_id = key.unsignedIntValue;
        event.x = (float)point.x;
        event.y = (float)point.y;
        if (touch.maximumPossibleForce > 0) {
            event.pressure = (float)fmin(1, fmax(0, touch.force / touch.maximumPossibleForce));
        }
        event.timestamp_ms = (uint64_t)llround(touch.timestamp * 1000);
        if (scene_pointer(_scene, &event) && phase == ALG_POINTER_DOWN)
            [_contacts setObject:key forKey:touch];
        if (phase == ALG_POINTER_UP || phase == ALG_POINTER_CANCEL)
            [_contacts removeObjectForKey:touch];
    }
    [self step];
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self sendTouches:touches phase:ALG_POINTER_DOWN];
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self sendTouches:touches phase:ALG_POINTER_MOVE];
}
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self sendTouches:touches phase:ALG_POINTER_UP];
}
- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self sendTouches:touches phase:ALG_POINTER_CANCEL];
}
@end

@interface AlGUIWindowDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@property(nonatomic, strong) AlGUIView* surface;
@end

@implementation AlGUIWindowDelegate
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session
      options:(UISceneConnectionOptions*)options {
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    UIViewController* controller = [[UIViewController alloc] init];
    controller.view.backgroundColor = UIColor.systemBackgroundColor;
    self.surface = [[AlGUIView alloc] initWithFrame:CGRectZero];
    self.surface.translatesAutoresizingMaskIntoConstraints = NO;
    [controller.view addSubview:self.surface];
    UILayoutGuide* safe = controller.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [self.surface.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [self.surface.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [self.surface.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [self.surface.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor]
    ]];
    self.window.rootViewController = controller;
    [self.window makeKeyAndVisible];
}
- (void)sceneDidBecomeActive:(UIScene*)scene {
    [self.surface setRunning:YES];
}
- (void)sceneWillResignActive:(UIScene*)scene {
    [self.surface setRunning:NO];
}
- (void)sceneDidDisconnect:(UIScene*)scene {
    [self.surface setRunning:NO];
    self.surface = nil;
    self.window = nil;
}
@end

@interface AlGUIAppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation AlGUIAppDelegate
@end

int main(int argc, char* argv[]) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(AlGUIAppDelegate.class));
    }
}

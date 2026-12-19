/* controls_view_ios.m - on-screen game controls.
 *
 * Layout (portrait 320x480):
 *   bottom-left : W / A / S / D pad
 *   bottom-right: JUMP (space) above MINE (left mouse button)
 *   anywhere else: drag = look (mouse delta), tap = nothing
 *
 * Events are pushed into the launcher-side ring (bridge_shim.m) which liblwjgl
 * drains once per frame into LWJGL2's keyboard/mouse queues.
 * Key codes are LWJGL2's own (Keyboard.KEY_W = 17, ...). */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import "controls_view_ios.h"

extern void mcl_post_key(unsigned short keycode, unsigned short ch, int down);
extern void mcl_post_mouse(int dx, int dy, int dz, int button, int down);

#define K_W 17
#define K_A 30
#define K_S 31
#define K_D 32
#define K_SPACE 57
#define K_LSHIFT 42
#define K_ESCAPE 1

@interface PadButton : UIButton
@property (nonatomic, assign) int lwjglKey;   /* -1 => mouse button */
@property (nonatomic, assign) int mouseButton;
@end

@implementation PadButton
/* UIButton.highlighted is read-only on the iOS 6 SDK, and we bypass the
 * control-tracking path anyway, so feedback is done with alpha. */
- (void)touchesBegan:(NSSet *)t withEvent:(UIEvent *)e {
    self.alpha = 0.55f;
    if (self.lwjglKey >= 0) mcl_post_key((unsigned short)self.lwjglKey, 0, 1);
    else mcl_post_mouse(0, 0, 0, self.mouseButton, 1);
}
- (void)touchesEnded:(NSSet *)t withEvent:(UIEvent *)e {
    self.alpha = 1.0f;
    if (self.lwjglKey >= 0) mcl_post_key((unsigned short)self.lwjglKey, 0, 0);
    else mcl_post_mouse(0, 0, 0, self.mouseButton, 0);
}
- (void)touchesCancelled:(NSSet *)t withEvent:(UIEvent *)e {
    [self touchesEnded:t withEvent:e];
}
@end

@implementation ControlsView {
    CGPoint _last;
    BOOL _tracking;
}

- (id)initWithFrame:(CGRect)f {
    self = [super initWithFrame:f];
    self.backgroundColor = [UIColor clearColor];
    self.opaque = NO;
    self.exclusiveTouch = NO;
    [self build];
    return self;
}

- (PadButton *)btn:(NSString *)title x:(CGFloat)x y:(CGFloat)y size:(CGFloat)s
              key:(int)key mouse:(int)mouse {
    PadButton *b = [PadButton buttonWithType:UIButtonTypeCustom];
    b.frame = CGRectMake(x, y, s, s);
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:[UIColor colorWithWhite:1.0 alpha:0.85] forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont systemFontOfSize:13.0f];
    b.backgroundColor = [UIColor colorWithWhite:1.0 alpha:0.14];
    b.layer.cornerRadius = 8.0f;
    b.layer.borderWidth = 1.0f;
    b.layer.borderColor = [UIColor colorWithWhite:1.0 alpha:0.28].CGColor;
    b.lwjglKey = key;
    b.mouseButton = mouse;
    [self addSubview:b];
    return b;
}

- (void)build {
    CGFloat s = 46.0f, gap = 6.0f;
    CGFloat H = self.bounds.size.height;
    CGFloat base = H - (s * 3 + gap * 2) - 10.0f;

    /* left: W / A S D */
    [self btn:@"W" x:s + gap y:base size:s key:K_W mouse:-1];
    [self btn:@"A" x:0 y:base + s + gap size:s key:K_A mouse:-1];
    [self btn:@"S" x:s + gap y:base + s + gap size:s key:K_S mouse:-1];
    [self btn:@"D" x:(s + gap) * 2 y:base + s + gap size:s key:K_D mouse:-1];
    /* sneak under the pad */
    [self btn:@"SHIFT" x:0 y:base + (s + gap) * 2 size:s * 2 + gap key:K_LSHIFT mouse:-1];

    /* right: JUMP + MINE */
    CGFloat rx = self.bounds.size.width - (s * 2 + gap) - 4.0f;
    [self btn:@"跳" x:rx + s + gap y:base + s + gap size:s key:K_SPACE mouse:-1];
    [self btn:@"挖" x:rx y:base + s + gap size:s key:-1 mouse:0];
    [self btn:@"放" x:rx + s + gap y:base size:s key:-1 mouse:1];

    /* escape top-right */
    [self btn:@"ESC" x:self.bounds.size.width - s - 4.0f y:6.0f size:s key:K_ESCAPE mouse:-1];
}

/* drag on the empty area = look */
- (void)touchesBegan:(NSSet *)ts withEvent:(UIEvent *)e {
    UITouch *t = [ts anyObject];
    if (!t) return;
    _last = [t locationInView:self];
    _tracking = YES;
}
- (void)touchesMoved:(NSSet *)ts withEvent:(UIEvent *)e {
    UITouch *t = [ts anyObject];
    if (!t || !_tracking) return;
    CGPoint p = [t locationInView:self];
    int dx = (int)(p.x - _last.x);
    int dy = (int)(p.y - _last.y);
    if (dx != 0 || dy != 0) {
        /* button -1 = movement only; y is inverted for LWJGL's up-positive axis */
        mcl_post_mouse(dx, -dy, 0, -1, 0);
        _last = p;
    }
}
- (void)touchesEnded:(NSSet *)ts withEvent:(UIEvent *)e { _tracking = NO; }
- (void)touchesCancelled:(NSSet *)ts withEvent:(UIEvent *)e { _tracking = NO; }

/* let buttons receive their own touches */
- (BOOL)pointInside:(CGPoint)p withEvent:(UIEvent *)e { return YES; }

+ (ControlsView *)install {
    UIWindow *win = [[UIApplication sharedApplication] keyWindow];
    UIView *host = win ? [[win rootViewController] view] : nil;
    if (!host) return nil;
    ControlsView *cv = [[ControlsView alloc] initWithFrame:host.bounds];
    cv.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [host addSubview:cv];
    [host bringSubviewToFront:cv];
    return cv;
}
@end

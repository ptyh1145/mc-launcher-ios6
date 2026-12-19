/* game_view_ios.m - EAGL GLES1 view for the lwjgl2 path.
 * SGX535 (A4/A5) runs GLES1 -> LWJGL GL11 maps almost 1:1. */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/EAGLDrawable.h>
#import <OpenGLES/ES1/gl.h>
#import <OpenGLES/ES1/glext.h>


@interface GameView : UIView {
    EAGLContext *_ctx; GLuint _fb, _rb, _depth; GLint _w, _h;
}
- (NSInteger)surfW; - (NSInteger)surfH; - (void)bindGL; - (void)swapPresent;
+ (GameView *)current;
@end
@interface GameLayer : CAEAGLLayer
@end
@implementation GameLayer
- (id)initWithFrame:(CGRect)f {
    self = [super initWithFrame:f];
    self.opaque = YES;
    self.contentsScale = 1.0;
    self.drawableProperties = [NSDictionary dictionaryWithObjectsAndKeys:
        [NSNumber numberWithBool:NO], kEAGLDrawablePropertyRetainedBacking,
        kEAGLColorFormatRGBA8, kEAGLDrawablePropertyColorFormat, nil];
    return self;
}
@end

@implementation GameView

+ (Class)layerClass { return [GameLayer class]; }

- (id)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    _ctx = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES1];
    if (!_ctx) _ctx = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
    [self setupBuffers];
    return self;
}

- (void)setupBuffers {
    if (![EAGLContext setCurrentContext:_ctx]) return;
    if (_fb == 0) glGenFramebuffersOES(1, &_fb);
    if (_rb == 0) glGenRenderbuffersOES(1, &_rb);
    glBindFramebufferOES(GL_FRAMEBUFFER_OES, _fb);
    glBindRenderbufferOES(GL_RENDERBUFFER_OES, _rb);
    [_ctx renderbufferStorage:GL_RENDERBUFFER_OES fromDrawable:(CAEAGLLayer *)self.layer];
    glFramebufferRenderbufferOES(GL_FRAMEBUFFER_OES, GL_COLOR_ATTACHMENT0_OES, GL_RENDERBUFFER_OES, _rb);
    if (_depth == 0) glGenRenderbuffersOES(1, &_depth);
    glBindRenderbufferOES(GL_RENDERBUFFER_OES, _depth);
    [_ctx renderbufferStorage:GL_RENDERBUFFER_OES fromDrawable:(CAEAGLLayer *)self.layer];
    glFramebufferRenderbufferOES(GL_FRAMEBUFFER_OES, GL_DEPTH_ATTACHMENT_OES, GL_RENDERBUFFER_OES, _depth);
    glGetRenderbufferParameterivOES(GL_RENDERBUFFER_OES, GL_RENDERBUFFER_WIDTH_OES, &_w);
    glGetRenderbufferParameterivOES(GL_RENDERBUFFER_OES, GL_RENDERBUFFER_HEIGHT_OES, &_h);
    glBindRenderbufferOES(GL_RENDERBUFFER_OES, _rb);

    /* LWJGL1-era defaults the game expects */
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glClearColor(0.53f, 0.81f, 0.92f, 1.0f); /* MC sky blue */
    glEnable(GL_CULL_FACE);
    glMatrixMode(GL_PROJECTION);
}

- (void)layoutSubviews { [self setupBuffers]; }

- (void)bindGL {
    [EAGLContext setCurrentContext:_ctx];
    glBindFramebufferOES(GL_FRAMEBUFFER_OES, _fb);
    glBindRenderbufferOES(GL_RENDERBUFFER_OES, _rb);
}

/* Only reallocate the colour renderbuffer when the drawable actually changed
 * size. renderbufferStorage DISCARDS its contents, so doing it every frame
 * erased everything the game had just drawn (300 frames presented, all blank). */
- (void)swapPresent {
    if (![EAGLContext setCurrentContext:_ctx]) return;
    glBindFramebufferOES(GL_FRAMEBUFFER_OES, _fb);
    glBindRenderbufferOES(GL_RENDERBUFFER_OES, _rb);
    GLint pw = (GLint)self.layer.bounds.size.width, ph = (GLint)self.layer.bounds.size.height;
    if (pw != _w || ph != _h) {
        [_ctx renderbufferStorage:GL_RENDERBUFFER_OES fromDrawable:(CAEAGLLayer *)self.layer];
        glFramebufferRenderbufferOES(GL_FRAMEBUFFER_OES, GL_COLOR_ATTACHMENT0_OES, GL_RENDERBUFFER_OES, _rb);
        glGetRenderbufferParameterivOES(GL_RENDERBUFFER_OES, GL_RENDERBUFFER_WIDTH_OES, &_w);
        glGetRenderbufferParameterivOES(GL_RENDERBUFFER_OES, GL_RENDERBUFFER_HEIGHT_OES, &_h);
    }
    glViewport(0, 0, _w, _h);
    [_ctx presentRenderbuffer:GL_RENDERBUFFER_OES];
}

- (NSInteger)surfW { return _w; }
- (NSInteger)surfH { return _h; }

/* touch -> pointer queue (RubyDung uses mouse buttons; map primary touch) */
static GameView *g_current;
- (void)didMoveToWindow { if (self.window) g_current = self; }
+ (GameView *)current { return g_current; }

- (void)touchesBegan:(NSSet *)ts withEvent:(UIEvent *)e {
    UITouch *t = [ts anyObject];
    if (t) { CGPoint p = [t locationInView:self]; [self pressAt:p down:YES]; }
}
- (void)touchesMoved:(NSSet *)ts withEvent:(UIEvent *)e {
    UITouch *t = [ts anyObject];
    if (t) { CGPoint p = [t locationInView:self]; [self pressAt:p down:YES]; }
}
- (void)touchesEnded:(NSSet *)ts withEvent:(UIEvent *)e { [self releaseTouch]; }
- (void)touchesCancelled:(NSSet *)ts withEvent:(UIEvent *)e { [self releaseTouch]; }

- (void)pressAt:(CGPoint)p down:(BOOL)down {
    extern void mcl_post_mouse(int,int,int,int,int);
    /* position event (button -1 signals move-only in our ring) then button0 */
    mcl_post_mouse((int)p.x, (int)(self.bounds.size.height - p.y), 0, -1, -1);
    mcl_post_mouse(0, 0, 0, 0, down ? 1 : 0);
}
- (void)releaseTouch {
    extern void mcl_post_mouse(int,int,int,int,int);
    mcl_post_mouse(0, 0, 0, 0, 0);
}
@end

/* C entry points consumed by liblwjgl glue (ios_glue.c externs) */
void mcl_gl_makeCurrent_pub(void) { [[GameView current] bindGL]; }
void mcl_gl_swap_pub(void) { [[GameView current] swapPresent]; }
void mcl_gl_size_pub(int *w, int *h) { GameView *v = [GameView current]; if (v) { *w = (int)v.surfW; *h = (int)v.surfH; } else { *w = 480; *h = 320; } }

UIView *mcl_make_game_view(void) {
    UIWindow *win = [[UIApplication sharedApplication] keyWindow];
    CGRect fr = win ? win.bounds : [UIScreen mainScreen].bounds;
    GameView *v = [[GameView alloc] initWithFrame:fr];
    if (win) {
        UIView *host = [[win rootViewController] view];
        /* hide the home UI so the game surface is visible */
        for (UIView *sub in host.subviews) { if (sub != v) sub.hidden = YES; }
        host.backgroundColor = [UIColor blackColor];
        [host addSubview:v];
        v.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        [host bringSubviewToFront:v];
    }
    return v;
}

/* C entry used by JavaLauncher (any thread safe) */
#include <dispatch/dispatch.h>
#import "controls_view_ios.h"
void mcl_install_game_view(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        mcl_make_game_view();
        [ControlsView install];   /* sits above the GL surface */
    });
}

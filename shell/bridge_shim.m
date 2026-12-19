/* bridge_shim.m - launcher-side exports consumed by liblwjgl (lwjgl/ios_glue.c)
 * via dyld (dylibs resolve main-executable symbols), plus GL/time/mem glue. */
#import <UIKit/UIKit.h>
#import <sys/sysctl.h>
#include <time.h>
#include <sys/time.h>
#include <string.h>
#import "game_view_ios.h"

int mcl_gl_makeCurrent(void) { [[GameView current] bindGL]; return 0; }
void mcl_gl_swapBuffers(void) { [[GameView current] swapPresent]; }
void mcl_gl_getSize(int *w, int *h) {
    GameView *v = [GameView current];
    if (v) { *w = (int)[v surfW]; *h = (int)[v surfH]; }
    else { *w = 480; *h = 320; }
}
void mcl_gl_getOrigin(int *x, int *y) { if (x) *x = 0; if (y) *y = 0; }
long long mcl_time_ns(void) {
    struct timeval tv; gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000000000LL + (long long)tv.tv_usec * 1000LL;
}
int mcl_memsize_mb(void) {
    unsigned long long mem = 0; size_t len = sizeof(mem);
    if (sysctlbyname("hw.memsize", &mem, &len, NULL, 0) != 0) return 512;
    return (int)(mem >> 20);
}

/* ---- input event rings (UIKit -> LWJGL2 queues) ---- */
#define KEY_EV_MAX 256
#define MSG_EV_MAX 256
typedef struct { unsigned short keycode; unsigned short character; int pressed; } key_ev;
typedef struct { int dx, dy, dz, button, pressed; } msg_ev;
static key_ev g_keyq[KEY_EV_MAX]; static int g_key_head, g_key_tail;
static msg_ev g_msgq[MSG_EV_MAX]; static int g_msg_head, g_msg_tail;
static char g_key_down[256];
static int g_mx, g_my, g_mwheel;

void mcl_post_key(unsigned short kc, unsigned short ch, int down) {
    int nh = (g_key_head + 1) % KEY_EV_MAX;
    if (nh != g_key_tail) { g_keyq[g_key_head].keycode = kc; g_keyq[g_key_head].character = ch;
        g_keyq[g_key_head].pressed = down; g_key_head = nh; }
    if (kc < 256) g_key_down[kc] = down ? 1 : 0;
}
void mcl_post_mouse(int dx, int dy, int dz, int button, int down) {
    /* button == -1 means "movement only": advance the absolute cursor by the
     * delta and still queue an event, otherwise LWJGL2's Mouse.poll sees no
     * change and the look-around axis stays dead. */
    if (button == -1) { g_mx += dx; g_my += dy; }
    int nh = (g_msg_head + 1) % MSG_EV_MAX;
    if (nh != g_msg_tail) { g_msgq[g_msg_head].dx = dx; g_msgq[g_msg_head].dy = dy;
        g_msgq[g_msg_head].dz = dz; g_msgq[g_msg_head].button = button;
        g_msgq[g_msg_head].pressed = down; g_msg_head = nh; }
    if (button == -2) { g_mwheel += dz; return; }
    if (button >= 0) { g_mx += dx; g_my += dy; }
}
int mcl_ev_key(unsigned int *out3) {
    if (g_key_tail == g_key_head) return 0;
    key_ev *e = &g_keyq[g_key_tail]; g_key_tail = (g_key_tail + 1) % KEY_EV_MAX;
    out3[0] = e->keycode; out3[1] = e->character; out3[2] = (unsigned)e->pressed; return 1;
}
int mcl_ev_mouse(int *out5) {
    if (g_msg_tail == g_msg_head) return 0;
    msg_ev *e = &g_msgq[g_msg_tail]; g_msg_tail = (g_msg_tail + 1) % MSG_EV_MAX;
    out5[0] = e->dx; out5[1] = e->dy; out5[2] = e->dz; out5[3] = e->button; out5[4] = e->pressed; return 1;
}
void mcl_ev_pos(int *x, int *y, int *w) { *x = g_mx; *y = g_my; *w = g_mwheel; }
int mcl_ev_key_down(int kc) { return (kc >= 0 && kc < 256) ? g_key_down[kc] : 0; }
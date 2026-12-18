/* bridge_shim.m - exports the mcl_* surface that lwjgl/ios_glue.c resolves
 * via dyld dynamic_lookup, backed by GameView + system info. */
#import <UIKit/UIKit.h>
#import <sys/sysctl.h>
#include <time.h>
#include <sys/time.h>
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
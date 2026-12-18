/* lwjgl-ios glue: implements the MacOSX* natives of LWJGL 2.9.4 against
 * the launcher's EAGL bridge (exported by name: mcl_*). armv7 / iOS 6.
 *
 * Java side is UNMODIFIED: Sys.IS_MACOSX is true (os.name=Mac OS X), so
 * Display/OpenGLHelper select MacOSXDisplay + MacOSXContextImplementation.
 * We fake the Cocoa world: window = the app's single UIView, peer ByteBuffer
 * = malloc'd struct pointer, events = ring buffers fed by the ObjC layer. */
#include <jni.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dlfcn.h>

/* ---- bridge into the launcher (shell/egl_bridge_ios.m / input_bridge_v3.c) ---- */
extern int  mcl_gl_makeCurrent(void);
extern void mcl_gl_swapBuffers(void);
extern void mcl_gl_getSize(int *w, int *h);
extern void mcl_gl_getOrigin(int *x, int *y);
extern long long mcl_time_ns(void);
extern int  mcl_memsize_mb(void);

/* event ring - the ObjC input layer pushes; we drain into LWJGL queues */
#define KEY_EV_MAX 256
#define MSG_EV_MAX 256
#define BTN_MASK_MAX 32

typedef struct { unsigned short keycode; unsigned short character; int pressed; } key_ev;
typedef struct { int dx, dy, dz, button, pressed; } msg_ev;

static key_ev g_keyq[KEY_EV_MAX]; static int g_key_head, g_key_tail;
static msg_ev g_msgq[MSG_EV_MAX]; static int g_msg_head, g_msg_tail;
static char g_key_down[256];
static char g_btn_down[BTN_MASK_MAX];
static int  g_mx, g_my, g_mz;
static int  g_focused = 1, g_active = 1, g_created = 0;

/* called from ObjC (UIKit) side */
void mcl_post_key(unsigned short kc, unsigned short ch, int down) {
    int nh = (g_key_head + 1) % KEY_EV_MAX;
    if (nh != g_key_tail) { g_keyq[g_key_head].keycode = kc; g_keyq[g_key_head].character = ch;
        g_keyq[g_key_head].pressed = down; g_key_head = nh; }
    if (kc < 256) g_key_down[kc] = down ? 1 : 0;
}
void mcl_post_mouse(int dx, int dy, int dz, int button, int down) {
    int nh = (g_msg_head + 1) % MSG_EV_MAX;
    if (nh != g_msg_tail) { g_msgq[g_msg_head].dx = dx; g_msgq[g_msg_head].dy = dy;
        g_msgq[g_msg_head].dz = dz; g_msgq[g_msg_head].button = button;
        g_msgq[g_msg_head].pressed = down; g_msg_head = nh; }
    g_mx += dx; g_my += dy; g_mz += dz;
    if (button >= 0 && button < BTN_MASK_MAX) g_btn_down[button] = down ? 1 : 0;
}

/* ---- window peer: ByteBuffer holds our state pointer ---- */
typedef struct { int x, y, w, h; char title[256]; int resizable; } win_state;

JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nCreateWindow
(JNIEnv *env, jclass c, jint x, jint y, jint w, jint h, jint mode,
 jboolean decorated, jboolean resizable, jboolean undecorated, jboolean fullScreen,
 jobject peerInfoRef, jobject drawable)
{
    win_state *s = (win_state *)calloc(1, sizeof(*s));
    mcl_gl_getSize(&s->w, &s->h);
    mcl_gl_getOrigin(&s->x, &s->y);
    s->resizable = resizable;
    g_created = 1;
    /* ByteBuffer direct of size 8 holding the pointer */
    return (*env)->NewDirectByteBuffer(env, s, 8);
}

static win_state *peer(JNIEnv *env, jobject buf) {
    return (win_state *)(*env)->GetDirectBufferAddress(env, buf);
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nDestroyWindow
(JNIEnv *env, jclass c, jobject buf) { free(peer(env, buf)); g_created = 0; }

JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetX
(JNIEnv *env, jclass c, jobject b) { return peer(env, b)->x; }
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetY
(JNIEnv *env, jclass c, jobject b) { return peer(env, b)->y; }
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetWidth
(JNIEnv *env, jclass c, jobject b) { return peer(env, b)->w; }
JNIEXPORT jint JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetHeight
(JNIEnv *env, jclass c, jobject b) { return peer(env, b)->h; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nSetTitle
(JNIEnv *env, jclass c, jobject b, jobject t) {
    const char *s = (*env)->GetStringUTFChars(env, t, 0);
    strncpy(peer(env, b)->title, s, 255); (*env)->ReleaseStringUTFChars(env, t, s);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nSetResizable
(JNIEnv *env, jclass c, jobject b, jboolean r) { peer(env, b)->resizable = r; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nResizeWindow
(JNIEnv *env, jclass c, jobject b, jint x, jint y, jint w, jint h) {
    win_state *s = peer(env, b); s->x = x; s->y = y; s->w = w; s->h = h;
    mcl_gl_getSize(&s->w, &s->h);
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nIsMiniaturized
(JNIEnv *env, jclass c, jobject b) { return 0; }
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nIsNativeMode
(JNIEnv *env, jclass c, jobject b) { return 1; }
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nIsFocused
(JNIEnv *env, jclass c, jobject b) { return g_focused; }
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nWasResized
(JNIEnv *env, jclass c, jobject b) { return 0; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nDestroyCALayer
(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_setGammaRamp
(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_restoreGamma
(JNIEnv *env, jclass c) { }
/* nGetDisplayModes / nGetCurrentDisplayMode: Java side uses
 * MacOSXDisplay.getAvailableDisplayModes via nGetDisplayModes(Object) -
 * provide single virtual mode (the UIView size). */
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetDisplayModes
(JNIEnv *env, jclass c, jobject consumer) { }
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetCurrentDisplayMode
(JNIEnv *env, jclass c) { return 0; }

/* ---- context ---- */
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nCreate
(JNIEnv *env, jclass c, jobject share, jobject attribs) {
    void *p = calloc(1, 8); return (*env)->NewDirectByteBuffer(env, p, 8);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nDestroy
(JNIEnv *env, jclass c, jobject p) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nMakeCurrent
(JNIEnv *env, jclass c, jobject p) { mcl_gl_makeCurrent(); }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nSwapBuffers
(JNIEnv *env, jclass c, jobject p) { mcl_gl_swapBuffers(); }
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nIsCurrent
(JNIEnv *env, jclass c, jobject p) { return 1; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nSetSwapInterval
(JNIEnv *env, jclass c, jobject p, jint i) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_setView
(JNIEnv *env, jclass c, jobject p, jobject v) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nUpdate
(JNIEnv *env, jclass c, jobject p) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_clearDrawable
(JNIEnv *env, jclass c, jobject p) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nReleaseCurrentContext
(JNIEnv *env, jclass c) { }
JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_getCGLShareGroup
(JNIEnv *env, jclass c, jobject p) { return 0; }

/* ---- GLContext ---- */
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_GLContext_nLoadOpenGLLibrary(JNIEnv *env, jclass c) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_GLContext_nUnloadOpenGLLibrary(JNIEnv *env, jclass c) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_GLContext_resetNativeStubs(JNIEnv *env, jclass c, jobject cls) { }
JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_GLContext_ngetFunctionAddress(JNIEnv *env, jclass c, jlong namePtr) {
    /* LWJGL2 passes a NUL-terminated char* function name in memory */
    void *fn = namePtr ? dlsym(RTLD_DEFAULT, (const char *)(void *)(long)namePtr) : 0;
    if (!fn) { void *g = dlopen("/System/Library/Frameworks/OpenGLES.framework/OpenGLES", RTLD_LAZY);
        if (g) fn = dlsym(g, (const char *)(void *)(long)namePtr); }
    return (jlong)(long)fn;
}

/* ---- peer infos (no-ops; everything is the single UIView surface) ---- */
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXPeerInfo_createHandle(JNIEnv *env, jclass c) {
    void *p = calloc(1, 16); return (*env)->NewDirectByteBuffer(env, p, 16);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPeerInfo_nDestroy(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPeerInfo_nChoosePixelFormat
(JNIEnv *env, jclass c, jobject b, jobject fmt, jboolean a, jboolean b2, jboolean c2, jboolean d2, jboolean e2) { }
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXCanvasPeerInfo_nInitHandle
(JNIEnv *env, jclass c, jobject a, jobject b, jobject d, jboolean e, jboolean f, jint g, jint h) {
    void *p = calloc(1, 16); return (*env)->NewDirectByteBuffer(env, p, 16);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXCanvasPeerInfo_nSetLayerBounds(JNIEnv *env, jclass c, jobject b, jint x, jint y, jint w, jint h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXCanvasPeerInfo_nSetLayerPosition(JNIEnv *env, jclass c, jobject b, jint x, jint y) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPbufferPeerInfo_nCreate(JNIEnv *env, jclass c, jobject b, jint w, jint h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPbufferPeerInfo_nDestroy(JNIEnv *env, jclass c, jobject b) { }

/* ---- native keyboard/mouse registration (Carbon listeners - we no-op,
 *      events arrive via mcl_post_* from the UIKit input bridge) ---- */
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeKeyboard_nRegisterKeyListener(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeKeyboard_nUnregisterKeyListener(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nGrabMouse(JNIEnv *env, jclass c, jboolean g) { }
JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nCreateCursor(JNIEnv *env, jclass c, jobject buf, jint h, jint w, jint px, jint py, jint hotX, jobject img, jint hotY, jobject img2, jint flags) { return 1; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nDestroyCursor(JNIEnv *env, jclass c, jlong h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nSetCursor(JNIEnv *env, jclass c, jlong h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nSetCursorPosition(JNIEnv *env, jclass c, jobject b, jint x, jint y) { g_mx = x; g_my = y; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nRegisterMouseListener(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nUnregisterMouseListener(JNIEnv *env, jclass c, jobject b) { }

/* ---- input (Keyboard/Mouse event queues) ---- */
JNIEXPORT jboolean JNICALL Java_org_lwjgl_input_Keyboard_nNextKeyboardEvent
(JNIEnv *env, jclass c, jobject keyBuffer, jboolean doQueue, jboolean doTranslate) {
    if (g_key_tail == g_key_head) return 0;
    key_ev *e = &g_keyq[g_key_tail]; g_key_tail = (g_key_tail + 1) % KEY_EV_MAX;
    unsigned int *p = (unsigned int *)(*env)->GetDirectBufferAddress(env, keyBuffer);
    if (p) { p[0] = e->keycode; p[1] = e->character; p[2] = e->pressed; }
    return 1;
}
JNIEXPORT jbooleanArray JNICALL Java_org_lwjgl_input_Keyboard_nGetKeyData
(JNIEnv *env, jclass c, jobject keyCounters) {
    jsize n = (*env)->GetArrayLength(env, keyCounters);
    jint *cnt = (*env)->GetIntArrayElements(env, keyCounters, 0);
    jbooleanArray out = (*env)->NewBooleanArray(env, n);
    if (out) {
        jboolean *vals = (*env)->GetBooleanArrayElements(env, out, 0);
        int i; for (i = 0; i + 1 < n; i += 2) { vals[i/2] = g_key_down[(cnt[i]) & 0xFF]; }
        (*env)->ReleaseBooleanArrayElements(env, out, vals, 0);
    }
    (*env)->ReleaseIntArrayElements(env, keyCounters, cnt, JNI_ABORT);
    return out;
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_input_Mouse_nNextMouseEvent
(JNIEnv *env, jclass c, jobject buttonCounters, jboolean ignoreMouseWheel, jobject argBuffer) {
    if (g_msg_tail == g_msg_head) return 0;
    msg_ev *e = &g_msgq[g_msg_tail]; g_msg_tail = (g_msg_tail + 1) % MSG_EV_MAX;
    if (argBuffer) {
        int *p = (int *)(*env)->GetDirectBufferAddress(env, argBuffer);
        if (p) { p[0] = e->dx; p[1] = e->dy; p[2] = e->dz; p[3] = e->button; p[4] = e->pressed; }
    }
    return 1;
}
JNIEXPORT jint JNICALL Java_org_lwjgl_input_Mouse_nGetX(JNIEnv *env, jclass c, jobject b) { return g_mx; }
JNIEXPORT jint JNICALL Java_org_lwjgl_input_Mouse_nGetY(JNIEnv *env, jclass c, jobject b) { return g_my; }
JNIEXPORT jint JNICALL Java_org_lwjgl_input_Mouse_nGetDWheel(JNIEnv *env, jclass c, jobject b) { return g_mz; }
JNIEXPORT void JNICALL Java_org_lwjgl_input_Mouse_nSetClip(JNIEnv *env, jclass c, jobject b, jboolean clip) { }
JNIEXPORT jboolean JNICALL Java_org_lwjgl_input_Mouse_nIsClipMouseCoordinatesToWindow(JNIEnv *env, jclass c, jobject b) { return 0; }
JNIEXPORT void JNICALL Java_org_lwjgl_input_Mouse_nSetCursorPosition(JNIEnv *env, jclass c, jobject b, jint x, jint y) { g_mx = x; g_my = y; }

/* ---- sys ---- */
JNIEXPORT jlong JNICALL Java_org_lwjgl_System_SysUtil_nGetCurrentTime(JNIEnv *env, jclass c) { return (jlong)mcl_time_ns(); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_System_SysUtil_nGetMemorySize(JNIEnv *env, jclass c) { return (jlong)mcl_memsize_mb() * 1024 * 1024; }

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

/* event ring lives in the launcher binary (dyld resolves these from the
 * already-loaded main executable); we only consume. */
extern int mcl_ev_key(unsigned int *out3);        /* keycode, char, pressed */
extern int mcl_ev_mouse(int *out5);               /* dx, dy, dz, button, pressed */
extern void mcl_ev_pos(int *x, int *y, int *wheel);
extern int mcl_ev_key_down(int kc);
static int g_focused = 1, g_created = 0;
#define BTN_MASK_MAX 32

/* ---- window peer ----
 * LWJGL2 convention: the returned ByteBuffer *contents* hold a pointer to the
 * real native struct (common.h: get_ptr() = *(void**)GetDirectBufferAddress(b)).
 * Handing back NewDirectByteBuffer(struct) instead makes every later call
 * dereference struct bytes as a pointer -> wild address, SIGSEGV on device. */
typedef struct { int x, y, w, h; char title[256]; int resizable; } win_state;

static jobject new_ptr_buffer(JNIEnv *env, void *p) {
    void **slot = (void **)malloc(sizeof(void *));
    *slot = p;
    return (*env)->NewDirectByteBuffer(env, slot, sizeof(void *));
}
static void *deref_ptr(JNIEnv *env, jobject b) {
    void **slot;
    if (!b) return NULL;
    slot = (void **)(*env)->GetDirectBufferAddress(env, b);
    return slot ? *slot : NULL;
}

/* descriptor: (IIIIZZZZZZLjava/nio/ByteBuffer;Ljava/nio/ByteBuffer;)
 *            -> 4 ints, 6 booleans, 2 buffers. Getting this arity wrong makes
 *            dyld hand us garbage in the object registers (SIGSEGV on device). */
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nCreateWindow
(JNIEnv *env, jclass c, jint x, jint y, jint w, jint h,
 jboolean decorated, jboolean resizable, jboolean undecorated,
 jboolean fullscreen, jboolean vsync, jboolean grab,
 jobject peerInfoRef, jobject drawable)
{
    win_state *s = (win_state *)calloc(1, sizeof(*s));
    (void)x; (void)y; (void)w; (void)h;
    (void)decorated; (void)undecorated; (void)fullscreen; (void)vsync; (void)grab;
    mcl_gl_getSize(&s->w, &s->h);
    mcl_gl_getOrigin(&s->x, &s->y);
    s->resizable = resizable;
    g_created = 1;
    return new_ptr_buffer(env, s);
}

static win_state *peer(JNIEnv *env, jobject buf) {
    return (win_state *)deref_ptr(env, buf);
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
(JNIEnv *env, jclass c, jobject b, jobject titleBuf) {
    win_state *s = peer(env, b);
    char *p = s ? s->title : NULL;
    const char *src = titleBuf ? (const char *)(*env)->GetDirectBufferAddress(env, titleBuf) : NULL;
    if (p && src) { strncpy(p, src, 255); p[255] = 0; }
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
/* nGetDisplayModes(List) / nGetCurrentDisplayMode(): LWJGL2 hands us an ArrayList
 * to fill, and Display.create() dereferences current_mode - returning NULL here is
 * exactly what produced the on-device NPE at Display.getWindowX (line 269).
 * Build real org.lwjgl.opengl.DisplayMode(w, h, bpp, freq) objects via JNI. */
static jobject make_display_mode(JNIEnv *env, int w, int h) {
    jclass dm = (*env)->FindClass(env, "org/lwjgl/opengl/DisplayMode");
    if (!dm) { (*env)->ExceptionClear(env); return NULL; }
    jmethodID ctor = (*env)->GetMethodID(env, dm, "<init>", "(IIII)V");
    if (!ctor) { (*env)->ExceptionClear(env); return NULL; }
    return (*env)->NewObject(env, dm, ctor, w, h, 32, 60);
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetDisplayModes
(JNIEnv *env, jclass c, jobject list) {
    if (!list) return;
    int w = 480, h = 320;
    mcl_gl_getSize(&w, &h);
    if (w <= 0) w = 480;
    if (h <= 0) h = 320;
    jclass lc = (*env)->GetObjectClass(env, list);
    jmethodID add = (*env)->GetMethodID(env, lc, "add", "(Ljava/lang/Object;)Z");
    if (!add) { (*env)->ExceptionClear(env); return; }
    jobject dm = make_display_mode(env, w, h);
    if (dm) (*env)->CallBooleanMethod(env, list, add, dm);
}
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXDisplay_nGetCurrentDisplayMode
(JNIEnv *env, jclass c) {
    int w = 480, h = 320;
    mcl_gl_getSize(&w, &h);
    if (w <= 0) w = 480;
    if (h <= 0) h = 320;
    return make_display_mode(env, w, h);
}

/* ---- context ---- */
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nCreate
(JNIEnv *env, jclass c, jobject share, jobject attribs) {
    return new_ptr_buffer(env, calloc(1, 16));
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nDestroy
(JNIEnv *env, jclass c, jobject p) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nMakeCurrent
(JNIEnv *env, jclass c, jobject p) { mcl_gl_makeCurrent(); }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXContextImplementation_nSwapBuffers
(JNIEnv *env, jclass c, jobject p) {
    mcl_gl_swapBuffers();
    /* one pump per presented frame: drains the UIKit ring into LWJGL2's queues */
    call_iosinput_void(env, "pump", "()V", NULL);
}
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
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_GLContext_resetNativeStubs(JNIEnv *env, jclass c, jobject cls) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_GLContext_nLoadOpenGLLibrary(JNIEnv *env, jclass c) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_GLContext_nUnloadOpenGLLibrary(JNIEnv *env, jclass c) { }
/* GLES1 lacks many desktop GL11 entry points (glAccum, glEvalCoord, glIndex,
 * glMap1/2, glPassThrough, glRect, glRenderMode, glSelectBuffer, glClipPlane,
 * glLineStipple, glPushClientAttrib, ...). ContextCapabilities
 * .GL11_initNativeFunctionAddresses() ANDs the non-zero test over ALL of them -
 * the very first one, glAccum, is missing on GLES1, so the whole check failed
 * with "GL11 not supported". Hand back a harmless no-op address instead: under
 * AAPCS the caller passes the first 4 args in registers and cleans the stack, so
 * calling a zero-arg function is safe, and these paths are never used by
 * RubyDung / MC <=1.6. Real entry points still resolve to the GPU driver. */
static void mcl_gl_noop(void) { }

JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_GLContext_ngetFunctionAddress(JNIEnv *env, jclass c, jlong namePtr) {
    /* LWJGL2 passes a NUL-terminated function name in native memory.
     * iOS 6 dyld1 does not reliably honour RTLD_DEFAULT, and some exports carry a
     * leading underscore, so: cached dlopen handle, then both spellings. */
    static void *h = NULL;
    const char *name = namePtr ? (const char *)(void *)(long)namePtr : NULL;
    void *fn = NULL;
    char underscored[128];
    if (!name) return 0;
    if (!h) {
        h = dlopen("/System/Library/Frameworks/OpenGLES.framework/OpenGLES", RTLD_LAZY);
        if (!h) h = RTLD_DEFAULT;
    }
    fn = dlsym(h, name);
    if (!fn) {
        snprintf(underscored, sizeof(underscored), "_%s", name);
        fn = dlsym(h, underscored);
    }
    if (!fn) fn = dlsym(RTLD_DEFAULT, name);
    if (!fn) fn = (void *)mcl_gl_noop;
    return (jlong)(intptr_t)fn;
}

/* ---- peer infos (no-ops; everything is the single UIView surface) ---- */
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXPeerInfo_createHandle(JNIEnv *env, jclass c) {
    return new_ptr_buffer(env, calloc(1, 16));
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPeerInfo_nDestroy(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPeerInfo_nChoosePixelFormat
(JNIEnv *env, jclass c, jobject b, jobject fmt, jboolean a, jboolean b2, jboolean c2, jboolean d2, jboolean e2) { }
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_MacOSXCanvasPeerInfo_nInitHandle
(JNIEnv *env, jclass c, jobject a, jobject b, jobject d, jboolean e, jboolean f, jint g, jint h) {
    return new_ptr_buffer(env, calloc(1, 16));
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXCanvasPeerInfo_nSetLayerBounds(JNIEnv *env, jclass c, jobject b, jint x, jint y, jint w, jint h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXCanvasPeerInfo_nSetLayerPosition(JNIEnv *env, jclass c, jobject b, jint x, jint y) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPbufferPeerInfo_nCreate(JNIEnv *env, jclass c, jobject b, jint w, jint h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXPbufferPeerInfo_nDestroy(JNIEnv *env, jclass c, jobject b) { }

/* ---- native keyboard/mouse registration (Carbon listeners - we no-op,
 *      events arrive via mcl_post_* from the UIKit input bridge) ---- */
/* ---- input bridge: capture the queue objects, then pump every frame ---- */
static void call_iosinput_void(JNIEnv *env, const char *method, const char *sig, jobject arg) {
    jclass cls = (*env)->FindClass(env, "org/lwjgl/opengl/IosInput");
    if (!cls) { (*env)->ExceptionClear(env); return; }
    jmethodID mid = (*env)->GetStaticMethodID(env, cls, method, sig);
    if (mid) (*env)->CallStaticVoidMethod(env, cls, mid, arg);
    else (*env)->ExceptionClear(env);
}

JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeKeyboard_nRegisterKeyListener(JNIEnv *env, jobject self, jobject b) {
    call_iosinput_void(env, "attachKeyboard", "(Ljava/lang/Object;)V", self);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeKeyboard_nUnregisterKeyListener(JNIEnv *env, jobject self, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nGrabMouse(JNIEnv *env, jclass c, jboolean g) { }
/* descriptor: (IIIIILjava/nio/IntBuffer;ILjava/nio/IntBuffer;I)J */
JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nCreateCursor
(JNIEnv *env, jclass c, jint a, jint b, jint d, jint e, jint f,
 jobject img1, jint g, jobject img2, jint h) { return 1; }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nDestroyCursor(JNIEnv *env, jclass c, jlong h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nSetCursor(JNIEnv *env, jclass c, jlong h) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nSetCursorPosition(JNIEnv *env, jclass c, jobject b, jint x, jint y) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nRegisterMouseListener(JNIEnv *env, jobject self, jobject b) {
    call_iosinput_void(env, "attachMouse", "(Ljava/lang/Object;)V", self);
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_MacOSXNativeMouse_nUnregisterMouseListener(JNIEnv *env, jobject self, jobject b) { }

/* ================= IosInput native ring accessors =================
 * The Java bridge (org.lwjgl.opengl.IosInput) drains the launcher-side event
 * rings each frame and feeds LWJGL2's MacOSXNativeKeyboard/Mouse queues. */
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_IosInput_nNextKey
(JNIEnv *env, jclass c, jintArray out3) {
    unsigned int v[3];
    if (!mcl_ev_key(v)) return 0;
    (*env)->SetIntArrayRegion(env, out3, 0, 3, (const jint *)v);
    return 1;
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_opengl_IosInput_nNextMouse
(JNIEnv *env, jclass c, jintArray out5) {
    int v[5];
    if (!mcl_ev_mouse(v)) return 0;
    (*env)->SetIntArrayRegion(env, out5, 0, 5, v);
    return 1;
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_IosInput_nPos
(JNIEnv *env, jclass c, jintArray out3) {
    int v[3];
    mcl_ev_pos(&v[0], &v[1], &v[2]);
    (*env)->SetIntArrayRegion(env, out3, 0, 3, v);
}
JNIEXPORT jlong JNICALL Java_org_lwjgl_opengl_IosInput_nNow(JNIEnv *env, jclass c) {
    return (jlong) mcl_time_ns();
}

/* ---- input (Keyboard/Mouse event queues) ---- */
JNIEXPORT jboolean JNICALL Java_org_lwjgl_input_Keyboard_nNextKeyboardEvent
(JNIEnv *env, jclass c, jobject keyBuffer, jboolean doQueue, jboolean doTranslate) {
    unsigned int buf[3];
    if (!mcl_ev_key(buf)) return 0;
    unsigned int *p = (unsigned int *)(*env)->GetDirectBufferAddress(env, keyBuffer);
    if (p) { p[0] = buf[0]; p[1] = buf[1]; p[2] = buf[2]; }
    return 1;
}
JNIEXPORT jbooleanArray JNICALL Java_org_lwjgl_input_Keyboard_nGetKeyData
(JNIEnv *env, jclass c, jobject keyCounters) {
    jsize n = (*env)->GetArrayLength(env, keyCounters);
    jint *cnt = (*env)->GetIntArrayElements(env, keyCounters, 0);
    jbooleanArray out = (*env)->NewBooleanArray(env, n);
    if (out) {
        jboolean *vals = (*env)->GetBooleanArrayElements(env, out, 0);
        int i; for (i = 0; i + 1 < n; i += 2) { vals[i/2] = mcl_ev_key_down(cnt[i] & 0xFF); }
        (*env)->ReleaseBooleanArrayElements(env, out, vals, 0);
    }
    (*env)->ReleaseIntArrayElements(env, keyCounters, cnt, JNI_ABORT);
    return out;
}
JNIEXPORT jboolean JNICALL Java_org_lwjgl_input_Mouse_nNextMouseEvent
(JNIEnv *env, jclass c, jobject buttonCounters, jboolean ignoreMouseWheel, jobject argBuffer) {
    int ev5[5];
    if (!mcl_ev_mouse(ev5)) return 0;
    if (argBuffer) {
        int *p = (int *)(*env)->GetDirectBufferAddress(env, argBuffer);
        if (p) { p[0] = ev5[0]; p[1] = ev5[1]; p[2] = ev5[2]; p[3] = ev5[3]; p[4] = ev5[4]; }
    }
    return 1;
}
JNIEXPORT jint JNICALL Java_org_lwjgl_input_Mouse_nGetX(JNIEnv *env, jclass c, jobject b) { int x,y,w; mcl_ev_pos(&x,&y,&w); return x; }
JNIEXPORT jint JNICALL Java_org_lwjgl_input_Mouse_nGetY(JNIEnv *env, jclass c, jobject b) { int x,y,w; mcl_ev_pos(&x,&y,&w); return y; }
JNIEXPORT jint JNICALL Java_org_lwjgl_input_Mouse_nGetDWheel(JNIEnv *env, jclass c, jobject b) { int x,y,w; mcl_ev_pos(&x,&y,&w); return w; }
JNIEXPORT void JNICALL Java_org_lwjgl_input_Mouse_nSetClip(JNIEnv *env, jclass c, jobject b, jboolean clip) { }
JNIEXPORT jboolean JNICALL Java_org_lwjgl_input_Mouse_nIsClipMouseCoordinatesToWindow(JNIEnv *env, jclass c, jobject b) { return 0; }
JNIEXPORT void JNICALL Java_org_lwjgl_input_Mouse_nSetCursorPosition(JNIEnv *env, jclass c, jobject b, jint x, jint y) { }

/* ---- sys ---- */
JNIEXPORT jlong JNICALL Java_org_lwjgl_System_SysUtil_nGetCurrentTime(JNIEnv *env, jclass c) { return (jlong)mcl_time_ns(); }
JNIEXPORT jlong JNICALL Java_org_lwjgl_System_SysUtil_nGetMemorySize(JNIEnv *env, jclass c) { return (jlong)mcl_memsize_mb() * 1024 * 1024; }

/* Build marker: greppable in the binary so a stale pack is never mistaken for
 * a fresh one when reading device logs. */
const char mcl_lwjgl_build[] = "lwjgl-ios 2026-12-19e noop-address-fallback";

/* ================= generic LWJGL2 core natives (init path) =================
 * Discovered on-device: UnsatisfiedLinkError org.lwjgl.DefaultSysImplementation
 * .getPointerSize()I - Sys.<clinit> needs these before Display ever runs. */
JNIEXPORT jint JNICALL Java_org_lwjgl_DefaultSysImplementation_getPointerSize(JNIEnv *env, jclass c) { return 4; }
JNIEXPORT jint JNICALL Java_org_lwjgl_DefaultSysImplementation_getJNIVersion(JNIEnv *env, jclass c) { return 25; }
JNIEXPORT void JNICALL Java_org_lwjgl_DefaultSysImplementation_setDebug(JNIEnv *env, jclass c, jboolean d) { }
JNIEXPORT void JNICALL Java_org_lwjgl_DefaultSysImplementation_alert(JNIEnv *env, jclass c, jstring t, jstring m) { }

/* BufferUtils: address of a direct buffer + zero range */
JNIEXPORT jlong JNICALL Java_org_lwjgl_BufferUtils_getBufferAddress(JNIEnv *env, jclass c, jobject buf) {
    return (jlong)(intptr_t)(*env)->GetDirectBufferAddress(env, buf);
}
JNIEXPORT void JNICALL Java_org_lwjgl_BufferUtils_zeroBuffer0(JNIEnv *env, jclass c, jobject buf, jlong offset, jlong length) {
    char *base = (char *)(*env)->GetDirectBufferAddress(env, buf);
    if (base) memset(base + (size_t)offset, 0, (size_t)length);
}

/* GLContext stub reset: our GL entry points ignore the passed function address,
 * so clearing them is a no-op. */

/* AWT surface lock: only used by Pbuffer/Drawable sharing; single surface here. */
JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_AWTSurfaceLock_createHandle(JNIEnv *env, jclass c) {
    return new_ptr_buffer(env, calloc(1, 8));
}
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_AWTSurfaceLock_nUnlock(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_AWTSurfaceLock_nLockRead(JNIEnv *env, jclass c, jobject b) { }
JNIEXPORT void JNICALL Java_org_lwjgl_opengl_AWTSurfaceLock_nLockWrite(JNIEnv *env, jclass c, jobject b) { }

/* ================= GL_VERSION interception =================
 * LWJGL2 parses the leading number of glGetString(GL_VERSION). On GLES1 that
 * string is "OpenGL ES 1.1 CM ...", which parses as major version 0 and makes
 * ContextCapabilities.initAllStubs throw "GL11 not supported". Report a
 * desktop-equivalent level instead: the GLES1 fixed-function pipeline covers
 * what GL 1.5 advertised (multitexture, cube maps, vertex/texture arrays,
 * fog, blending), which is exactly what RubyDung and MC <=1.6 use. */
#define MCL_GL_VENDOR     0x1F00
#define MCL_GL_RENDERER   0x1F01
#define MCL_GL_VERSION    0x1F02
#define MCL_GL_EXTENSIONS 0x1F03

typedef const char *(*mcl_getstring_t)(unsigned int);
static mcl_getstring_t mcl_real_glGetString(void) {
    static mcl_getstring_t p = NULL;
    if (!p) {
        void *h = dlopen("/System/Library/Frameworks/OpenGLES.framework/OpenGLES", RTLD_LAZY);
        if (h) p = (mcl_getstring_t)dlsym(h, "glGetString");
    }
    return p;
}

JNIEXPORT jobject JNICALL Java_org_lwjgl_opengl_GL11_nglGetString
(JNIEnv *env, jclass c, jint name, jlong ptr) {
    const char *s = NULL;
    switch ((unsigned)name) {
        case MCL_GL_VERSION:  s = "1.5.0 iOS6-GLES1 (mclauncher)"; break;
        case MCL_GL_RENDERER: s = "PowerVR SGX535 GLES1"; break;
        case MCL_GL_VENDOR:   s = "Apple Inc."; break;
        default: {
            mcl_getstring_t f = mcl_real_glGetString();
            if (f) s = f((unsigned)name);
            break;
        }
    }
    return s ? (*env)->NewStringUTF(env, s) : NULL;
}

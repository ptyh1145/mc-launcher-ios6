/* IosInput - input injection bridge for the iOS port.
 *
 * LWJGL 2.9.4 on macOS does not poll events through native methods; instead the
 * Carbon handlers in liblwjgl call back into Java:
 *     MacOSXNativeKeyboard.putKeyboardEvent(int code, byte state, int ch, long nanos, boolean repeat)
 *     MacOSXNativeMouse.putMouseEventWithCoords(byte button, byte state, int x, int y, int dwheel, long nanos)
 * We have no Carbon, so UIKit feeds an event ring in the launcher binary and this
 * class drains it each frame (called from nSwapBuffers) and pushes it into the
 * queues exactly like the original native code did.
 *
 * Lives in org.lwjgl.opengl so it can reach the package/protected members. */
package org.lwjgl.opengl;

import java.nio.ByteBuffer;

public final class IosInput {

    private static MacOSXNativeKeyboard keyboard;
    private static MacOSXNativeMouse mouse;

    private IosInput() { }

    /* called from JNI during nRegisterKeyListener / nRegisterMouseListener */
    public static void attachKeyboard(Object k) {
        if (k instanceof MacOSXNativeKeyboard) keyboard = (MacOSXNativeKeyboard) k;
    }

    public static void attachMouse(Object m) {
        if (m instanceof MacOSXNativeMouse) mouse = (MacOSXNativeMouse) m;
    }

    /* ---- native ring access (implemented in lwjgl/ios_glue.c) ---- */
    private static native boolean nNextKey(int[] out3);      /* code, char, pressed */
    private static native boolean nNextMouse(int[] out5);    /* dx, dy, dz, button, pressed */
    private static native void nPos(int[] out3);             /* abs x, abs y, wheel */
    private static native long nNow();

    /** Drain everything queued since the last frame. Called once per swap. */
    public static void pump() {
        int[] k = new int[3];
        int guard = 0;
        while (keyboard != null && nNextKey(k) && guard++ < 64) {
            /* LWJGL2 key state: 1 = pressed, 0 = released */
            keyboard.putKeyboardEvent(k[0], (byte) (k[2] != 0 ? 1 : 0), k[1], nNow(), false);
        }
        int[] m = new int[5];
        int[] pos = new int[3];
        guard = 0;
        while (mouse != null && nNextMouse(m) && guard++ < 64) {
            nPos(pos);
            /* button -1 marks a pure move event (no button change) */
            int button = m[3];
            int state = m[4];
            mouse.putMouseEventWithCoords((byte) (button < 0 ? 0 : button),
                                          (byte) (button < 0 ? 0 : state),
                                          pos[0], pos[1], pos[2], nNow());
        }
    }
}

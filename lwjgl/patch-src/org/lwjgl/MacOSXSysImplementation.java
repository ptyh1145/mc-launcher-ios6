/* Drop-in replacement for LWJGL 2.9.4's org.lwjgl.MacOSXSysImplementation.
 * Original static block calls java.awt.Toolkit.getDefaultToolkit() - our JDK8
 * has NO libawt (AWT natives stripped for iOS), so that throws and kills
 * Display.<clinit>. This version keeps the same contract, no AWT, no Apple eio. */
package org.lwjgl;

final class MacOSXSysImplementation extends J2SESysImplementation {
    public int getRequiredJNIVersion() { return 25; }
    public boolean openURL(String url) { return false; }
}

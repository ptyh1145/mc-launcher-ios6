/* ios.awt.IOSGraphicsEnvironment - pure-Java GraphicsEnvironment for iOS.
 * Selected with -Djava.awt.graphicsenv=ios.awt.IOSGraphicsEnvironment so
 * java.awt.GraphicsEnvironment never touches the Cocoa CGraphicsEnvironment
 * (which needs libawt_lwawt / AppKit, absent on iOS). */
package ios.awt;

import java.awt.Font;
import java.awt.Graphics2D;
import java.awt.GraphicsDevice;
import java.awt.GraphicsEnvironment;
import java.awt.HeadlessException;
import java.awt.image.BufferedImage;
import java.util.Locale;

public final class IOSGraphicsEnvironment extends GraphicsEnvironment {

    public IOSGraphicsEnvironment() { }

    public GraphicsDevice[] getScreenDevices() { throw new HeadlessException("iOS: no screen devices"); }
    public GraphicsDevice getDefaultScreenDevice() { throw new HeadlessException("iOS: no screen devices"); }

    /* BufferedImage.createGraphics() does NOT route through here in JDK8
       (it uses the image's GraphicsConfig), so this stays unsupported. */
    public Graphics2D createGraphics(BufferedImage bi) { throw new HeadlessException("iOS: no GE.createGraphics"); }

    public Font[] getAllFonts() { return new Font[0]; }
    public String[] getAvailableFontFamilyNames() { return new String[0]; }
    public String[] getAvailableFontFamilyNames(Locale l) { return new String[0]; }
}

/* ios.awt.IOSToolkit - pure-Java java.awt.Toolkit for iOS (no lwawt/Cocoa).
 * Selected with -Dawt.toolkit=ios.awt.IOSToolkit. Only the queries LWJGL2 and
 * Minecraft actually make are answered for real; every windowing call fails
 * cleanly with HeadlessException instead of a native crash. */
package ios.awt;

import java.awt.*;
import java.awt.datatransfer.Clipboard;
import java.awt.dnd.DragGestureEvent;
import java.awt.dnd.peer.DragSourceContextPeer;
import java.awt.dnd.InvalidDnDOperationException;
import java.awt.font.TextAttribute;
import java.awt.im.InputMethodHighlight;
import java.awt.image.ColorModel;
import java.awt.image.ImageObserver;
import java.awt.image.ImageProducer;
import java.awt.peer.*;
import java.net.URL;
import java.util.Map;
import java.util.Properties;

public final class IOSToolkit extends Toolkit {

    private static final String P = "mcl.screen.";

    private static int prop(String key, int def) {
        try {
            String v = System.getProperty(P + key);
            if (v != null) return Integer.parseInt(v.trim());
        } catch (Throwable ignored) { }
        return def;
    }

    private final int width = prop("width", 480);
    private final int height = prop("height", 320);
    private final int dpi = prop("dpi", 160);

    /* ---- what LWJGL / MC ask ---- */
    public Dimension getScreenSize() { return new Dimension(width, height); }
    public int getScreenResolution() { return dpi; }
    public ColorModel getColorModel() { return ColorModel.getRGBdefault(); }
    public void sync() { }
    public void beep() { }
    public String[] getFontList() { return new String[0]; }
    public FontMetrics getFontMetrics(Font f) { return FM.forFont(f); }
    public Toolkit getSystemEventLoop() { return this; }

    /* images: AWT Toolkit delegates to MediaTracker-free producers we don't have;
       MC decodes PNG through ImageIO, never through Toolkit.getImage. */
    public Image getImage(String name) { throw new HeadlessException("no AWT image loader"); }
    public Image getImage(URL url) { throw new HeadlessException("no AWT image loader"); }
    public Image createImage(String name) { throw new HeadlessException("no AWT image loader"); }
    public Image createImage(URL url) { throw new HeadlessException("no AWT image loader"); }
    public Image createImage(ImageProducer producer) { return new java.awt.image.BufferedImage(1, 1, java.awt.image.BufferedImage.TYPE_INT_ARGB); }
    public Image createImage(byte[] imagedata, int imageoffset, int imagelength) {
        throw new HeadlessException("no AWT image loader");
    }
    public boolean prepareImage(Image image, int w, int h, ImageObserver o) { return true; }
    public int checkImage(Image image, int w, int h, ImageObserver o) { return ImageObserver.ABORT | ImageObserver.ERROR; }

    public Clipboard getSystemClipboard() { throw new HeadlessException("no clipboard peer"); }
    public PrintJob getPrintJob(Frame frame, String jobtitle, Properties props) { return null; }
    public Map<TextAttribute, ?> mapInputMethodHighlight(InputMethodHighlight imh) { return null; }
    public boolean isModalityTypeSupported(Dialog.ModalityType mt) { return false; }
    public boolean isModalExclusionTypeSupported(Dialog.ModalExclusionType met) { return false; }

    protected EventQueue getSystemEventQueueImpl() { return new EventQueue(); }
    public DragSourceContextPeer createDragSourceContextPeer(DragGestureEvent dge)
            throws InvalidDnDOperationException {
        throw new InvalidDnDOperationException("headless");
    }

    /* ---- peers: all unsupported ---- */
    protected ButtonPeer createButton(Button t) { throw headless(); }
    protected TextFieldPeer createTextField(TextField t) { throw headless(); }
    protected LabelPeer createLabel(Label l) { throw headless(); }
    protected ListPeer createList(List l) { throw headless(); }
    protected CheckboxPeer createCheckbox(Checkbox c) { throw headless(); }
    protected ScrollbarPeer createScrollbar(Scrollbar s) { throw headless(); }
    protected ScrollPanePeer createScrollPane(ScrollPane s) { throw headless(); }
    protected TextAreaPeer createTextArea(TextArea t) { throw headless(); }
    protected ChoicePeer createChoice(Choice c) { throw headless(); }
    protected FramePeer createFrame(Frame f) { throw headless(); }
    protected CanvasPeer createCanvas(Canvas c) { throw headless(); }
    protected PanelPeer createPanel(Panel p) { throw headless(); }
    protected WindowPeer createWindow(Window w) { throw headless(); }
    protected DialogPeer createDialog(Dialog d) { throw headless(); }
    protected MenuBarPeer createMenuBar(MenuBar mb) { throw headless(); }
    protected MenuPeer createMenu(Menu m) { throw headless(); }
    protected PopupMenuPeer createPopupMenu(PopupMenu pm) { throw headless(); }
    protected MenuItemPeer createMenuItem(MenuItem mi) { throw headless(); }
    protected FileDialogPeer createFileDialog(FileDialog fd) { throw headless(); }
    protected CheckboxMenuItemPeer createCheckboxMenuItem(CheckboxMenuItem cmi) { throw headless(); }
    protected DesktopPeer createDesktopPeer(Desktop d) { throw headless(); }
    protected FontPeer getFontPeer(String name, int style) { throw headless(); }

    private static HeadlessException headless() {
        return new HeadlessException("iOS launcher: AWT windowing unavailable");
    }

    /* Minimal FontMetrics: constant metrics, enough for anyone who merely asks. */
    static final class FM extends FontMetrics {
        private static FM cached;
        private static int cachedSize = -1;
        static FM forFont(Font f) {
            int size = f == null ? 10 : f.getSize();
            if (cached == null || cachedSize != size) { cached = new FM(f == null ? new Font("SansSerif", Font.PLAIN, size) : f); cachedSize = size; }
            return cached;
        }
        private final int px;
        private FM(Font f) { super(f); px = f.getSize(); }
        public int getMaxAscent() { return px; }
        public int getMaxDescent() { return px / 4; }
        public int getMaxAscent(int c) { return px; }
        public int getAscent() { return px; }
        public int getAscent(int c) { return px; }
        public int getDescent() { return px / 4; }
        public int getDescent(int c) { return px / 4; }
        public int getLeading() { return 0; }
        public int getHeight() { return px + px / 2; }
        public int getLinespace() { return px + px / 2; }
        public int charWidth(int c) { return px / 2; }
        public int charWidth(char c) { return px / 2; }
        public int bytesWidth(byte[] data, int off, int len) { return len * px / 2; }
        public int getWidth(String str) { return str.length() * px / 2; }
        public int getWidth(char c) { return px / 2; }
        public int getWidth(int c) { return px / 2; }
        public int[] getWidths() { return new int[256]; }
        public Font getFont() { return super.getFont(); }
        public String toString() { return "ios.awt.IOSToolkit.FontMetrics"; }
    }


}

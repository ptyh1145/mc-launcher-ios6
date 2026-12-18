package ios.launch;

/** Receives the redirected JOptionPane.showMessageDialog call from the patched
 *  RubyDung.run() catch block and prints the real failure to stdout instead of
 *  trying to open a Swing dialog (which needs libawt and hides the cause). */
public final class Err {
    public static void show(Object parent, Object message, String title, int messageType) {
        System.out.println("=== " + title + " ===");
        System.out.println("cause: " + message);
        if (message instanceof Throwable) {
            ((Throwable) message).printStackTrace(System.out);
        }
        System.out.flush();
        System.exit(3);
    }
}

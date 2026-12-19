package ios.launch;

import com.mojang.rubydung.RubyDung;
import org.lwjgl.opengl.Display;

/** Drives RubyDung without its own run() so failures surface with a full stack.
 *  RubyDung.run() wraps init() in `catch (Exception e) { dialog(e.toString()); }`,
 *  which discards the stack trace - on device we only saw "NullPointerException".
 *  init()/tick()/render()/destroy() are all public, so we call them directly. */
public final class RdMain {
    public static void main(String[] args) {
        System.out.println("[RdMain] starting");
        RubyDung rd = new RubyDung();
        try {
            rd.init();
            System.out.println("[RdMain] init OK");
            System.out.flush();
            System.out.println("[RdMain] display " + Display.getWidth() + "x" + Display.getHeight());
            System.out.flush();
        } catch (Throwable t) {
            System.out.println("[RdMain] init THREW:");
            t.printStackTrace(System.out);
            System.out.flush();
            System.exit(4);
        }

        long last = System.currentTimeMillis();
        int frames = 0, ticks = 0;
        try {
            while (!Display.isCloseRequested()) {
                long now = System.currentTimeMillis();
                while (now - last >= 50 && ticks < 4) {   /* 20 ticks/s, bounded catch-up */
                    rd.tick();
                    ticks++;
                    last += 50;
                }
                rd.render(1.0f);
                Display.update();
                Display.sync(60);
                frames++;
                if (frames == 60 || frames % 300 == 0) {
                    System.out.println("[RdMain] rendering: frames=" + frames + " ticks=" + ticks);
                    System.out.flush();
                }
            }
        } catch (Throwable t) {
            System.out.println("[RdMain] loop THREW at frame " + frames + ":");
            t.printStackTrace(System.out);
            System.out.flush();
            System.exit(5);
        }
        rd.destroy();
        System.out.println("[RdMain] clean exit, frames=" + frames);
    }
}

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
        /* Watchdog: rd-132211 generates a 256x256x64 level inside init(). On a
         * 800 MHz single-core interpreter that can take minutes, which looks
         * identical to a hang from the outside. Tick every 5 s so "slow" and
         * "deadlocked" are distinguishable in the log. */
        final boolean[] done = new boolean[1];
        Thread watchdog = new Thread(new Runnable() {
            public void run() {
                long t0 = System.currentTimeMillis();
                while (!done[0]) {
                    try { Thread.sleep(5000); } catch (InterruptedException e) { return; }
                    if (done[0]) break;
                    System.out.println("[RdMain] still in init... +"
                            + ((System.currentTimeMillis() - t0) / 1000) + "s");
                    System.out.flush();
                }
            }
        }, "RdWatchdog");
        watchdog.setDaemon(true);
        watchdog.start();
        try {
            rd.init();
            done[0] = true;
            System.out.println("[RdMain] init OK");
            System.out.flush();
            System.out.println("[RdMain] display " + Display.getWidth() + "x" + Display.getHeight());
            System.out.flush();
        } catch (Throwable t) {
            done[0] = true;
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

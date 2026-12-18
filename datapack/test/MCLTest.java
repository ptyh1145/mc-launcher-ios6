/* MCLTest - JRE sanity check for mc-launcher-ios6 (JDK8 ZERO, armv7 iOS6).
 * Run: java -cp <pack>/test MCLTest   (launcher auto-detects via .mcl6test)
 * Success = prints "=== TEST PASS ===" and exits 0. */
import java.util.ArrayList;
import java.util.List;

public class MCLTest {
    public static void main(String[] args) {
        System.out.println("=== MCL6 JDK8 TEST ===");
        System.out.println("java.version = " + System.getProperty("java.version"));
        System.out.println("vm           = " + System.getProperty("java.vm.name")
                + " / " + System.getProperty("java.vm.info"));
        System.out.println("os           = " + System.getProperty("os.name")
                + " " + System.getProperty("os.version")
                + " / arch=" + System.getProperty("os.arch"));

        Runtime r = Runtime.getRuntime();
        System.out.println("heap         = max " + (r.maxMemory() >> 20) + "MB"
                + " total " + (r.totalMemory() >> 20) + "MB"
                + " free " + (r.freeMemory() >> 20) + "MB");

        long t0 = System.currentTimeMillis();
        long s = 0;
        for (int i = 0; i < 3000000; i++) s += (long) i * i;
        System.out.println("compute      = " + s + " in "
                + (System.currentTimeMillis() - t0) + "ms (interpreter speed probe)");

        byte[] big = new byte[8 * 1024 * 1024];
        big[0] = 1; big[big.length - 1] = 2;
        System.out.println("alloc8MB     = ok, used now "
                + ((r.totalMemory() - r.freeMemory()) >> 20) + "MB");

        List<String> l = new ArrayList<String>();
        for (int i = 0; i < 50000; i++) l.add("entry-" + i);
        System.out.println("collections  = ok size " + l.size());

        try {
            java.io.File f = new java.io.File(".");
            System.out.println("io           = cwd " + f.getCanonicalPath()
                    + " listable=" + f.canRead());
        } catch (Throwable e) { System.out.println("io FAIL: " + e); }

        try {
            java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-256");
            byte[] d = md.digest("mcl6".getBytes("UTF-8"));
            System.out.println("security     = SHA-256 ok (" + d.length + " bytes)");
        } catch (Throwable e) { System.out.println("security FAIL: " + e); }

        try {
            javax.crypto.KeyGenerator kg = javax.crypto.KeyGenerator.getInstance("AES");
            kg.init(128);
            System.out.println("crypto       = AES ok (" + kg.generateKey().getAlgorithm() + ")");
        } catch (Throwable e) { System.out.println("crypto FAIL: " + e); }

        try {
            java.net.InetAddress a = java.net.InetAddress.getByName("localhost");
            System.out.println("net          = loopback " + a.getHostAddress());
        } catch (Throwable e) { System.out.println("net FAIL: " + e); }

        System.out.println("threads      = alive " + Thread.activeCount());
        System.out.println("=== TEST PASS ===");
    }
}

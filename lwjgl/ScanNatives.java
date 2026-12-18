import java.io.*;
import java.lang.reflect.*;
import java.util.*;
import java.util.zip.*;
import java.net.URLClassLoader;

/** Lists every native method in a jar: class|name|descriptor */
public class ScanNatives {
    public static void main(String[] a) throws Exception {
        ArrayList<String> names = new ArrayList<String>();
        ZipFile zf = new ZipFile(a[0]);
        Enumeration<? extends ZipEntry> e = zf.entries();
        while (e.hasMoreElements()) {
            ZipEntry ze = e.nextElement();
            String n = ze.getName();
            if (n.endsWith(".class") && !n.contains("$")) {
                names.add(n.substring(0, n.length() - 6).replace('/', '.'));
            }
        }
        zf.close();
        URLClassLoader cl = new URLClassLoader(new java.net.URL[]{ new File(a[0]).toURI().toURL() }, ScanNatives.class.getClassLoader());
        int total = 0;
        PrintWriter out = new PrintWriter(new OutputStreamWriter(new FileOutputStream(a[1]), "UTF-8"));
        for (String cn : names) {
            Class<?> c;
            try { c = Class.forName(cn, false, cl); } catch (Throwable t) { continue; }
            Method[] ms; try { ms = c.getDeclaredMethods(); } catch (Throwable skip) { continue; }
            for (Method m : ms) {
                if ((m.getModifiers() & Modifier.NATIVE) != 0) {
                    out.println(cn + "|" + m.getName() + "|" + desc(m));
                    total++;
                }
            }
        }
        out.close();
        System.out.println("native methods: " + total);
    }

    static String desc(Method m) {
        StringBuilder sb = new StringBuilder("(");
        for (Class<?> p : m.getParameterTypes()) sb.append(d(p));
        sb.append(")").append(d(m.getReturnType()));
        return sb.toString();
    }

    static String d(Class<?> c) {
        if (!c.isArray()) {
            if (c == void.class) return "V";
            if (c == int.class) return "I";
            if (c == long.class) return "J";
            if (c == float.class) return "F";
            if (c == double.class) return "D";
            if (c == boolean.class) return "Z";
            if (c == byte.class) return "B";
            if (c == char.class) return "C";
            if (c == short.class) return "S";
            return "L" + c.getName().replace('.', '/') + ";";
        }
        return "[" + d(c.getComponentType());
    }
}

import org.objectweb.asm.*;
import java.io.*;
import java.util.zip.*;

/** Shrinks the procedurally generated world.
 *
 *  RubyDung.init() does:  new Level(256, 256, 64)
 *  and Level.<init> fills it with a triple nested loop = 4,194,304 iterations.
 *  On an 800 MHz single-core *interpreter* that is several minutes before the
 *  first frame, which looks like a hang (screen shows only the sky clear colour).
 *
 *  This patch rewrites the two `sipush 256` operands in init() to `bipush <size>`,
 *  cutting generation by (256/size)^2 while keeping the full build height. */
public class PatchRd2 {
    static int SIZE = 64;

    public static void main(String[] a) throws Exception {
        if (a.length > 2) SIZE = Integer.parseInt(a[2]);
        ZipInputStream zin = new ZipInputStream(new FileInputStream(a[0]));
        ZipOutputStream zout = new ZipOutputStream(new FileOutputStream(a[1]));
        byte[] buf = new byte[65536];
        int n = 0;
        ZipEntry e;
        while ((e = zin.getNextEntry()) != null) {
            ByteArrayOutputStream bo = new ByteArrayOutputStream();
            int r;
            while ((r = zin.read(buf)) > 0) bo.write(buf, 0, r);
            byte[] data = bo.toByteArray();
            if (e.getName().equals("com/mojang/rubydung/RubyDung.class")) {
                ClassReader cr = new ClassReader(data);
                final ClassWriter cw = new ClassWriter(0);
                final int[] changed = new int[1];
                cr.accept(new ClassVisitor(Opcodes.ASM4, cw) {
                    @Override
                    public MethodVisitor visitMethod(final int m, final String name, String d, String s, String[] ex) {
                        MethodVisitor mv = super.visitMethod(m, name, d, s, ex);
                        if (!name.equals("init")) return mv;
                        return new MethodVisitor(Opcodes.ASM4, mv) {
                            @Override
                            public void visitIntInsn(int op, int operand) {
                                if (op == Opcodes.SIPUSH && operand == 256) {
                                    super.visitIntInsn(Opcodes.BIPUSH, SIZE);
                                    changed[0]++;
                                    return;
                                }
                                super.visitIntInsn(op, operand);
                            }
                        };
                    }
                    @Override
                    public void visitEnd() {
                        super.visitEnd();
                        System.out.println("level size rewritten: " + changed[0] + " operands -> " + SIZE);
                    }
                }, 0);
                data = cw.toByteArray();
                n++;
            }
            zout.putNextEntry(new ZipEntry(e.getName()));
            zout.write(data);
            zout.closeEntry();
        }
        zout.close();
        zin.close();
        System.out.println("classes patched: " + n);
    }
}

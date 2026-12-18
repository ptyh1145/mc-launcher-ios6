import org.objectweb.asm.*;
import java.io.*;
import java.util.zip.*;

/** Rewrites com/mojang/rubydung/RubyDung.class so the catch block in run()
 *  reports the real exception to stdout instead of javax.swing.JOptionPane
 *  (which needs libawt and hides the cause). Descriptor is identical, so only
 *  the method reference is redirected to ios.launch.Err.show. */
public class PatchRd {
    public static void main(String[] a) throws Exception {
        File in = new File(a[0]);
        File out = new File(a[1]);
        ZipInputStream zin = new ZipInputStream(new FileInputStream(in));
        ZipOutputStream zout = new ZipOutputStream(new FileOutputStream(out));
        byte[] buf = new byte[65536];
        int patched = 0;
        ZipEntry e;
        while ((e = zin.getNextEntry()) != null) {
            ByteArrayOutputStream bo = new ByteArrayOutputStream();
            int n;
            while ((n = zin.read(buf)) > 0) bo.write(buf, 0, n);
            byte[] data = bo.toByteArray();
            if (e.getName().equals("com/mojang/rubydung/RubyDung.class")) {
                ClassReader cr = new ClassReader(data);
                ClassWriter cw = new ClassWriter(0);
                cr.accept(new ClassVisitor(Opcodes.ASM4, cw) {
                    @Override
                    public MethodVisitor visitMethod(int m, String name, String d, String s, String[] ex) {
                        MethodVisitor mv = super.visitMethod(m, name, d, s, ex);
                        return new MethodVisitor(Opcodes.ASM4, mv) {
                            @Override
                            public void visitMethodInsn(int op, String owner, String n2, String d2) {
                                if (owner.equals("javax/swing/JOptionPane") && n2.equals("showMessageDialog")) {
                                    super.visitMethodInsn(Opcodes.INVOKESTATIC, "ios/launch/Err", "show", d2);
                                    return;
                                }
                                super.visitMethodInsn(op, owner, n2, d2);
                            }
                        };
                    }
                }, 0);
                data = cw.toByteArray();
                patched++;
            }
            ZipEntry ne = new ZipEntry(e.getName());
            zout.putNextEntry(ne);
            zout.write(data);
            zout.closeEntry();
        }
        zout.close();
        zin.close();
        System.out.println("patched classes: " + patched);
    }
}

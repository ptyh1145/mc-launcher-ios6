/* mc-launcher-ios6 - JavaLauncher (JDK8 ZERO, armv7 iOS6.1, data-pack layout)
 * Adapted from PojavLauncher iOS JavaLauncher.c (arm64/JDK16) for:
 *   - JDK 8 (aarch32-port-jdk8u ios6-zero) via libjli.dylib JLI_Launch
 *   - data pack layout (see datapack/PACK-FORMAT.md)
 *   - device-tiered heap (A4 256MB / 512MB)
 */
#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/types.h>

#include "jni.h"
#include "log.h"
#include "JavaLauncher.h"

__attribute__((weak)) extern void mcl_install_game_view(void);
__attribute__((weak)) extern void mcl_gl_getSize(int *w, int *h);
__attribute__((weak)) extern void mcl_jit_probe(void);

/* ---- paths ----
 * Packs are imported by the user with iFile into /var/mobile/DataPacks/<name>.zip;
 * on first launch the shell unpacks to PACKS_ROOT/<name>/. The active pack name and
 * the launcher profile (account name etc.) live under CFG_ROOT. See also the shell
 * README: session/argument construction details intentionally live only here.   */
#define DATA_PACKS_ZIP   "/var/mobile/DataPacks"
#define PACKS_ROOT       "/var/mobile/Library/mclauncher/packs"
#define CFG_ROOT         "/var/mobile/Library/mclauncher/config"
#define DEFAULT_PACK     "1.6.4-opt"
#define LOG_PATH         "/var/mobile/Library/mclauncher/latestlog.txt"

static char g_pack[512];        /* PACKS_ROOT/<pack>            */
static char g_runtime[512];     /* <pack>/runtime/jre           */
static char g_mc[512];          /* <pack>/mc                    */

static const char* const_progname = "java";
static const char* const_launcher = "openjdk";
static const char** const_jargs = NULL;
static const char** const_appclasspath = NULL;
static const jboolean const_javaw = JNI_FALSE;
static const jboolean const_cpwildcard = JNI_TRUE;
static const jint const_ergo_class = 0; /* DEFAULT_POLICY */

typedef jint JLI_Launch_func(int argc, char ** argv,
        int jargc, const char** jargv,
        int appclassc, const char** appclassv,
        const char* fullversion, const char* dotversion,
        const char* pname, const char* lname,
        jboolean javaargs, jboolean cpwildcard,
        jboolean javaw, jint ergo);

static void path_join(char *out, size_t n, const char *a, const char *b) {
    snprintf(out, n, "%s/%s", a, b);
}

static void trim_eol(char *s) {
    size_t l = strlen(s);
    while (l && (s[l-1] == '\n' || s[l-1] == '\r' || s[l-1] == ' ')) s[--l] = '\0';
}

static void resolve_pack_paths(void) {
    const char *env_pack = getenv("MCL6_PACK_ROOT");   /* override for tests */
    const char *env_name = getenv("MCL6_PACK_NAME");
    const char *name = env_name ? env_name : DEFAULT_PACK;
    if (env_pack) {
        snprintf(g_pack, sizeof(g_pack), "%s", env_pack);
    } else {
        path_join(g_pack, sizeof(g_pack), PACKS_ROOT, name);
    }
    path_join(g_runtime, sizeof(g_runtime), g_pack, "runtime/jre");
    path_join(g_mc, sizeof(g_mc), g_pack, "mc");
}

/* Heap size: user-set value from the UI (CFG_ROOT/mem-mb.txt) wins; the device
 * tier below is only the fallback for a fresh install. */
static int heap_mb_for_device(void) {
    unsigned long long mem = 0;
    size_t len = sizeof(mem);
    if (sysctlbyname("hw.memsize", &mem, &len, NULL, 0) != 0) mem = 0;
    if (mem == 0) return 112;
    unsigned long long mb = mem >> 20;
    if (mb <= 320) return 112;   /* 256MB class (iPodT4) */
    if (mb <= 600) return 160;   /* 512MB class (iPhone4) */
    return 256;                  /* headroom devices */
}

/* heap from pack.json "heapMb":N if present, else 0 */
static int pack_heap_mb(const char *pack_root) {
    char p[640]; path_join(p, sizeof(p), pack_root, "pack.json");
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    char buf[2048]; size_t n = fread(buf, 1, sizeof(buf)-1, f); buf[n] = '\0'; fclose(f);
    char *h = strstr(buf, "\"heapMb\"");
    if (!h) return 0;
    h = strchr(h, ':'); if (!h) return 0; h++;
    while (*h == ' ' || *h == '\t') h++;
    int v = atoi(h);
    return (v >= 16 && v <= 512) ? v : 0;
}

static int heap_mb_configured(void) {
    const char *env = getenv("MCL6_MEM_MB");
    if (env && atoi(env) >= 32) return atoi(env);
    char p[512]; path_join(p, sizeof(p), CFG_ROOT, "mem-mb.txt");
    FILE *f = fopen(p, "r");
    if (f) {
        int v = 0; int n = fscanf(f, "%d", &v); fclose(f);
        if (n == 1 && v >= 32 && v <= 512) return v;
    }
    return heap_mb_for_device();
}

/* account name: single line from CFG_ROOT/username.txt (created by the UI layer) */
static void load_profile(char *out, size_t n) {
    char p[512]; path_join(p, sizeof(p), CFG_ROOT, "username.txt");
    FILE *f = fopen(p, "r");
    if (f) {
        if (!fgets(out, (int)n, f)) out[0] = '\0';
        fclose(f);
        size_t l = strlen(out);
        while (l && (out[l-1] == '\n' || out[l-1] == '\r' || out[l-1] == ' ')) out[--l] = '\0';
    } else {
        snprintf(out, n, "Player");
    }
    if (!out[0]) snprintf(out, n, "Player");
}

/* recursive jars under dir -> classpath */
static void build_classpath(char *cp, size_t n, const char *dir) {
    size_t len = strlen(cp);
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char full[1024]; path_join(full, sizeof(full), dir, e->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            build_classpath(cp, n, full);
        } else if (S_ISREG(st.st_mode)) {
            const char *dot = strrchr(e->d_name, '.');
            if (dot && strcmp(dot, ".jar") == 0 && len + strlen(full) + 2 < n) {
                len += snprintf(cp + len, n - len, "%s:", full);
            }
        }
    }
    closedir(d);
}

int launchJVM(int argc, char *argv[]) {
    debug("mc-launcher-ios6: beginning JVM launch\n");

    /* GL bridge env (lwjgl-ref port reads these; values match our EAGL bridge) */
    setenv("LIBGL_MIPMAP", "3", 1);
    setenv("LIBGL_NORMALIZE", "1", 1);

    resolve_pack_paths();
    debug("pack=%s runtime=%s mc=%s\n", g_pack, g_runtime, g_mc);
    /* libjli's iOS platform stub locates libjvm via JAVA_HOME */
    setenv("JAVA_HOME", g_runtime, 1);

    /* stdio -> log */
    FILE *logf = fopen(LOG_PATH, "w");
    if (logf) {
        int fd = fileno(logf);
        dup2(fd, 1); dup2(fd, 2);
        if (fd > 2) close(fd);
    }

    /* JIT capability probe - decides whether the aarch32 HotSpot backend is
     * worth porting. Runs after the log redirect so output lands in
     * latestlog.txt. */
    if (&mcl_jit_probe != NULL) mcl_jit_probe();

    char libjli[640]; path_join(libjli, sizeof(libjli), g_runtime, "lib/jli/libjli.dylib");
    char natives[640]; path_join(natives, sizeof(natives), g_mc, "libraries/natives");
    char gamedir[640]; path_join(gamedir, sizeof(gamedir), g_mc, ".");

    /* Which liblwjgl is actually on disk? Without this a stale pack looks
     * identical to a fresh one in the log. */
    {
        char lj[768]; path_join(lj, sizeof(lj), natives, "liblwjgl.jnilib");
        struct stat ls;
        if (stat(lj, &ls) == 0)
            debug("liblwjgl: %ld bytes, mtime %ld\n", (long)ls.st_size, (long)ls.st_mtime);
        else
            debug("liblwjgl: NOT PRESENT (%s)\n", lj);
    }

    char classpath[32768]; classpath[0] = '\0';
    {
        char pjar[640]; path_join(pjar, sizeof(pjar), g_mc, "patch");
        build_classpath(classpath, sizeof(classpath), pjar);   /* patches win */
        char vjar[640]; path_join(vjar, sizeof(vjar), g_mc, "versions");
        build_classpath(classpath + strlen(classpath), sizeof(classpath) - strlen(classpath), vjar);
        char libs[640]; path_join(libs, sizeof(libs), g_mc, "libraries");
        build_classpath(classpath + strlen(classpath), sizeof(classpath) - strlen(classpath), libs);
    }
    debug("classpath: %d bytes (%.96s...)", (int)strlen(classpath), classpath);

    char profile[256]; load_profile(profile, sizeof(profile));
    int xmx = heap_mb_configured();
    int pack_heap = pack_heap_mb(g_pack);
    if (pack_heap > 0 && pack_heap < xmx) xmx = pack_heap; /* pack may demand less (GL view lives in our process) */
    debug("profile=%s heap=%dm\n", profile, xmx);

    /* Offline MC 1.6.x crashes at world entry when the skin cache for the
     * profile name is missing: it reads <mc>/assets/skins/<name>.png and
     * dies on the null stream. Pre-seed it from the pack's default skin.
     * Skipped for generic/test launches (legacy versions never touch skins,
     * and the directory walk is pure overhead there). */
    {
        char lchk[640]; path_join(lchk, sizeof(lchk), g_pack, "launch.class");
        char tchk[640]; path_join(tchk, sizeof(tchk), g_pack, "test/.mcl6test");
        struct stat cs, ts2;
        int is_mc = (stat(lchk, &cs) != 0) && (stat(tchk, &ts2) != 0);
        if (is_mc) {
        char skinDir[640]; path_join(skinDir, sizeof(skinDir), g_mc, "assets/skins");
        mkdir(skinDir, 0755);
        char skinPath[768]; path_join(skinPath, sizeof(skinPath), skinDir, profile);
        struct stat st;
        if (stat(skinPath, &st) != 0) {
            char def[768]; path_join(def, sizeof(def), g_pack, "datapack/default_skin.png");
            FILE *in = fopen(def, "rb");
            FILE *out = fopen(skinPath, "wb");
            if (in && out) { char b[4096]; size_t n; while ((n = fread(b,1,sizeof(b),in)) > 0) fwrite(b,1,n,out); }
            if (in) fclose(in);
            if (out) fclose(out);
            debug("seeded skin for %s\n", profile);
        }
        }
    }

    /* argv for JLI_Launch == `java ...` */
    char *margv[512]; int margc = 0;
    char xmxopt[32]; snprintf(xmxopt, sizeof(xmxopt), "-Xmx%dm", xmx);
    char dlp[1024];  snprintf(dlp, sizeof(dlp), "-Djava.library.path=%s", natives);
    char uhome[1024];snprintf(uhome, sizeof(uhome), "-Duser.home=%s", g_mc);
    char adir[1024]; snprintf(adir, sizeof(adir), "-Dminecraft.assets.dir=%s/assets", g_mc);
    /* AWT window layer: pure-Java Toolkit/GraphicsEnvironment from mc/patch
     * (lwjglpatch.jar) - the Cocoa CToolkit/CGraphicsEnvironment need
     * libawt_lwawt + AppKit which cannot exist on iOS (Pojav-style
     * awt.toolkit override, JDK8 Toolkit.java:854). */
    int sw = 480, sh = 320;
    if (&mcl_gl_getSize != NULL) mcl_gl_getSize(&sw, &sh);
    if (sw <= 0) sw = 480; if (sh <= 0) sh = 320;
    char awtk[64];  snprintf(awtk, sizeof(awtk), "-Dawt.toolkit=ios.awt.IOSToolkit");
    char awge[96];  snprintf(awge, sizeof(awge), "-Djava.awt.graphicsenv=ios.awt.IOSGraphicsEnvironment");
    char aww[64];   snprintf(aww, sizeof(aww), "-Dmcl.screen.width=%d", sw);
    char awh[64];   snprintf(awh, sizeof(awh), "-Dmcl.screen.height=%d", sh);

    margv[margc++] = (char*)"java";
    margv[margc++] = xmxopt;
    margv[margc++] = (char*)"-XX:+UseSerialGC";
    margv[margc++] = (char*)"-Xss512k";
    margv[margc++] = (char*)"-Xverify:none";
    margv[margc++] = (char*)"-Dfml.ignoreInvalidMinecraftCertificates=true";
    margv[margc++] = (char*)"-Dfml.ignorePatchDiscrepancies=true";
    margv[margc++] = dlp;
    margv[margc++] = uhome;
    margv[margc++] = adir;
    margv[margc++] = awtk;
    margv[margc++] = awge;
    margv[margc++] = aww;
    margv[margc++] = awh;
    /* extra args from CFG_ROOT/jvm-args.txt, one token per line (advanced users) */
    {
        char p[512]; path_join(p, sizeof(p), CFG_ROOT, "jvm-args.txt");
        FILE *f = fopen(p, "r");
        if (f) {
            char line[512];
            while (fgets(line, sizeof(line), f) && margc < 400) {
                size_t l = strlen(line);
                while (l && (line[l-1]=='\n'||line[l-1]=='\r')) line[--l]='\0';
                if (l) margv[margc++] = strdup(line);
            }
            fclose(f);
        }
    }
    /* Test mode: <pack>/test exists and CFG_ROOT/test-class.txt names a class
     * (default MCLTest). Runs plain `java -cp <pack>/test <class>` - JRE sanity
     * check without Minecraft. */
    int testmode = 0;
    char tclass[256] = "MCLTest";
    {
        char tp[512]; path_join(tp, sizeof(tp), CFG_ROOT, "test-class.txt");
        FILE *f = fopen(tp, "r");
        if (f) {
            if (fgets(tclass, sizeof(tclass), f)) { trim_eol(tclass); testmode = (tclass[0] != '\0'); }
            fclose(f);
        }
    }
    if (!testmode) {
        char td[640]; path_join(td, sizeof(td), g_pack, "test");
        char tmark[640]; path_join(tmark, sizeof(tmark), td, "MCLTest.class");
        struct stat st;
        char cfgmark[512]; path_join(cfgmark, sizeof(cfgmark), CFG_ROOT, "test-mode");
        char pkmark[640]; path_join(pkmark, sizeof(pkmark), td, ".mcl6test");
        if ((stat(cfgmark, &st) == 0 || stat(pkmark, &st) == 0) && stat(tmark, &st) == 0) testmode = 1;
    }
    debug("testmode=%d class=%s\n", testmode, tclass);
    if (!testmode && &mcl_install_game_view != NULL) mcl_install_game_view();

    /* Generic launch: <pack>/launch.class (single line main class) +
     * <pack>/launch.args (one argv token per line; {user} {gameDir} {mc} are
     * substituted). Enables non-FML versions (alpha/beta/rel direct entry). */
    int generic = 0;
    {
        char lc[640]; path_join(lc, sizeof(lc), g_pack, "launch.class");
        FILE *f = fopen(lc, "r");
        char mainCls[256];
        if (f && fgets(mainCls, sizeof(mainCls), f) && mainCls[0] != '\0') {
            trim_eol(mainCls);
            fclose(f);
            char la[640]; path_join(la, sizeof(la), g_pack, "launch.args");
            FILE *fa = fopen(la, "r");
            margv[margc++] = (char*)"-cp";
            if (classpath[0]) classpath[strlen(classpath)-1] = '\0'; /* drop trailing ':' */
            margv[margc++] = classpath[0] ? classpath : (char*)g_mc;
            margv[margc++] = strdup(mainCls);
            if (fa) {
                char line[1024];
                while (fgets(line, sizeof(line), fa) && margc < 500) {
                    trim_eol(line);
                    if (!line[0] || line[0] == '#') continue;
                    char out[1024]; size_t o = 0;
                    for (const char *q = line; *q && o < sizeof(out)-1; ) {
                        if (q[0]=='{' && q[1]=='u' && q[2]=='s' && q[3]=='e' && q[4]=='r' && q[5]=='}') {
                            o += (size_t)snprintf(out+o, sizeof(out)-o, "%s", profile); q += 6;
                        } else if (q[0]=='{' && q[1]=='g' && q[2]=='a' && q[3]=='m' && q[4]=='e' && q[5]=='D' && q[6]=='i' && q[7]=='r' && q[8]=='}') {
                            o += (size_t)snprintf(out+o, sizeof(out)-o, "%s", g_mc); q += 9;
                        } else if (q[0]=='{' && q[1]=='m' && q[2]=='c' && q[3]=='}') {
                            o += (size_t)snprintf(out+o, sizeof(out)-o, "%s", g_mc); q += 4;
                        } else out[o++] = *q++;
                    }
                    out[o] = '\0';
                    margv[margc++] = strdup(out);
                }
                fclose(fa);
            }
            generic = 1;
            debug("generic launch: %s\n", mainCls);
        } else if (f) fclose(f);
    }
    if (generic) { /* args done */ }
    else if (testmode) {
        char tdir[640]; path_join(tdir, sizeof(tdir), g_pack, "test");
        margv[margc++] = (char*)"-cp";
        margv[margc++] = strdup(tdir);
        margv[margc++] = strdup(tclass);
    } else {
    margv[margc++] = (char*)"-cp";
    margv[margc++] = classpath;
    margv[margc++] = (char*)"net.minecraft.launchwrapper.Launch";
    /* Minecraft command line - built here on purpose; not documented elsewhere. */
    {
        char uarg[320];  snprintf(uarg, sizeof(uarg), "--username=%s", profile);
        char sarg[64];   snprintf(sarg, sizeof(sarg), "--session=token:0:0");
        char gdir[1024]; snprintf(gdir, sizeof(gdir), "--gameDir=%s", gamedir);
        char a2[1024];   snprintf(a2, sizeof(a2), "--assetsDir=%s/assets", g_mc);
        char v[128];     path_join(v, sizeof(v), g_mc, "versions/1.6.4-opt");
        char varg[1152]; snprintf(varg, sizeof(varg), "--version=1.6.4-opt");
        margv[margc++] = uarg;
        margv[margc++] = sarg;
        margv[margc++] = gdir;
        margv[margc++] = a2;
        margv[margc++] = varg;
        margv[margc++] = (char*)"--tweakClass=cpw.mods.fml.common.launcher.FMLTweaker";
        margv[margc++] = (char*)"--accessToken=0";
        margv[margc++] = (char*)"--userType=legacy";
        (void)v; (void)adir;
    }
    } /* !testmode */
    for (int i = 0; i < argc && margc < 510; i++) margv[margc++] = argv[i];

    void *libjli_h = dlopen(libjli, RTLD_LAZY | RTLD_GLOBAL);
    if (!libjli_h) {
        debug("dlopen(%s) failed: %s\n", libjli, dlerror());
        return -1;
    }
    JLI_Launch_func *pJLI_Launch = (JLI_Launch_func *)dlsym(libjli_h, "JLI_Launch");
    if (!pJLI_Launch) {
        debug("dlsym JLI_Launch failed: %s\n", dlerror());
        return -2;
    }
    debug("calling JLI_Launch (argc=%d)\n", margc);
    return pJLI_Launch(margc, margv,
                       0, NULL, 0, NULL,
                       "1.8.0-internal", "1.8",
                       const_progname, const_launcher,
                       (const_jargs != NULL) ? JNI_TRUE : JNI_FALSE,
                       const_cpwildcard, const_javaw, const_ergo_class);
}

/* mc-launcher-ios6 - console entry for device bring-up.
 * UI/UIKit integration comes later; this binary proves the chain:
 * shell -> libjli.dylib -> JVM -> launchwrapper -> MC. */
#include <stdio.h>

void mcl_install_game_view(void) { /* console variant: no UIKit surface */ }
void mcl_gl_getSize(int *w, int *h) { if (w) *w = 480; if (h) *h = 320; }
void mcl_jit_probe(void) { printf("[mclauncher] jit probe compiled out in console build\n"); }
extern int launchJVM(int argc, char *argv[]);

int main(int argc, char *argv[]) {
    printf("[mclauncher] console entry, %d args\n", argc);
    int rc = launchJVM(argc, argv);
    printf("[mclauncher] JLI_Launch returned %d\n", rc);
    return rc;
}

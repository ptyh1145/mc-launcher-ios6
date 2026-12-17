/* mc-launcher-ios6 - console entry for device bring-up.
 * UI/UIKit integration comes later; this binary proves the chain:
 * shell -> libjli.dylib -> JVM -> launchwrapper -> MC. */
#include <stdio.h>

extern int launchJVM(int argc, char *argv[]);

int main(int argc, char *argv[]) {
    printf("[mclauncher] console entry, %d args\n", argc);
    int rc = launchJVM(argc, argv);
    printf("[mclauncher] JLI_Launch returned %d\n", rc);
    return rc;
}

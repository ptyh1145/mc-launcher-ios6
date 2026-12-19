/* jit_probe.c - does this device let us execute memory we just wrote?
 *
 * HotSpot's aarch32 JIT (and any JIT at all) needs pages that are writable and
 * then executable. iOS blocks that for normal apps; Yozora runs a real DFG JIT
 * on armv7/iOS 5+ with only `dynamic-codesigning` + `no-sandbox`, which our deb
 * already carries. This probe answers the question before we invest in the
 * aarch32 backend port.
 *
 * Test code:  mov r0, #42 ; bx lr   -> 0xE3A0002A, 0xE12FFF1E
 * Two strategies are tried so a failure tells us WHICH gate we hit:
 *   A) mmap RW  -> write -> mprotect RX -> call
 *   B) mmap RWX directly
 * ARMv7 has separate I/D caches, so the written words must be pushed through
 * __builtin___clear_cache before the jump or the CPU may run stale lines.
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <libkern/OSCacheControl.h>
#include <unistd.h>

/* Darwin/iOS 6 headers only spell this MAP_ANON */
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

typedef int (*mcl_code_fn)(void);

static const unsigned char ARM_MOV_R0_42[] = { 0x2A, 0x00, 0xA0, 0xE3 }; /* 0xE3A0002A */
static const unsigned char ARM_BX_LR[]      = { 0x1E, 0xFF, 0x2F, 0xE1 }; /* 0xE12FFF1E */

static int try_region(void *p, long size, const char *label) {
    unsigned char *code = (unsigned char *)p;
    memcpy(code, ARM_MOV_R0_42, 4);
    memcpy(code + 4, ARM_BX_LR, 4);
    sys_icache_invalidate((char *)code, 8);

    mcl_code_fn fn = (mcl_code_fn)(void *)code;
    int r = fn();
    printf("[jitprobe] %s: call -> %d %s\n", label, r, r == 42 ? "OK (JIT WORKS)" : "WRONG VALUE");
    fflush(stdout);
    return r == 42;
}

void mcl_jit_probe(void) {
    long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) page = 4096;
    printf("[jitprobe] pagesize=%ld\n", page);

    /* A) RW then mprotect RX - the classic iOS JIT path */
    void *a = mmap(NULL, (size_t)page, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (a == MAP_FAILED) {
        printf("[jitprobe] A mmap(RW) failed: %s\n", strerror(errno));
    } else {
        memcpy(a, ARM_MOV_R0_42, 4);
        memcpy((char *)a + 4, ARM_BX_LR, 4);
        if (mprotect(a, (size_t)page, PROT_READ | PROT_EXEC) != 0) {
            printf("[jitprobe] A mprotect(RX) failed: %s\n", strerror(errno));
        } else {
            sys_icache_invalidate((char *)a, 8);
            int r = ((mcl_code_fn)a)();
            printf("[jitprobe] A mmap RW + mprotect RX -> %d %s\n", r,
                   r == 42 ? "OK (JIT WORKS)" : "WRONG VALUE");
            fflush(stdout);
        }
        munmap(a, (size_t)page);
    }

    /* B) RWX in one shot - some kernels allow it, others refuse */
    void *b = mmap(NULL, (size_t)page, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (b == MAP_FAILED) {
        printf("[jitprobe] B mmap(RWX) failed: %s\n", strerror(errno));
    } else {
        try_region(b, page, "B mmap RWX");
        munmap(b, (size_t)page);
    }

    fflush(stdout);
}

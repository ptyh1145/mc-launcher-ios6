/* miniunzip.c - self-contained .zip extractor for data pack import.
 *
 * Why not /usr/bin/unzip: not guaranteed present on a jailbreak; why not
 * SSZipArchive: needs ARC + Pods. This is ~200 lines of straight zip format
 * parsing plus zlib inflate (libz ships with iOS). Handles stored + deflate,
 * nested directories, and restores the executable bit where the JRE needs it
 * (jre/bin/java, *.sh) and for loadable images (*.dylib, *.jnilib).
 *
 * Returns 0 on success; on failure leaves partial output and returns the
 * number of failed entries (capped) with a message through *err. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <zlib.h>

#include "miniunzip.h"

#define EOCD_SIG   0x06054b50u
#define CDH_SIG    0x02014b50u
#define LFH_SIG    0x04034b50u

static unsigned short ld16(const unsigned char *p) { return (unsigned short)(p[0] | (p[1] << 8)); }
static unsigned int   ld32(const unsigned char *p) {
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

static int ensure_parent_dirs(const char *path) {
    char tmp[1024];
    size_t n = strlen(path);
    if (n >= sizeof(tmp)) return -1;
    memcpy(tmp, path, n + 1);
    for (char *s = tmp + 1; *s; s++) {
        if (*s == '/') {
            *s = '\0';
            mkdir(tmp, 0755);
            *s = '/';
        }
    }
    return 0;
}

static int needs_exec_bit(const char *name, unsigned int external_attr) {
    mode_t unix_mode = (mode_t)((external_attr >> 16) & 0xFFFF);
    if (S_ISREG(unix_mode) && (unix_mode & 0111)) return 1;
    if (strstr(name, "/bin/")) return 1;
    size_t l = strlen(name);
    const char *ext[] = { ".sh", ".dylib", ".jnilib", ".so", NULL };
    for (int i = 0; ext[i]; i++) {
        size_t el = strlen(ext[i]);
        if (l >= el && strcmp(name + l - el, ext[i]) == 0) return 1;
    }
    return 0;
}

/* copy `want` bytes from src to dst, inflating when method==8 */
static int stream_entry(FILE *src, FILE *dst, int method, unsigned int comp_len, unsigned int raw_len) {
    if (method == 0) {
        unsigned char buf[65536];
        unsigned int left = comp_len;
        while (left) {
            unsigned int chunk = left < sizeof(buf) ? left : (unsigned int)sizeof(buf);
            if (fread(buf, 1, chunk, src) != chunk) return -1;
            if (fwrite(buf, 1, chunk, dst) != chunk) return -1;
            left -= chunk;
        }
        return 0;
    }
    if (method != 8) return -2;

    z_stream zs; memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) return -3;
    unsigned char in[65536], out[65536];
    unsigned int left = comp_len;
    int ret = 0;
    while (left) {
        unsigned int chunk = left < sizeof(in) ? left : (unsigned int)sizeof(in);
        zs.next_in = in;
        if (fread(in, 1, chunk, src) != chunk) { ret = -1; break; }
        zs.avail_in = chunk;
        left -= chunk;
        do {
            zs.next_out = out;
            zs.avail_out = sizeof(out);
            int r = inflate(&zs, Z_NO_FLUSH);
            if (r != Z_OK && r != Z_STREAM_END && r != Z_BUF_ERROR) { ret = -4; break; }
            size_t got = sizeof(out) - zs.avail_out;
            if (got && fwrite(out, 1, got, dst) != got) { ret = -5; break; }
            if (r == Z_STREAM_END) { r = Z_OK; }
            if (zs.avail_out) break;
        } while (zs.avail_in);
        if (ret) break;
    }
    /* flush any tail the loop left pending */
    if (!ret) {
        zs.next_in = Z_NULL; zs.avail_in = 0;
        int r;
        do {
            zs.next_out = out; zs.avail_out = sizeof(out);
            r = inflate(&zs, Z_FINISH);
            size_t got = sizeof(out) - zs.avail_out;
            if (got && fwrite(out, 1, got, dst) != got) { ret = -6; break; }
        } while (r == Z_OK);
        if (r != Z_STREAM_END && r != Z_BUF_ERROR && !ret) ret = -7;
    }
    inflateEnd(&zs);
    return ret;
}

int miniunzip_extract(const char *zip_path, const char *dest_dir, char *err, size_t errlen) {
    FILE *f = fopen(zip_path, "rb");
    if (!f) { snprintf(err, errlen, "open %s: %s", zip_path, strerror(errno)); return -1; }

    /* locate EOCD: scan the tail (comment field allows 64 KiB) */
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    long back = fsize < 65557 ? fsize : 65557;
    unsigned char *tail = (unsigned char *)malloc((size_t)back);
    if (!tail) { fclose(f); snprintf(err, errlen, "oom"); return -1; }
    fseek(f, fsize - back, SEEK_SET);
    if (fread(tail, 1, (size_t)back, f) != (size_t)back) { free(tail); fclose(f); snprintf(err, errlen, "short read"); return -1; }
    long eocd = -1;
    for (long i = back - 22; i >= 0; i--) {
        if (ld32(tail + i) == EOCD_SIG) { eocd = i; break; }
    }
    if (eocd < 0) { free(tail); fclose(f); snprintf(err, errlen, "not a zip (no EOCD)"); return -1; }
    unsigned int total = ld16(tail + eocd + 10);
    unsigned int cd_size = ld32(tail + eocd + 12);
    unsigned long cd_off = ld32(tail + eocd + 16);
    free(tail);

    unsigned char *cd = (unsigned char *)malloc(cd_size ? cd_size : 1);
    if (!cd) { fclose(f); snprintf(err, errlen, "oom cd"); return -1; }
    fseek(f, (long)cd_off, SEEK_SET);
    if (fread(cd, 1, cd_size, f) != cd_size) { free(cd); fclose(f); snprintf(err, errlen, "cd read"); return -1; }

    char path[1280];
    size_t dlen = strlen(dest_dir);
    if (dlen >= sizeof(path) - 2) { free(cd); fclose(f); snprintf(err, errlen, "dest too long"); return -1; }
    memcpy(path, dest_dir, dlen);
    path[dlen] = '/';

    int idx = 0, failed = 0;
    for (unsigned int i = 0; i < total; i++) {
        const unsigned char *c = cd + idx;
        if (idx + 46 > (int)cd_size || ld32(c) != CDH_SIG) break;
        unsigned short flags = ld16(c + 8), method = ld16(c + 10);
        unsigned int comp = ld32(c + 20), raw = ld32(c + 24), extattr = ld32(c + 38);
        unsigned short nlen = ld16(c + 28), elen = ld16(c + 30), clen = ld16(c + 32);
        unsigned long lho = ld32(c + 42);
        if (idx + 46 + nlen + elen + clen > (int)cd_size) break;

        char name[1024];
        if (nlen >= sizeof(name)) { idx += 46 + nlen + elen + clen; continue; }
        memcpy(name, c + 46, nlen);
        name[nlen] = '\0';
        idx += 46 + nlen + elen + clen;

        if (flags & 1) { failed++; continue; }               /* encrypted */
        if (strchr(name, '\\')) continue;                     /* odd zip */
        if (strstr(name, "../") || name[0] == '/') continue;  /* traversal guard */

        char full[1280];
        snprintf(full, sizeof(full), "%s/%s", path, name);

        if (name[nlen - 1] == '/') { mkdir(full, 0755); continue; }

        ensure_parent_dirs(full);

        /* read local header to find data start */
        unsigned char lh[30];
        fseek(f, (long)lho, SEEK_SET);
        if (fread(lh, 1, 30, f) != 30 || ld32(lh) != LFH_SIG) { failed++; continue; }
        unsigned long data_off = (unsigned long)(lho + 30 + ld16(lh + 26) + ld16(lh + 28));
        fseek(f, (long)data_off, SEEK_SET);

        FILE *out = fopen(full, "wb");
        if (!out) { failed++; continue; }
        int rc = stream_entry(f, out, method, comp, raw);
        fclose(out);
        if (rc) { failed++; remove(full); continue; }
        if (needs_exec_bit(name, extattr)) chmod(full, 0755);
    }
    free(cd);
    fclose(f);
    if (failed) { snprintf(err, errlen, "%d entries failed", failed); return failed; }
    return 0;
}

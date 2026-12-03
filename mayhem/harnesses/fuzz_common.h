// Shared helper for the Onion harnesses: stage the fuzz input as a scratch file under $TMPDIR.
#ifndef ONION_FUZZ_COMMON_H
#define ONION_FUZZ_COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Writes data to $TMPDIR/onion-fuzz-XXXXXX<suffix>; path_out gets the name. Returns 0 on success.
static int fuzz_write_tmp(const char *suffix, const unsigned char *data, size_t size, char *path_out, size_t path_len)
{
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !*tmp)
        tmp = "/tmp";
    snprintf(path_out, path_len, "%s/onion-fuzz-XXXXXX%s", tmp, suffix);
    int fd = mkstemps(path_out, (int)strlen(suffix));
    if (fd < 0)
        return -1;
    size_t off = 0;
    while (off < size) {
        ssize_t n = write(fd, data + off, size - off);
        if (n <= 0) {
            close(fd);
            unlink(path_out);
            return -1;
        }
        off += (size_t)n;
    }
    close(fd);
    return 0;
}
#endif

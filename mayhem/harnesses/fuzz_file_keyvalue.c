// Text-file readers in src/common/utils/file.c (retroarch.cfg / Onion config key=value files, the
// last-line and N-th-line readers) plus the file-name helpers every app applies to ROM names.
// Input: first line = the key / file name (at most NAME_MAX-1 = 254 bytes, the longest name a
// directory entry can carry, which is what these helpers receive in Onion); the rest = file content.
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fuzz_common.h"
#include "utils/file.h"
#include "utils/str.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const uint8_t *nl = memchr(data, '\n', size);
    size_t klen = nl ? (size_t)(nl - data) : size;
    if (klen >= 255)
        return -1;
    char key[256];
    memcpy(key, data, klen);
    key[klen] = '\0';
    const uint8_t *body = nl ? nl + 1 : data + size;
    size_t blen = (size_t)(data + size - body);

    char path[512];
    if (fuzz_write_tmp(".cfg", body, blen, path, sizeof(path)) != 0)
        return 0;

    char value[STR_MAX];
    file_parseKeyValue(path, key, value, '=', 0);
    file_parseKeyValue(path, key, value, '=', 1);
    char last[STR_MAX];
    last[0] = '\0';
    file_readLastLine(path, last);
    char *line = file_read_lineN(path, 2);
    free(line);
    char *content = file_read(path);
    free(content);
    unlink(path);

    if (strlen(key) > 0) {
        char clean[STR_MAX];
        file_cleanName(clean, key);
        char *noext = file_removeExtension(key);
        free(noext);
        (void)file_getExtension(key);
        (void)file_basename(key);
    }
    return 0;
}

// JsonGameEntry (src/common/components/JsonGameEntry.h): one recent-list / favourites JSON line or an
// emu config.json, parsed with cJSON + json_getString/json_getInt, then serialized back with toJson.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "components/JsonGameEntry.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char *str = malloc(size + 1);
    if (!str)
        return 0;
    memcpy(str, data, size);
    str[size] = '\0';
    JsonGameEntry entry = JsonGameEntry_fromJson(str);
    char out[STR_MAX * 6];
    JsonGameEntry_toJson(out, &entry);
    free(str);
    return 0;
}

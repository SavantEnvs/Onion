// Known-answer checks for the parsers the fuzz targets cover (run by mayhem/test.sh, built with the
// project's normal flags). Each CHECK prints "PASS <name>" or "FAIL <name>".
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "components/JsonGameEntry.h"

static int failed, passed;
#define CHECK(name, cond)                                   \
    do {                                                    \
        if (cond) { passed++; printf("PASS %s\n", name); } \
        else { failed++; printf("FAIL %s\n", name); }       \
    } while (0)

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "/tmp";
    JsonGameEntry e = JsonGameEntry_fromJson(
        "{\"label\":\"Tetris\",\"launch\":\"../../Emu/GB/launch.sh\",\"type\":5,"
        "\"rompath\":\"/mnt/SDCARD/Emu/GB/../../Roms/GB/Tetris.gb\",\"imgpath\":\"img.png\"}");
    CHECK("json_label", strcmp(e.label, "Tetris") == 0);
    CHECK("json_type", e.type == 5);
    CHECK("json_emupath", strcmp(e.emupath, "/mnt/SDCARD/Emu/GB") == 0);
    char out[STR_MAX * 6];
    JsonGameEntry_toJson(out, &e);
    CHECK("json_roundtrip", strcmp(out, "{\"label\":\"Tetris\",\"launch\":\"../../Emu/GB/launch.sh\",\"type\":5,"
                                        "\"imgpath\":\"img.png\",\"rompath\":\"/mnt/SDCARD/Emu/GB/../../Roms/GB/Tetris.gb\"}") == 0);

    char clean[STR_MAX];
    file_cleanName(clean, "01. Super_Game (USA) [!].zip");
    CHECK("cleanName", strcmp(clean, "Super Game") == 0);
    char *noext = file_removeExtension("Game.v1.zip");
    CHECK("removeExtension", noext && strcmp(noext, "Game.v1") == 0);
    free(noext);

    char path[512];
    snprintf(path, sizeof(path), "%s/onion-selftest.cfg", dir);
    FILE *fp = fopen(path, "w");
    if (!fp) { printf("FAIL open %s\n", path); return 1; }
    fputs("video_driver = \"gl\"\ninput_player1 = 3\nlast_line_here\n", fp);
    fclose(fp);
    char value[STR_MAX];
    CHECK("parseKeyValue", file_parseKeyValue(path, "input_player1", value, '=', 0) && strcmp(value, "3") == 0);
    char last[STR_MAX] = "";
    file_readLastLine(path, last);
    CHECK("readLastLine", strcmp(last, "last_line_here") == 0);
    char *l2 = file_read_lineN(path, 2);
    CHECK("read_lineN", l2 && strcmp(l2, "input_player1 = 3\n") == 0);
    free(l2);
    unlink(path);

    printf("SELFTEST passed=%d failed=%d\n", passed, failed);
    return failed ? 1 : 0;
}

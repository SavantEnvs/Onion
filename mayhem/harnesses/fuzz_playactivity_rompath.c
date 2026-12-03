// playActivity (src/playActivity/playActivityDB.h): the ROM path `playActivity start|stop <rom_path>`
// receives from the launch scripts. It is resolved to a relative path (__ensure_rel_path,
// file_path_relative_to, str_split / str_replace — commit 9977239349 fixed a segfault there), looked up
// in the ROM cache DB (cacheDB.h cache_db_find) and inserted into / looked up in the play-activity DB.
//
// State: every input gets a fresh in-memory play-activity DB with the schema play_activity_db_open
// creates (play_activity_db_open returns early when the handle is already set, so upstream's own
// functions run on it), and play_activity_get_play_time closes it at the end of the input. The ROM
// cache DB is a fixed, read-only fixture staged once under $TMPDIR (<stage>/Roms/GBA/GBA_cache6.db,
// the layout cache_get_path searches); a relative input path ("GBA/x.zip") is taken relative to
// <stage>/Roms so the cache lookup is reachable; absolute and "../" paths are used as given.
// cache_db_prepare calls sqlite3_close while its statement is still live, which returns SQLITE_BUSY and
// leaks the connection (an fd per cache lookup — harmless in the one-shot CLI, fd exhaustion across
// fuzz inputs). The harness tracks every connection opened (sqlite3_auto_extension) and closes the ones
// still open at the end of the input, so each input starts with the same process state.
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "playActivity/playActivityDB.h"

static char g_roms[PATH_MAX];

#define MAX_TRACKED 64
static sqlite3 *g_open[MAX_TRACKED];

static void untrack(void *p)
{
    for (int i = 0; i < MAX_TRACKED; i++)
        if (g_open[i] == p)
            g_open[i] = NULL;
}

static void track_fn(sqlite3_context *ctx, int argc, sqlite3_value **argv)
{
    (void)argc;
    (void)argv;
    sqlite3_result_null(ctx);
}

// Runs on every sqlite3_open; the function's destructor runs when the connection really closes.
static int track_open(sqlite3 *db, char **err, const sqlite3_api_routines *api)
{
    (void)err;
    (void)api;
    for (int i = 0; i < MAX_TRACKED; i++) {
        if (g_open[i] == NULL) {
            g_open[i] = db;
            sqlite3_create_function_v2(db, "onion_fuzz_track", 0, SQLITE_UTF8, db, track_fn, NULL, NULL, untrack);
            return SQLITE_OK;
        }
    }
    abort(); // more than MAX_TRACKED live connections within one input
}

static void close_leaked_connections(void)
{
    for (int i = 0; i < MAX_TRACKED; i++)
        if (g_open[i])
            sqlite3_close_v2(g_open[i]); // destructor clears the slot
}

static void stage_cache_db(void)
{
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !*tmp)
        tmp = "/tmp";
    char stage[PATH_MAX];
    snprintf(stage, sizeof stage, "%s/onion-pa-XXXXXX", tmp);
    if (!mkdtemp(stage))
        abort();
    snprintf(g_roms, sizeof g_roms, "%s/Roms", stage);
    char dir[PATH_MAX], db_path[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/GBA", g_roms);
    if (mkdir(g_roms, 0700) != 0 || mkdir(dir, 0700) != 0)
        abort();
    snprintf(db_path, sizeof db_path, "%s/GBA_cache6.db", dir);
    sqlite3 *db = NULL;
    if (sqlite3_open(db_path, &db) != SQLITE_OK)
        abort();
    // MainUI's v6 cache table: <dir>_roms(disp, path, imgpath, pinyin, ...).
    if (sqlite3_exec(db,
                     "CREATE TABLE GBA_roms(id INTEGER PRIMARY KEY, disp TEXT, path TEXT, imgpath TEXT, type INTEGER, ppath TEXT, pinyin TEXT, cpinyin TEXT, opinyin TEXT);"
                     "INSERT INTO GBA_roms(disp, path, imgpath, type, ppath, pinyin) VALUES"
                     " ('Pokemon (USA)', '../../Roms/GBA/Pokemon (USA).zip', '../../Roms/GBA/Imgs/Pokemon (USA).png', 0, '.', 'Pokemon (USA)'),"
                     " ('Metroid', '../../Roms/GBA/sub/Metroid.gba', '../../Roms/GBA/Imgs/Metroid.png', 0, 'sub', 'Metroid');",
                     NULL, NULL, NULL) != SQLITE_OK)
        abort();
    sqlite3_close(db);
}

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc;
    (void)argv;
    stage_cache_db();
    sqlite3_auto_extension((void (*)(void))track_open);
    return 0;
}

static int open_fresh_play_activity_db(void)
{
    if (sqlite3_open(":memory:", &play_activity_db) != SQLITE_OK) {
        play_activity_db_close();
        return -1;
    }
    // The schema play_activity_db_open creates for a new DB, plus one ORPHAN row (what upstream's
    // migration leaves for ROMs it could not resolve) so __db_get_orphan_rom_id can match.
    sqlite3_exec(play_activity_db,
                 "CREATE TABLE rom(id INTEGER PRIMARY KEY, type TEXT, name TEXT, file_path TEXT, image_path TEXT, created_at INTEGER DEFAULT (strftime('%s', 'now')), updated_at INTEGER);"
                 "CREATE UNIQUE INDEX rom_id_index ON rom(id);"
                 "CREATE TABLE play_activity(rom_id INTEGER, play_time INTEGER, created_at INTEGER DEFAULT (strftime('%s', 'now')), updated_at INTEGER);"
                 "CREATE INDEX play_activity_rom_id_index ON play_activity(rom_id);"
                 "INSERT INTO rom(type, name, file_path, image_path) VALUES('ORPHAN', 'Tetris', NULL, NULL);"
                 "INSERT INTO play_activity(rom_id, play_time) VALUES(1, 120);",
                 NULL, NULL, NULL);
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // `playActivity start|stop [rom_path]` (playActivity.c printUsage) takes the path of a ROM file; the
    // empty string names no file, so it is outside the interface.
    if (size == 0)
        return -1;
    size_t prefix_len = 0;
    int relative = data[0] != '/' && data[0] != '.';
    if (relative)
        prefix_len = strlen(g_roms) + 1;
    char *path = malloc(prefix_len + size + 1);
    if (!path)
        return 0;
    if (relative) {
        memcpy(path, g_roms, prefix_len - 1);
        path[prefix_len - 1] = '/';
    }
    memcpy(path + prefix_len, data, size);
    path[prefix_len + size] = '\0';

    if (open_fresh_play_activity_db() == 0) {
        // play_activity_start: insert (from the cache DB, or by name) or match the ORPHAN row ...
        __db_rom_find_by_file_path(path, true);
        // ... a second start finds the row by path and refreshes it from the cache ...
        __db_rom_find_by_file_path(path, true);
        // ... and the UI's play-time lookup (closes the DB).
        play_activity_get_play_time(path);
    }
    play_activity_db_close();
    close_leaked_connections();
    free(path);
    return 0;
}

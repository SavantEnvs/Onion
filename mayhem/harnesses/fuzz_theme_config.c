// Theme config.json (src/common/theme/config.h theme_applyConfig): themes are third-party downloads
// installed under /mnt/SDCARD/Themes, and every UI app (MainUI overlays, themeSwitcher, tweaks, gameSwitcher)
// parses <theme>/config.json through theme_loadFromPath -> theme_applyConfig. The input is written to a
// $TMPDIR scratch config.json and applied over theme_loadFromPath's defaults, with and without fallbacks
// (the theme itself, then the THEME_OVERRIDES file). No state is kept: the Theme_s is a fresh local.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "utils/log.h"
#include "theme/config.h"
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char path[4096];
    if (fuzz_write_tmp(".json", data, size, path, sizeof path) != 0)
        return 0;
    Theme_s base = {.batteryPercentage = {.size = 24, .textAlign = LEFT},
                    .title = {.font = FALLBACK_FONT, .size = 36, .color = {255, 255, 255}},
                    .hint = {.font = FALLBACK_FONT, .size = 40, .color = {255, 255, 255}},
                    .grid = {.font = FALLBACK_FONT, .grid1x4 = 24, .grid3x4 = 18},
                    .list = {.font = FALLBACK_FONT, .size = 24}};
    Theme_s config = base;
    theme_applyConfig(&config, path, true);  // the theme's own config.json
    config = base;
    theme_applyConfig(&config, path, false); // the overrides file
    unlink(path);
    return 0;
}

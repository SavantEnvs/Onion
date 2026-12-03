// infoPanel image pipeline (src/infoPanel/imagesCache.c): an SD-card image (PNG/JPG/BMP/... via
// SDL_image) is loaded, scaled to the screen with zoomSurface (SDL_rotozoom.c) and drawn into a frame.
// Input: 4 header bytes pick the frame size (w = 1..640, h = 1..480) and the stretch flag of
// scaleImageIfNecessary, the rest is the image file. Mirrors infoPanel's own call sequence
// (loadImage + drawImage on an offscreen 640x480 screen, as upstream's test/test_infoPanel.cpp sets up).
#include <stdbool.h>
#include <stdint.h>
#include <SDL/SDL.h>

#include "fuzz_common.h"
#include "infoPanel/imagesCache.h"

SDL_Surface *loadImage(const char *image_path, SDL_Surface *screen);

static SDL_Surface *g_screen;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 4)
        return -1;
    if (!g_screen) {
        g_screen = SDL_CreateRGBSurface(SDL_SWSURFACE, 640, 480, 32, 0, 0, 0, 0);
        if (!g_screen)
            abort();
    }
    SDL_Rect frame;
    frame.x = data[0] % 64;
    frame.y = data[1] % 64;
    frame.w = 1 + ((data[0] | (data[2] << 8)) % 640);
    frame.h = 1 + ((data[1] | (data[3] << 8)) % 480);
    bool stretch = data[2] & 0x80;

    char path[512];
    if (fuzz_write_tmp(".png", data + 4, size - 4, path, sizeof(path)) != 0)
        return 0;

    SDL_FillRect(g_screen, NULL, 0);
    // What drawImageByIndex does for each slide (loadImage, then drawImage into the frame), without its
    // static prev/current/next cache: cleanImagesCache frees but never resets it, so reusing it across
    // inputs would be a harness-made use-after-free. Plus the stretch path of scaleImageIfNecessary.
    SDL_Surface *img = loadImage(path, g_screen);
    if (img) {
        SDL_Surface *scaled = scaleImageIfNecessary(img, frame, stretch);
        drawImage(scaled ? scaled : img, g_screen, &frame);
        if (scaled)
            SDL_FreeSurface(scaled);
        SDL_FreeSurface(img);
    }
    unlink(path);
    return 0;
}

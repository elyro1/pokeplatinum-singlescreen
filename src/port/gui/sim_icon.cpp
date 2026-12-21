#include "port/gui/sim_icon.h"

#include <SDL2/SDL.h>
#include "simulator/sim.h"

void SetPokeplatinumAppIcon()
{
    constexpr int size = 32;
    static Uint8 pixels[] = {
#include "res/pc_port/icon/platinum.inc"
    };
    static_assert(sizeof(pixels) == size * size * 4);

    SDL_Surface *icon = SDL_CreateRGBSurfaceWithFormatFrom(pixels, size, size, 32, size * 4, SDL_PIXELFORMAT_RGBA32);
    if (icon != nullptr) {
        SDL_SetWindowIcon(SIM_GetSDLWindow(), icon);
        SDL_FreeSurface(icon);
    }
}

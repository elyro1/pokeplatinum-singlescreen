#include "port/visuals/screen_pointer.h"

#include <simulator/imgui/imgui.hpp>
#include <simulator/sim.h>
#include <simulator/sim_gui.hpp>

#include "system.h"

// The simulator only generates touch events for layouts with a bottom screen.
// These overlays use the centered 256x192 canvas even in a wide window.
void ScreenPointer_Read(ScreenPointer *pointer)
{
    SDL_Window *window = SIM_GetSDLWindow();
    int w, h, x, y;
    SDL_GetWindowSize(window, &w, &h);
    bool down = (SDL_GetMouseState(&x, &y) & SDL_BUTTON_LMASK) && SDL_GetMouseFocus() == window && !SIM::GUI::IsEnabled();
    int width = SDL_min(w, h * 4 / 3);
    int height = SDL_min(h, w * 3 / 4);
    x -= (w - width) / 2;
    y -= (h - height) / 2;
    bool inside = x >= 0 && x < width && y >= 0 && y < height;
    x = SDL_clamp(x * 256 / SDL_max(1, width), 0, 255);
    y = SDL_clamp(y * 192 / SDL_max(1, height), 0, 191);

    BOOL touching;
    const bool gamepad = SIM_ReadTouchCursor(&x, &y, &touching);
    if (gamepad) {
        inside = true;
        down = touching;
    }
    pointer->pressed = down && !pointer->held && inside;
    pointer->held = down && (pointer->held || inside);
    if (gSystem.pressedKeys) {
        pointer->mouse = FALSE;
    } else if (gamepad || pointer->held || (inside && pointer->initialized && (x != pointer->x || y != pointer->y))) {
        pointer->mouse = TRUE;
    }
    pointer->initialized = TRUE;
    pointer->x = x;
    pointer->y = y;

    // Fullscreen single-screen mode hides the OS pointer.
    ImGui::GetIO().MouseDrawCursor = !gamepad && pointer->mouse && !SIM::GUI::IsEnabled() && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN);
    if (gSystem.touchHeld) {
        pointer->pressed = gSystem.touchPressed;
        pointer->held = TRUE;
        pointer->mouse = TRUE;
        pointer->x = gSystem.touchX;
        pointer->y = gSystem.touchY;
    }
}

// Only expose mouse input to the active screen's touch handlers.
StylusTouch ScreenPointer_BeginTouch(const ScreenPointer *pointer)
{
    StylusTouch previous = { gSystem.touchX, gSystem.touchY, gSystem.touchHeld, gSystem.touchPressed };
    gSystem.touchX = pointer->x;
    gSystem.touchY = pointer->y;
    gSystem.touchHeld = pointer->held;
    gSystem.touchPressed = pointer->pressed;
    return previous;
}

void ScreenPointer_EndTouch(StylusTouch previous)
{
    gSystem.touchX = previous.x;
    gSystem.touchY = previous.y;
    gSystem.touchHeld = previous.held;
    gSystem.touchPressed = previous.pressed;
}

void ScreenPointer_Hide(void)
{
    ImGui::GetIO().MouseDrawCursor = false;
}

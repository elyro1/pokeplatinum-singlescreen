// Drive the real presentation and pointer code of the gamepad touch cursor on a single screen.
#include "../../subprojects/libntr/libraries/sim/src/sim_main.cpp"
#include "../../src/port/visuals/screen_pointer.cpp"

#undef main
#undef NDEBUG
#include <cassert>

System gSystem;
bool SIM::GUI::IsEnabled() { return false; }

// True when presenting this frame draws the ring.
static bool Present()
{
    ImGui::NewFrame();
    DrawTouchCursor(1024, 768);
    const bool drawn = ImGui::GetForegroundDrawList()->VtxBuffer.Size > 0;
    ImGui::EndFrame();
    return drawn;
}

int main()
{
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    window = SDL_CreateWindow("Touch cursor test", 0, 0, 1024, 768, 0);
    assert(window);
    ImGui::CreateContext();
    ImGui::GetIO().DisplaySize = ImVec2(1024, 768);
    ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    s_SIM_config.screenLayout = SIM_CONFIG_SCREEN_LAYOUT_TOP_ONLY;
    sTouchCursor.active = true;
    sTouchCursor.x = 100;
    sTouchCursor.y = 80;

    // A screen without mouse controls never asks for the cursor.
    assert(!Present());

    // A 30 Hz screen reads the pointer once for every two presentations.
    ScreenPointer pointer = {};
    for (int i = 0; i < 4; i++) {
        ScreenPointer_Read(&pointer);
        assert(Present());
        assert(Present());
    }
    // It goes away soon after the screen closes.
    for (int i = 0; i < 4; i++) Present();
    assert(!Present());

    auto read = [&](u32 pressedKeys = 0) {
        gSystem.pressedKeys = pressedKeys;
        ScreenPointer_Read(&pointer);
    };
    sTouchCursor.x = 110;
    read();
    assert(pointer.mouse && pointer.x == 110 && pointer.y == 80);
    // An idle cursor must not take over again from the D-pad.
    read(PAD_KEY_RIGHT);
    read();
    assert(!pointer.mouse);
    // Tapping or moving the stick does.
    sTouchCursor.down = true;
    read();
    assert(pointer.mouse && pointer.pressed && pointer.held);
    sTouchCursor.down = false;
    read(PAD_KEY_LEFT);
    assert(!pointer.mouse && !pointer.held);
    sTouchCursor.y = 90;
    read();
    assert(pointer.mouse && pointer.y == 90);

    ImGui::DestroyContext();
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::puts("Touch cursor: steady at 30 Hz, D-pad handover passed.");
}

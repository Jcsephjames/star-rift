#include <raylib.h>
#include <cmath>
#include <cstdio>

int main(int argc, char** argv) {
    InitWindow(640, 220, "Star Rift controller check");
    if (argc > 1) {
        char* mappings = LoadFileText(argv[1]);
        if (!mappings || !mappings[0]) {
            std::fprintf(stderr, "Could not read mappings from %s\n", argv[1]);
            if (mappings) UnloadFileText(mappings);
            CloseWindow();
            return 1;
        }
        const int result = SetGamepadMappings(mappings);
        UnloadFileText(mappings);
        std::printf("Mapping update returned %d (does not confirm a device match)\n", result);
    }
    SetTargetFPS(60);
    bool seen[4]{};
    bool button[4]{};
    bool axis[4]{};
    while (!WindowShouldClose()) {
        for (int pad = 0; pad < 4; ++pad) {
            if (!IsGamepadAvailable(pad)) continue;
            if (!seen[pad]) {
                std::printf("Detected slot %d: %s\n", pad, GetGamepadName(pad));
                seen[pad] = true;
            }
            for (int b = GAMEPAD_BUTTON_LEFT_FACE_UP; b <= GAMEPAD_BUTTON_RIGHT_THUMB; ++b) {
                if (IsGamepadButtonPressed(pad, b)) {
                    std::printf("Slot %d: button %d\n", pad, b);
                    button[pad] = true;
                }
            }
            const float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
            if (!axis[pad] && std::fabs(x) > 0.35f) {
                std::printf("Slot %d: left stick X %.2f\n", pad, x);
                axis[pad] = true;
            }
        }
        std::fflush(stdout);
        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText("Move the left stick and press D-pad and face buttons.", 20, 50, 19, DARKGRAY);
        DrawText("Press Esc on the keyboard to finish.", 20, 90, 19, DARKGRAY);
        EndDrawing();
    }
    for (int pad = 0; pad < 4; ++pad) {
        if (seen[pad]) std::printf("Slot %d summary: buttons=%s; left stick=%s\n", pad, button[pad] ? "yes" : "no", axis[pad] ? "yes" : "no");
    }
    if (!seen[0] && !seen[1] && !seen[2] && !seen[3]) std::puts("No gamepad detected.");
    CloseWindow();
}

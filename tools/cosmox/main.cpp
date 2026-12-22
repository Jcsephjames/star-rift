#include "workshop.hpp"
#include "transferAudio.hpp"
#include <cstdlib>
#include <cstdio>

int main(int argc, char** argv) {
    using namespace studio;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1152,720,"Rift Wars  /  CosmoX workshop preview");
    if (!IsWindowReady()) return 1;
    SetExitKey(KEY_NULL);
    SetWindowMinSize(864,540);
    if (char* mappings=LoadFileText("assets/input/macos-gamepad-mappings.txt")) {
        SetGamepadMappings(mappings);
        UnloadFileText(mappings);
    }
    SetTargetFPS(60);

    Workshop app;
    if (!app.open()) {
        std::fprintf(stderr,"CosmoX could not load the fleet or its shaders. Run Preview CosmoX.command from the Rift Wars folder.\n");
        app.close();
        CloseWindow();
        return 1;
    }

    // A hangar launcher may hand off its current hull directly.
    if (argc==3 && std::string_view(argv[1])=="--ship") {
        char* end=nullptr;
        const long id=std::strtol(argv[2],&end,10);
        if (*argv[2] && !*end && id>=0 && id<cosmox::shipCount) {
            app.chooseShip(int(id));
            app.moveShip(false);
        }
    }
    cosmox::TransferAudio audio;
    audio.open();
    int cursor=MOUSE_CURSOR_DEFAULT;
    while (!app.quit) {
        if (WindowShouldClose()) {
            app.requestLeave(true);
            if (app.quit) break;
        }
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        const int w=std::max(GetScreenWidth(),1), h=std::max(GetScreenHeight(),1);
        const float scale=std::min(float(w)/width,float(h)/height);
        Vector2 origin{(w-width*scale)/2,(h-height*scale)/2};
        Vector2 pointer=Vector2Scale(Vector2Subtract(GetMousePosition(),origin),1/scale);
        app.draw({pointer,IsMouseButtonPressed(MOUSE_BUTTON_LEFT),IsMouseButtonDown(MOUSE_BUTTON_LEFT)},
                 std::min(.05f, GetFrameTime()));
        audio.update(app.progress,app.scene==Scene::Transfer,app.reverse);
        if (app.mouse.cursor!=cursor) {
            cursor=app.mouse.cursor;
            SetMouseCursor(cursor);
        }
        BeginDrawing();
        ClearBackground(ink);
        texture(app.canvas,{origin.x,origin.y,width*scale,height*scale});
        EndDrawing();
    }
    audio.close();
    app.close();
    CloseWindow();
}

#include <raylib.h>

int main() {
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(640, 360, "VECTOR DASH | Windows raylib smoke test");
    if (!IsWindowReady()) {
        return 1;
    }

    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(Color{12, 14, 42, 255});
        DrawRectangleGradientV(0, 0, 640, 360,
                               Color{24, 20, 72, 255},
                               Color{8, 10, 30, 255});
        DrawCircle(320, 165, 46.0F, Color{46, 235, 220, 255});
        DrawRectangle(299, 144, 42, 42, Color{229, 255, 105, 255});
        DrawText("RAYLIB + WINDOWS X64", 198, 250, 22,
                 Color{232, 241, 255, 255});
        DrawText("Smoke test  |  close this window to exit", 175, 285, 16,
                 Color{160, 174, 218, 255});
        EndDrawing();
    }

    CloseWindow();
    return 0;
}

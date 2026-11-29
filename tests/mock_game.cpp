#include <windows.h>

#include <cstdio>
#include <cwchar>

#include "mock_game.h"

static void state_path(wchar_t* out, DWORD cch) {
    GetModuleFileNameW(nullptr, out, cch);
    wchar_t* slash = wcsrchr(out, L'\\');
    if (slash) wcscpy_s(slash + 1, (size_t)(out + cch - slash - 1), L"mock_state.txt");
}

int main() {
    auto* state = (GameState*)VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE,
                                           PAGE_READWRITE);
    if (!state) return 1;

    state->magic = GAME_MAGIC;
    state->health = 100;
    state->x = 10.0f;
    state->y = 20.0f;
    state->z = 30.0f;
    state->yaw = 90.0f;
    state->pitch = 0.0f;
    state->tick = 0;

    wchar_t path[MAX_PATH];
    state_path(path, MAX_PATH);
    FILE* file = nullptr;
    _wfopen_s(&file, path, L"w");
    if (file) {
        fprintf(file, "%p %lu\n", (void*)state, GetCurrentProcessId());
        fclose(file);
    }

    printf("mock_game pid=%lu state=%p magic=%08x health=%u\n", GetCurrentProcessId(),
           (void*)state, state->magic, state->health);
    fflush(stdout);

    uint32_t last_health = state->health;
    for (;;) {
        if (state->health != last_health) {
            printf("health %u -> %u\n", last_health, state->health);
            fflush(stdout);
            last_health = state->health;
        }
        state->tick++;
        Sleep(100);
    }
}

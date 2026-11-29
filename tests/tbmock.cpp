#include <windows.h>
#include <psapi.h>

#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

#include "mock_game.h"
#include "tb/driver.h"
#include "tb/hygiene.h"
#include "tb/phys.h"
#include "tb/proc.h"

namespace {

std::wstring exe_dir() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    wchar_t* slash = wcsrchr(path, L'\\');
    if (slash) *(slash + 1) = 0;
    return path;
}

bool read_state(std::wstring& path, uint64_t& state_va, unsigned long& pid) {
    path = exe_dir() + L"mock_state.txt";
    FILE* file = nullptr;
    _wfopen_s(&file, path.c_str(), L"r");
    if (!file) return false;
    unsigned long long va = 0;
    int count = fscanf_s(file, "%llx %lu", &va, &pid);
    fclose(file);
    if (count < 1 || !va) return false;
    state_va = va;
    return true;
}

} // namespace

int main(int argc, char** argv) {
    bool keep_service = false;
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--keep") keep_service = true;

    const std::wstring dir = exe_dir();
    const std::wstring game_path = dir + L"mock_game.exe";
    if (GetFileAttributesW(game_path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        printf("mock_game.exe not next to tbmock.exe\n");
        return 2;
    }

    DeleteFileW((dir + L"mock_state.txt").c_str());

    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION child = {};
    std::wstring command = game_path;
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                        nullptr, dir.c_str(), &si, &child)) {
        printf("spawn failed %lu\n", GetLastError());
        return 2;
    }
    printf("mock_game pid=%lu\n", child.dwProcessId);

    std::wstring state_file;
    uint64_t state_va = 0;
    unsigned long child_pid = 0;
    for (int i = 0; i < 60 && !read_state(state_file, state_va, child_pid); ++i) Sleep(100);
    if (!state_va) {
        printf("mock state missing\n");
        TerminateProcess(child.hProcess, 0);
        return 2;
    }
    printf("state va=%llx pid=%lu (child=%lu)\n", (unsigned long long)state_va, child_pid, child.dwProcessId);

    tb::Driver driver;
    auto status = driver.Load(keep_service);
    printf("driver load=%u service=%ls fresh=%d\n", (unsigned)status, driver.service_name().c_str(), driver.fresh_load());
    if (status != tb::Driver::Status::Ok) {
        TerminateProcess(child.hProcess, 0);
        return 1;
    }

    uint32_t probe_before = 0;
    LARGE_INTEGER freq = {}, start = {}, end = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);

    tb::Phys phys(driver);
    if (!phys.BuildMap()) {
        printf("map build failed\n");
        TerminateProcess(child.hProcess, 0);
        return 1;
    }

    QueryPerformanceCounter(&end);
    double map_ms = (double)(end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart;
    printf("map entries=%zu in %.0f ms\n", phys.Entries(), map_ms);

    if (!driver.ReadPhys(0x1000, &probe_before, sizeof(probe_before)))
        printf("warning: phys probe failed\n");

    tb::HygieneReport report = tb::Apply(driver);
    printf("hygiene: service_removed=%d file_removed=%d\n", report.service_removed,
           report.file_removed);

    uint32_t probe_after = 0;
    bool alive = driver.ReadPhys(0x1000, &probe_after, sizeof(probe_after));
    printf("image still serving: %d (%08x/%08x)\n", alive, probe_before, probe_after);

    HANDLE device_probe = CreateFileW(L"\\\\.\\ALSysIO", GENERIC_READ | GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                      0, nullptr);
    printf("device path open: %d\n", device_probe != INVALID_HANDLE_VALUE);
    if (device_probe != INVALID_HANDLE_VALUE) CloseHandle(device_probe);

    tb::Proc target((uint32_t)child_pid);
    if (!target.Open()) printf("target open failed (query rights only)\n");

    tb::Module module = {};
    if (!target.FindModule(phys, L"mock_game.exe", module))
        printf("module walk failed\n");
    else
        printf("module base=%llx size=%x\n", (unsigned long long)module.base, module.size);

    GameState state = {};
    bool read_ok = phys.Read(state_va, state);
    printf("state read=%d magic=%08x health=%u x=%.1f y=%.1f z=%.1f\n", read_ok, state.magic,
           state.health, state.x, state.y, state.z);
    if (!read_ok || state.magic != GAME_MAGIC) {
        TerminateProcess(child.hProcess, 0);
        return 1;
    }

    uint32_t value = 1337;
    bool wrote = phys.Write(state_va + offsetof(GameState, health), &value, sizeof(value));
    GameState after = {};
    bool re_read = phys.Read(state_va, after);
    printf("write=%d health=%u\n", wrote, after.health);

    TerminateProcess(child.hProcess, 0);
    CloseHandle(child.hProcess);
    CloseHandle(child.hThread);

    bool ok = alive && wrote && re_read && after.health == 1337;
    if (!keep_service && driver.fresh_load()) ok = ok && report.service_removed && report.file_removed;
    printf("result=%s\n", ok ? "ok" : "failed");
    return ok ? 0 : 1;
}







// Engine smoke test against the mock: attach, module, scan, read state.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "mock_game.h"
#include "tb/engine.h"

namespace {

bool read_state(const std::wstring& dir, uint64_t& va) {
    FILE* file = nullptr;
    _wfopen_s(&file, (dir + L"mock_state.txt").c_str(), L"r");
    if (!file) return false;
    unsigned long long value = 0;
    unsigned long pid = 0;
    int count = fscanf_s(file, "%llx %lu", &value, &pid);
    fclose(file);
    va = value;
    return count >= 1 && va != 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    const wchar_t* image = L"DirectIo64.sys";
    bool enable_writes = false;
    for (int i = 1; i < argc; ++i) {
        if (wcscmp(argv[i], L"--image") == 0 && i + 1 < argc) image = argv[++i];
        else if (wcscmp(argv[i], L"--writes") == 0) enable_writes = true;
    }

    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    size_t slash = dir.find_last_of(L'\\');
    if (slash == std::wstring::npos) return 2;
    dir.resize(slash + 1);

    DeleteFileW((dir + L"mock_state.txt").c_str());
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION child = {};
    std::wstring command = dir + L"mock_game.exe";
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                        nullptr, dir.c_str(), &si, &child)) {
        printf("spawn failed %lu\n", GetLastError());
        return 2;
    }
    printf("mock_game pid=%lu\n", child.dwProcessId);

    uint64_t state_va = 0;
    for (int i = 0; i < 60 && !read_state(dir, state_va); ++i) Sleep(100);
    printf("state va=%llx\n", (unsigned long long)state_va);

    tb::Engine engine;
    if (!engine.Attach(L"mock_game.exe", image)) {
        printf("attach failed\n");
        TerminateProcess(child.hProcess, 0);
        return 1;
    }
    printf("attached pid=%u cr3=%llx peb=%llx\n", engine.pid(),
           (unsigned long long)engine.process_cr3(), (unsigned long long)engine.peb());

    tb::ModuleInfo module = {};
    if (!engine.Module(L"mock_game.exe", module)) {
        printf("module lookup failed\n");
        engine.Detach();
        TerminateProcess(child.hProcess, 0);
        return 1;
    }
    printf("module base=%llx size=%x\n", (unsigned long long)module.base, module.size);

    uint8_t header[8] = {};
    engine.Read(module.base, header, sizeof(header));
    char pattern[9] = {}, mask[9] = {};
    for (int i = 0; i < 8; ++i) {
        pattern[i] = (char)header[i];
        mask[i] = 'x';
    }
    uint64_t hit = 0;
    bool scanned = engine.Scan(module, pattern, mask, hit);
    printf("scan=%d hit=%llx base_match=%d\n", (int)scanned, (unsigned long long)hit,
           (int)(hit == module.base));

    GameState state = {};
    bool read_ok = engine.Read(state_va, state);
    printf("state read=%d magic=%08x health=%u x=%.1f y=%.1f z=%.1f\n", (int)read_ok, state.magic,
           state.health, state.x, state.y, state.z);

    bool write_ok = true;
    if (enable_writes) {
        bool enabled = engine.EnableWrites();
        printf("writes enabled=%d\n", (int)enabled);
        uint32_t value = 1337;
        bool wrote = enabled && engine.Write(state_va + offsetof(GameState, health), value);
        GameState after = {};
        bool after_ok = engine.Read(state_va, after);
        printf("write=%d health=%u\n", (int)wrote, after.health);
        write_ok = wrote && after_ok && after.health == 1337;
    }

    engine.Detach();
    TerminateProcess(child.hProcess, 0);
    CloseHandle(child.hProcess);
    CloseHandle(child.hThread);

    bool ok = read_ok && state.magic == GAME_MAGIC && scanned && hit == module.base && write_ok;
    printf("result=%s\n", ok ? "ok" : "failed");
    return ok ? 0 : 1;
}


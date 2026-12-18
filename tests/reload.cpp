#include <Windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

extern "C" __declspec(dllimport) bool testUnload(HMODULE module);

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); std::exit(1); } } while (false)

void load(HMODULE module) {
    auto entry = GetProcAddress(module, "ViceHookOnLoad");
    CHECK(entry);
    void (*onLoad)();
    static_assert(sizeof(entry) == sizeof(onLoad));
    std::memcpy(&onLoad, &entry, sizeof(entry));
    onLoad();
    onLoad(); // Duplicate notification must not install a second handler.
}

int wmain(int argc, wchar_t** argv) {
    namespace fs = std::filesystem;
    CHECK(argc == 2);
    const auto directory = fs::absolute(argv[0]).parent_path();
    const auto log = directory / "MenuFPSUnlocker.log";
    auto before = fs::exists(log) ? fs::file_size(log) : 0;
    const auto shadow = directory / (L"test-copy-" + std::to_wstring(GetCurrentProcessId()) + L".asi");
    fs::copy_file(argv[1], shadow);
    HMODULE resident = LoadLibraryW(argv[1]);
    CHECK(resident);
    load(resident);
    wchar_t name[96];
    swprintf_s(name, L"Local\\MenuFPSUnlocker-v1-%lu", GetCurrentProcessId());
    HANDLE request = OpenEventW(SYNCHRONIZE, FALSE, name);
    swprintf_s(name, L"Local\\MenuFPSUnlocker-stop-v1-%lu", GetCurrentProcessId());
    HANDLE stop = OpenEventW(SYNCHRONIZE, FALSE, name);
    CHECK(request && stop);
    auto checkCycle = [&](HMODULE m) {
        CHECK(WaitForSingleObject(request, 0) == WAIT_OBJECT_0);
        CHECK(testUnload(m));
        CHECK(WaitForSingleObject(request, 0) == WAIT_TIMEOUT);
        CHECK(WaitForSingleObject(stop, 0) == WAIT_OBJECT_0);
    };
    checkCycle(resident);
    for (int i = 0; i < 50; ++i) {
        load(resident);
        checkCycle(resident);
        HMODULE copy = LoadLibraryW(shadow.c_str());
        CHECK(copy && copy != resident);
        load(copy);
        checkCycle(copy);
        CHECK(FreeLibrary(copy));
    }
    load(resident);
    CHECK(testUnload(resident));
    load(resident); // Stop must survive a fresh request before the worker polls.
    CHECK(WaitForSingleObject(stop, 0) == WAIT_OBJECT_0);
    checkCycle(resident);
    CloseHandle(request);
    CloseHandle(stop);
    fs::remove(shadow);

    // This host is deliberately unsupported. Exactly one worker may start,
    // diagnose it and exit, even with multiple copies and notifications.
    for (int n = 0; n < 100; ++n) {
        unsigned starts = 0, rejected = 0;
        std::ifstream input(log);
        if (input && fs::file_size(log) >= before) input.seekg(static_cast<std::streamoff>(before));
        for (std::string line; std::getline(input, line);) {
            if (line.find("Starting MenuFPSUnlocker v" MENU_FPS_VERSION) != std::string::npos) ++starts;
            if (line.find("Inactive: unsupported runtime") != std::string::npos) ++rejected;
        }
        if (rejected) {
            CHECK(starts == 1 && rejected == 1);
            puts("PASS resident reloads, temporary copies, rapid reload and duplicate notifications");
            return 0;
        }
        Sleep(20);
    }
    CHECK(false);
}

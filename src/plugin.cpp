#include "runtime.hpp"
#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <intrin.h>
#include <iterator>
#include <cstring>
#include <share.h>

namespace {
using namespace menu;
constexpr bool observeOnly = OBSERVE_ONLY != 0;
constexpr wchar_t logName[] = L"MenuFPSUnlocker.log";
constexpr const char* screens[] = {"unknown", "other", "pause", "map"};

HMODULE self;
HANDLE request;
bool owner;
Address image;
Wait nativeWait;
std::atomic<bool> enabled{false};
std::atomic<unsigned> current{0}, frames{0}, flips{0}, origins{0}, changed{0}, failures{0};
std::atomic<unsigned long long> blocked{0};
wchar_t logPath[1024];

void logLine(const char* fmt, ...) noexcept {
    SYSTEMTIME now;
    GetLocalTime(&now);
    FILE* f = _wfsopen(logPath, L"a", _SH_DENYNO);
    if (!f) return;
    std::fprintf(f, "[%04u-%02u-%02u %02u:%02u:%02u.%03u] ", now.wYear, now.wMonth, now.wDay,
                 now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(f, fmt, args);
    va_end(args);
    std::fputc('\n', f);
    std::fclose(f);
}

HRESULT WINAPI onWait(void* device, UINT kind, UINT timeout, const void* list,
                      UINT flags, std::uint64_t* token) noexcept {
    const Address caller = reinterpret_cast<Address>(_ReturnAddress()) - image;
    const bool flip = caller == flipReturn && kind == 2;
    const bool origin = caller == originReturn && kind == 0;
    const bool poll = caller == pollReturn && kind == 0;
    if ((!flip && !origin && !poll) || !enabled.load(std::memory_order_acquire))
        return nativeWait(device, kind, timeout, list, flags, token);

    const auto state = sample(image);
    const auto action = decide(state.screen, observeOnly, caller, kind, timeout, list, flags, token);
    const unsigned packed = static_cast<unsigned>(state.screen) |
        ((static_cast<unsigned>(state.pause + 1) & 255) << 8) |
        ((static_cast<unsigned>(state.map + 1) & 255) << 16);
    current.store(packed, std::memory_order_relaxed);

    LARGE_INTEGER start, end;
    QueryPerformanceCounter(&start);
    const auto hr = forward(nativeWait, action, device, kind, timeout, list, flags, token);
    QueryPerformanceCounter(&end);
    blocked.fetch_add(static_cast<unsigned long long>(end.QuadPart - start.QuadPart), std::memory_order_relaxed);
    if (flip) ++flips;
    if (origin) ++origins;
    if ((origin || poll) && SUCCEEDED(hr)) ++frames;
    if (action != Action::original) ++changed;
    if (FAILED(hr)) {
        ++failures;
        enabled.store(false, std::memory_order_release);
    }
    return hr;
}

void report(unsigned state, ULONGLONG elapsed, double frequency) noexcept {
    const unsigned count = frames.exchange(0);
    const double ms = blocked.exchange(0) * 1000.0 / frequency;
    const double fps = elapsed ? count * 1000.0 / static_cast<double>(elapsed) : 0;
    logLine("screen=%s pause=%d map=%d elapsed_ms=%llu frames=%u native_fps=%.2f "
            "wait_ms=%.3f flips=%u blocking_origins=%u converted=%u",
            screens[state & 3], static_cast<int>((state >> 8) & 255) - 1,
            static_cast<int>((state >> 16) & 255) - 1, elapsed, count, fps, ms,
            flips.exchange(0), origins.exchange(0), changed.exchange(0));
}

DWORD WINAPI worker(void*) noexcept {
    wchar_t exe[1024]{};
    const DWORD len = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
    if (!len || len >= std::size(exe)) return 0;
    auto* leaf = wcsrchr(exe, L'\\');
    if (!leaf || leaf - exe + 1 + std::size(logName) >= std::size(logPath)) return 0;
    wcsncpy_s(logPath, exe, leaf - exe + 1);
    wcscat_s(logPath, logName);
    const auto host = reinterpret_cast<Address>(GetModuleHandleW(nullptr));
    const Runtime* rt = identify(host, leaf + 1);
    if (!rt) {
        logLine("Inactive: unsupported runtime or modified device table.");
        return 0;
    }
    logLine("Starting %s mode=%s", rt->build.data(), observeOnly ? "observe" : "unlock");
    HMODULE game = nullptr;
    for (unsigned attempt = 0; attempt < 1200 && !game; ++attempt) {
        if (!GetModuleHandleExW(0, gameName, &game)) Sleep(100);
    }
    if (!game || !compatibleGame(reinterpret_cast<Address>(game))) {
        logLine("Inactive: game image missing or different from Series X 1.0.2.1.");
        if (game) FreeLibrary(game);
        return 0;
    }

    // One resident owner per process. A submit thread may already have read
    // the old slot during a reload, so this module must outlive the dispatch.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(self), &pinned)) {
        logLine("Inactive: cannot retain the callback module.");
        FreeLibrary(game);
        return 0;
    }
    image = reinterpret_cast<Address>(game);
    nativeWait = reinterpret_cast<Wait>(host + rt->waitRva);
    auto* slot = reinterpret_cast<Wait*>(host + rt->tableRva) + waitSlot;
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    unsigned last = 0;
    ULONGLONG begin = GetTickCount64();
    bool attached = false;
    for (;;) {
        const bool requested = WaitForSingleObject(request, 0) == WAIT_OBJECT_0;
        if (attached && (!requested || failures.load() != 0)) {
            enabled.store(false, std::memory_order_release);
            const bool restored = replace(slot, onWait, nativeWait);
            logLine("Stopped. Slot restored=%u wait errors=%u", unsigned(restored), failures.load());
            if (!restored || failures.load()) return 0;
            attached = false;
        }
        if (!attached && requested) {
            if (!replace(slot, nativeWait, onWait)) {
                logLine("Inactive: device table busy or not writable.");
                return 0;
            }
            attached = true;
            enabled.store(true, std::memory_order_release);
            begin = GetTickCount64();
            logLine("Active on 1.0.2.1. Waiting for UI registry.");
        }
        if (attached) {
            const unsigned state = current.load();
            const auto now = GetTickCount64();
            const auto cadence = (state & 3) >= 2 || observeOnly ? 2000u : 15000u;
            if (state != last || now - begin >= cadence) {
                if (now > begin) report(last, now - begin, static_cast<double>(frequency.QuadPart));
                if (state != last) logLine("UI -> %s", screens[state & 3]);
                last = state;
                begin = now;
            }
        }
        Sleep(50);
    }
}

using RegisterUnload = void (*)(HMODULE, void (*)());
void unload() noexcept {
    if (request) ResetEvent(request);
    // The owner retains its event for subsequent reloads. Other copies have
    // no worker or hooks and their only resource is the event handle.
    if (!owner && request) {
        CloseHandle(request);
        request = nullptr;
    }
}

DWORD WINAPI startWorker(void* reference) noexcept {
    if (!request) request = CreateEventW(nullptr, TRUE, TRUE, nullptr);
    if (request) worker(nullptr);
    if (reference) FreeLibraryAndExitThread(static_cast<HMODULE>(reference), 0);
    return 0;
}
} // namespace

extern "C" __declspec(dllexport) void ViceHookOnLoad() noexcept {
    if (request) return;
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (!vh) return;
    const auto proc = GetProcAddress(vh, "unloadHandlerRegister");
    if (!proc) return;
    RegisterUnload registerUnload;
    static_assert(sizeof(proc) == sizeof(registerUnload));
    std::memcpy(&registerUnload, &proc, sizeof(proc));
    wchar_t name[96];
    swprintf_s(name, L"Local\\MenuFPSUnlocker-v1-%lu", GetCurrentProcessId());
    request = CreateEventW(nullptr, TRUE, TRUE, name);
    if (!request) return;
    const bool existing = GetLastError() == ERROR_ALREADY_EXISTS;
    owner = !existing;
    registerUnload(self, unload);
    SetEvent(request);
    if (!existing) {
        HMODULE reference = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                               reinterpret_cast<LPCWSTR>(self), &reference)) {
            if (HANDLE t = CreateThread(nullptr, 0, startWorker, reference, 0, nullptr)) CloseHandle(t);
            else FreeLibrary(reference);
        }
    }
}

BOOL WINAPI DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = mod;
        if (!GetModuleHandleW(L"ViceHook.dll")) {
            HANDLE t = CreateThread(nullptr, 0, startWorker, nullptr, 0, nullptr);
            if (!t) return FALSE;
            CloseHandle(t);
        }
    }
    return TRUE;
}

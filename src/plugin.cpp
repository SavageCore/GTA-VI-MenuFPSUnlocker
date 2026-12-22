#include "runtime.hpp"
#include "log.hpp"
#ifdef MENU_FPS_AUTO_UPDATE
#include "update.hpp"
#endif
#include <atomic>
#include <intrin.h>
#include <iterator>
#include <cstring>

namespace {
using namespace menu;
constexpr bool observeOnly = OBSERVE_ONLY != 0;
constexpr wchar_t logName[] = L"MenuFPSUnlocker.log";
constexpr const char* screens[] = {"unknown", "other", "pause", "map"};

HMODULE self;
// Only the ViceHook callbacks change registration. The resident worker
// keeps its own handles for its entire lifetime, including across reloads.
HANDLE request, stop;
bool owner, registered, direct;
Address image;
Wait nativeWait;
TimerFields timer{};
MenuClock menuClock;
SRWLOCK clockLock = SRWLOCK_INIT;
std::atomic<bool> refused{false};
std::atomic<bool> enabled{false};
std::atomic<unsigned> current{0}, frames{0}, flips{0}, origins{0}, changed{0}, failures{0};
std::atomic<unsigned long long> blocked{0};

void resetSamples() noexcept {
    current.store(0);
    frames.store(0);
    flips.store(0);
    origins.store(0);
    changed.store(0);
    blocked.store(0);
    refused.store(false);
}

void disable() noexcept {
    AcquireSRWLockExclusive(&clockLock);
    enabled.store(false, std::memory_order_release);
    if (!observeOnly) menuClock.leave(timer);
    ReleaseSRWLockExclusive(&clockLock);
}

Action protectTime(Screen screen, Action action) noexcept {
    if (observeOnly) return Action::original;
    // The worker can detach at any time. Serialize the small timer edit
    // with detach, never the runtime call, which can wait for another thread.
    AcquireSRWLockExclusive(&clockLock);
    if (!enabled.load(std::memory_order_acquire)) {
        action = Action::original;
    } else if (!inMenu(screen)) {
        menuClock.leave(timer);
    } else if (action != Action::original && !menuClock.enter(timer)) {
        refused.store(true);
        action = Action::original;
    }
    ReleaseSRWLockExclusive(&clockLock);
    return action;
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
    const auto action = protectTime(state.screen,
        decide(state.screen, observeOnly, caller, kind, timeout, list, flags, token));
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
        disable();
    }
    return hr;
}

void report(DiagnosticLog& log, unsigned state, ULONGLONG elapsed, double frequency, DWORD timerMs) noexcept {
    const unsigned count = frames.exchange(0);
    const double ms = blocked.exchange(0) * 1000.0 / frequency;
    const double fps = elapsed ? count * 1000.0 / static_cast<double>(elapsed) : 0;
    log.line("screen=%s pause=%d map=%d elapsed_ms=%llu frames=%u native_fps=%.2f "
             "wait_ms=%.3f flips=%u blocking_origins=%u converted=%u timer_ms=%lu clock_ratio=%.3f",
             screens[state & 3], static_cast<int>((state >> 8) & 255) - 1,
             static_cast<int>((state >> 16) & 255) - 1, elapsed, count, fps, ms,
             flips.exchange(0), origins.exchange(0), changed.exchange(0), timerMs,
             timerMs / static_cast<double>(elapsed));
}

DWORD WINAPI worker(void*) noexcept {
    wchar_t exe[1024]{};
    const DWORD len = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
    if (!len || len >= std::size(exe)) return 0;
    wchar_t logPath[1100]{};
    auto* leaf = wcsrchr(exe, L'\\');
    if (!leaf || leaf - exe + 1 + std::size(logName) >= std::size(logPath)) return 0;
    wcsncpy_s(logPath, exe, leaf - exe + 1);
    wcscat_s(logPath, logName);
    const auto host = reinterpret_cast<Address>(GetModuleHandleW(nullptr));
    DiagnosticLog log(logPath, observeOnly ? "observe" : "unlock");
    log.start();
#ifdef MENU_FPS_AUTO_UPDATE
    // A new release may add an exact profile for a currently unsupported build.
    for (const auto& profile : builds) {
        if (_wcsicmp(leaf + 1, profile.exe.data()) == 0) {
            updates::start(self);
            break;
        }
    }
#endif
    const char* reason = nullptr;
    const Runtime* rt = identify(host, leaf + 1, &reason);
    if (!rt) {
        log.line("Inactive: %s.", reason);
        return 0;
    }
    log.line("Runtime %s%s%s", rt->label, rt->build.empty() ? "" : " ", rt->build.data());
    HMODULE game = nullptr;
    for (unsigned attempt = 0; attempt < 1200 && !game; ++attempt) {
        if (!GetModuleHandleExW(0, gameName, &game)) Sleep(100);
    }
    if (!game) {
        log.line("Inactive: timed out waiting for the game module.");
        return 0;
    }
    if (!compatibleGame(reinterpret_cast<Address>(game))) {
        log.line("Inactive: game layout check failed for Series X 1.0.2.1.");
        FreeLibrary(game);
        return 0;
    }
    timer = timerFields(reinterpret_cast<Address>(game));
    if (!timerAccessible(timer)) {
        log.line("Inactive: game timer data unavailable.");
        FreeLibrary(game);
        return 0;
    }

    // One resident owner per process. A submit thread may already have read
    // the old slot during a reload, so this module must outlive the dispatch.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(self), &pinned)) {
        log.line("Inactive: cannot retain the callback module.");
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
    DWORD timerStart = 0;
    bool attached = false, restarting = false, stopped = false;
    bool warned = false;
    ClockWatch watch;
    for (;;) {
        const bool requested = direct || WaitForSingleObject(request, 0) == WAIT_OBJECT_0;
        if (attached && (stopped || !requested || failures.load() != 0)) {
            disable();
            const bool restored = replace(slot, onWait, nativeWait);
            log.line("Stopped. Slot restored=%u wait errors=%u", unsigned(restored), failures.load());
            if (!restored || failures.load()) return 0;
            attached = false;
            restarting = true;
        }
        if (!attached && requested) {
            if (restarting) log.start();
            resetSamples();
            last = 0;
            warned = false;
            watch = {};
            if (!replace(slot, nativeWait, onWait)) {
                log.line("Inactive: device table busy or not writable.");
                return 0;
            }
            attached = true;
            enabled.store(true, std::memory_order_release);
            begin = GetTickCount64();
            timerStart = *timer.milliseconds;
            log.line("Active on 1.0.2.1. Waiting for UI registry.");
        }
        if (attached) {
            const unsigned state = current.load();
            if (!warned && refused.load()) {
                log.line("Using stock pacing: unexpected timer or competing timing change. "
                         "minimum_ms=%.4f minimum_bits=0x%08lx lower_ms=%.4f policy=%u",
                         std::bit_cast<float>(static_cast<LONG>(*timer.minimum)) * 1000.,
                         static_cast<unsigned long>(static_cast<std::uint32_t>(*timer.minimum)),
                         std::bit_cast<float>(static_cast<LONG>(*timer.lowerBound)) * 1000.,
                         unsigned(*timer.useMinimum));
                warned = true;
            }
            const auto now = GetTickCount64();
            const auto cadence = (state & 3) >= 2 || observeOnly ? 2000u : 15000u;
            if (state != last || now - begin >= cadence) {
                const DWORD timerNow = *timer.milliseconds;
                const DWORD delta = timerNow - timerStart; // unsigned wrap
                timerStart = timerNow;
                const auto elapsed = now - begin;
                // Refuse to keep accelerating the menu if a host overrides
                // the timer. Ignore transitions and normal sampling jitter.
                const bool stableMenu = !observeOnly && state == last && (state & 3) >= 2 && changed.load();
                if (elapsed) report(log, last, elapsed, static_cast<double>(frequency.QuadPart), delta);
                if (watch.tooFast(stableMenu, elapsed, delta)) {
                    disable();
                    const bool restored = replace(slot, onWait, nativeWait);
                    log.line("Inactive: timer still running fast. Slot restored=%u", unsigned(restored));
                    return 0;
                }
                if ((state & 3) != (last & 3)) log.line("UI -> %s", screens[state & 3]);
                last = state;
                begin = now;
            }
        }
        // A separate stop notification catches a rapid unload/load even
        // when the shared request has already been set again.
        if (direct) {
            Sleep(50);
        } else if (attached) {
            stopped = WaitForSingleObject(stop, 50) == WAIT_OBJECT_0;
        } else {
            WaitForSingleObject(request, INFINITE);
            stopped = false;
        }
    }
}

using RegisterUnload = void (*)(HMODULE, void (*)());
void closeSignals() noexcept {
    if (stop) CloseHandle(stop);
    if (request) CloseHandle(request);
    stop = request = nullptr;
}

void unload() noexcept {
    if (!registered) return;
    registered = false;
    ResetEvent(request);
    SetEvent(stop);
    if (!owner) closeSignals();
}

DWORD WINAPI startWorker(void* reference) noexcept {
    worker(nullptr);
    if (reference) FreeLibraryAndExitThread(static_cast<HMODULE>(reference), 0);
    return 0;
}
} // namespace

extern "C" __declspec(dllexport) void ViceHookOnLoad() noexcept {
    if (direct || registered) return;
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (!vh) return;
    const auto proc = GetProcAddress(vh, "unloadHandlerRegister");
    if (!proc) return;
    RegisterUnload registerUnload;
    static_assert(sizeof(proc) == sizeof(registerUnload));
    std::memcpy(&registerUnload, &proc, sizeof(proc));
    const bool resident = request != nullptr;
    if (!resident) {
        wchar_t name[96];
        swprintf_s(name, L"Local\\MenuFPSUnlocker-v1-%lu", GetCurrentProcessId());
        request = CreateEventW(nullptr, TRUE, FALSE, name);
        if (!request) return;
        owner = GetLastError() != ERROR_ALREADY_EXISTS;
        swprintf_s(name, L"Local\\MenuFPSUnlocker-stop-v1-%lu", GetCurrentProcessId());
        stop = CreateEventW(nullptr, FALSE, FALSE, name);
        if (!stop) {
            closeSignals();
            return;
        }
    }

    // Only the first owner starts a thread. ViceHook consumes the unload
    // handler on every unload, even if it later reuses the same module.
    if (owner && !resident) {
        HMODULE reference = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                reinterpret_cast<LPCWSTR>(self), &reference)) {
            closeSignals();
            return;
        }
        HANDLE thread = CreateThread(nullptr, 0, startWorker, reference, 0, nullptr);
        if (!thread) {
            FreeLibrary(reference);
            closeSignals();
            return;
        }
        CloseHandle(thread);
    }
    registerUnload(self, unload);
    registered = true;
    SetEvent(request);
}

BOOL WINAPI DllMain(HMODULE mod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = mod;
        direct = GetModuleHandleW(L"ViceHook.dll") == nullptr;
        if (direct) {
            HANDLE t = CreateThread(nullptr, 0, startWorker, nullptr, 0, nullptr);
            if (!t) return FALSE;
            CloseHandle(t);
        }
    }
    return TRUE;
}

#pragma once
#include <Windows.h>
#include <bit>
#include <cstdint>
#include <cstddef>
#include <string_view>

#if !defined(_M_X64)
#error The frame event ABI requires x86-64.
#endif

namespace menu {
using Address = std::uintptr_t;
using Wait = HRESULT (WINAPI*)(void*, UINT, UINT, const void*, UINT, std::uint64_t*);

struct Runtime {
    std::wstring_view exe;
    std::string_view build;
    DWORD stamp;
    DWORD imageSize;
    DWORD buildRva;
    DWORD tableRva;
    DWORD intervalRva;
    DWORD waitRva;
    DWORD statsRva;
};
inline constexpr Runtime builds[] = {
    {L"tequila.exe", "TEQUILA-BUILD-ID:9948c3aeb4d5-20261216220514;",
     1797459694, 0x2bfb000, 0xed27cf, 0x1281518, 0x3a03b0, 0x3a06c0, 0x3a3430},
    {L"vodka.exe", "VODKA-BUILD-ID:6a4f304a73eb-20261217013752;",
     1797472561, 0x4c31000, 0x10daebf, 0x146d498, 0xc40e40, 0x537800, 0x211020},
};
inline constexpr wchar_t gameName[] = L"larp-image-b99f876b74d4a77f.dll";
inline constexpr DWORD gameStamp = 1794606036, gameSize = 0xb06d000;
inline constexpr DWORD registry = 0x999abd8, appAccessor = 0x4df8430;
inline constexpr DWORD flipReturn = 0x248240b, pollReturn = 0x248244e, originReturn = 0x248463e;
inline constexpr DWORD pauseId = 0x01c46ad2, mapId = 0x8646b488;
inline constexpr unsigned waitSlot = 80;

// Ordered inputs to a single compatibility digest. The bytes are available
// only from the local mapped image, never from a bundled reference file.
struct CheckRange { DWORD rva, length; };
inline constexpr CheckRange checkRanges[] = {
    {0x4ec8b50, 8}, {0x4ec8a96, 6}, {0x4ec8ac6, 6}, {appAccessor, 5},
    {0x4e236f0, 7}, {flipReturn - 6, 6}, {pollReturn - 6, 6}, {originReturn - 6, 6},
    // Display setting, elapsed-time clamp, initialization, unscaled timer and secondary clamp.
    {0x22435d9, 25}, {0x2226040, 115}, {0x2226190, 25}, {0x22268c9, 23}, {0x2226833, 111}
};

struct Entry {
    std::uint32_t key, padding;
    Address wrapper;
};
static_assert(sizeof(Entry) == 16);
enum class Screen : unsigned { unknown, other, pause, map };
constexpr bool inMenu(Screen screen) noexcept {
    return screen == Screen::pause || screen == Screen::map;
}

// The game already measures real elapsed time. Its display-rate minimum
// can make a short frame advance the timer by a full 1/30 second.
struct TimerFields {
    volatile LONG* minimum;
    const volatile LONG* lowerBound;
    const volatile BYTE* useMinimum;
    const volatile DWORD* milliseconds;
};
TimerFields timerFields(Address game) noexcept;
bool timerAccessible(TimerFields timer) noexcept;

class MenuClock {
    LONG previous_ = 0;
    bool conflict_ = false;
public:
    static constexpr LONG elapsedFloor = std::bit_cast<LONG>(1.0f / 3000.0f);
    bool enter(TimerFields timer) noexcept;
    void leave(TimerFields timer) noexcept;
};

struct ClockWatch {
    unsigned consecutive = 0;
    bool tooFast(bool stableMenu, ULONGLONG elapsed, DWORD timerMs) noexcept {
        const bool fast = stableMenu && elapsed >= 1900 &&
            static_cast<ULONGLONG>(timerMs) * 100 > elapsed * 115;
        consecutive = fast ? consecutive + 1 : 0;
        return consecutive >= 2;
    }
};
struct Snapshot {
    Screen screen = Screen::unknown;
    int pause = -1, map = -1;
};

const Runtime* identify(Address host, std::wstring_view name, const char** reason = nullptr) noexcept;
bool compatibleGame(Address image) noexcept;
Snapshot sample(Address game) noexcept;
Snapshot inspect(Address game, const volatile Entry* entries, unsigned count) noexcept;
bool replace(Wait* slot, Wait expected, Wait next) noexcept;

enum class Action { original, flip, origin };
constexpr Action decide(Screen screen, bool observe, Address returnRva, UINT kind,
                        UINT timeout, const void* list, UINT flags, const std::uint64_t* token) noexcept {
    if (observe || !inMenu(screen) ||
        timeout != INFINITE || list || flags != 0 || !token) return Action::original;
    if (kind == 2 && returnRva == flipReturn) return Action::flip;
    if (kind == 0 && returnRva == originReturn) return Action::origin;
    return Action::original;
}

// Keep the runtime responsible for issuing frame tokens, counters and Reflex
// markers. A zero *timeout* polls the event. A zero *interval* would select 60 Hz.
inline HRESULT forward(Wait original, Action action, void* device, UINT kind, UINT timeout,
                       const void* list, UINT flags, std::uint64_t* token) noexcept {
    if (action == Action::original) return original(device, kind, timeout, list, flags, token);
    constexpr UINT tokenOnTimeout = 2;
    const auto hr = original(device, kind, 0, list, action == Action::origin ? tokenOnTimeout : 0, token);
    return hr == S_FALSE ? S_OK : hr;
}
} // namespace menu

#include "runtime.hpp"
#include <bcrypt.h>
#include <cstring>

namespace menu {
namespace {
template<typename T> T at(Address location) noexcept {
    return *reinterpret_cast<const volatile T*>(location);
}

bool matches(Address base, DWORD stamp, DWORD size) noexcept {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (!base || dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew < 0x40 || dos->e_lfanew > 0x1000) return false;
    const auto* h = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    return h->Signature == IMAGE_NT_SIGNATURE && h->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
        h->FileHeader.TimeDateStamp == stamp && h->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
        h->OptionalHeader.SizeOfImage == size;
}

constexpr DWORD inputSize() noexcept {
    DWORD total = 0;
    for (auto range : checkRanges) {
        if (!range.length || range.rva >= gameSize || range.length > gameSize - range.rva) return 0;
        total += range.length;
    }
    return total;
}
static_assert(inputSize() == 349);

bool digestMatches(BYTE* input, DWORD length, const Digest& expected) noexcept {
    Digest digest{};
    const auto status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, input, length,
                                   digest.data(), static_cast<ULONG>(digest.size()));
    return status == 0 && digest == expected;
}

bool matchesLayout(Address image) noexcept {
    // SHA-256 of all ranges concatenated in declaration order. Run only at
    // startup. A missing provider or unreadable image must never enable a hook.
    constexpr auto expected = parseDigest("d372ccfe12eba239798c29fcf688021224fd859f29fa038b83e1664120a2ea1f");
    BYTE input[inputSize()];
    DWORD offset = 0;
    for (auto range : checkRanges) {
        std::memcpy(input + offset, reinterpret_cast<const void*>(image + range.rva), range.length);
        offset += range.length;
    }
    return digestMatches(input, sizeof(input), expected);
}

// A wrapper's virtual accessor returns its embedded context at +0x18. Never
// invoke a game function on the submit thread or keep a wrapper across frames.
int lookup(Address game, const volatile Entry* table, unsigned count, DWORD id) noexcept {
    unsigned lo = 0, hi = count;
    while (lo < hi) {
        const auto mid = (lo + hi) / 2;
        if (table[mid].key < id) lo = mid + 1;
        else hi = mid;
    }
    if (lo == count || table[lo].key != id) return 0;
    const Address p = table[lo].wrapper;
    if (!p) return 0;
    const Address vt = at<Address>(p);
    if (vt < game || vt > game + gameSize - 0x30 || at<Address>(vt + 0x28) != game + appAccessor)
        return -1;
    const int value = at<unsigned char>(p + 0x18 + 0x22);
    return table[lo].wrapper == p && table[lo].key == id ? value : -1;
}

const Runtime* findRuntime(Address host, std::wstring_view name, const char*& issue,
                           std::span<const Runtime> profiles) noexcept {
    issue = "unsupported runtime executable";
    for (const Runtime& r : profiles) {
        if (name.size() != r.exe.size() ||
            _wcsnicmp(name.data(), r.exe.data(), name.size()) != 0) continue;
        issue = "unsupported runtime timestamp or image size";
        if (!matches(host, r.stamp, r.imageSize)) continue;
        // The name and PE metadata select a unique candidate. Verify its
        // build marker (when present), table and frame wait before attaching.
        const auto table = host + r.tableRva;
        if (!r.build.empty() &&
            std::memcmp(reinterpret_cast<const void*>(host + r.buildRva), r.build.data(), r.build.size())) {
            issue = "unsupported runtime build ID";
            return nullptr;
        }
        if (at<Address>(table + 78 * 8) != host + r.intervalRva ||
            at<Address>(table + waitSlot * 8) != host + r.waitRva ||
            at<Address>(table + 81 * 8) != host + r.statsRva) {
            issue = "device table changed, check for conflicting plugins";
            return nullptr;
        }
        if (!digestMatches(reinterpret_cast<BYTE*>(host + r.waitRva), r.waitSize, r.waitDigest)) {
            issue = "runtime frame wait fingerprint mismatch";
            return nullptr;
        }
        issue = nullptr;
        return &r;
    }
    return nullptr;
}
} // namespace

const Runtime* identify(Address host, std::wstring_view name, const char** reason,
                        std::span<const Runtime> profiles) noexcept {
    const char* issue = nullptr;
    __try {
        const Runtime* rt = findRuntime(host, name, issue, profiles);
        if (reason) *reason = issue;
        return rt;
    } __except(GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
               GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ?
               EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        if (reason) *reason = "unreadable runtime image";
        return nullptr;
    }
}

bool compatibleGame(Address image) noexcept {
    __try {
        return matches(image, gameStamp, gameSize) && matchesLayout(image);
    } __except(GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
               GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ?
               EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

TimerFields timerFields(Address game) noexcept {
    return {reinterpret_cast<volatile LONG*>(game + 0x6849844),
            reinterpret_cast<const volatile LONG*>(game + 0x6847660),
            reinterpret_cast<const volatile BYTE*>(game + 0x7453cc0),
            // This unscaled timer still ticks in pause/map and uses the
            // same minimum-step clamp. Gameplay-only timers freeze there.
            reinterpret_cast<const volatile DWORD*>(game + 0xa958380)};
}

bool timerAccessible(TimerFields timer) noexcept {
    for (const volatile void* field : {static_cast<const volatile void*>(timer.minimum),
                                      static_cast<const volatile void*>(timer.lowerBound),
                                      static_cast<const volatile void*>(timer.useMinimum),
                                      static_cast<const volatile void*>(timer.milliseconds)}) {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(const_cast<const void*>(field), &info, sizeof(info)) ||
            info.State != MEM_COMMIT || (info.Protect != PAGE_READWRITE && info.Protect != PAGE_WRITECOPY))
            return false;
    }
    return true;
}

void MenuClock::leave(TimerFields timer) noexcept {
    // Never overwrite a newer value from a settings apply or another plugin.
    if (previous_) InterlockedCompareExchange(timer.minimum, previous_, elapsedFloor);
    previous_ = 0;
    conflict_ = false;
}

bool MenuClock::enter(TimerFields timer) noexcept {
    if (conflict_) return false;
    const LONG value = *timer.minimum;
    const BYTE policy = *timer.useMinimum;
    if (*timer.lowerBound == elapsedFloor && policy <= 1) {
        if (previous_) {
            if (value == elapsedFloor) return true;
        } else if (policy == 0) {
            return true; // The timer already uses only the engine's lower bound.
        } else {
            // 1000 is the 1 ms step of LARP More Better's unlimited frame rate.
            for (float fps : {20.f, 30.f, 40.f, 60.f, 1000.f}) {
                if (value == std::bit_cast<LONG>(1.f / fps) &&
                    InterlockedCompareExchange(timer.minimum, elapsedFloor, value) == value) {
                    previous_ = value;
                    return true;
                }
            }
        }
    }
    leave(timer);
    conflict_ = true;
    return false;
}

Snapshot inspect(Address game, const volatile Entry* entries, unsigned count) noexcept {
    if (!entries || !count || count > 4096) return {};
    Snapshot out;
    out.pause = lookup(game, entries, count, pauseId);
    out.map = lookup(game, entries, count, mapId);
    // The title uses state == 2 for the current page and >= 2 for a page
    // still in the stack beneath another tab. Reject unexpected enum values.
    if (out.pause < 0 || out.map < 0 || out.pause > 3 || out.map > 3) return out;
    out.screen = out.map >= 2 ? Screen::map : out.pause >= 2 ? Screen::pause : Screen::other;
    return out;
}

Snapshot sample(Address game) noexcept {
    // The UI can rebuild its app array at a load boundary. A fault or a
    // changed pointer means native pacing for this frame, never a stale latch.
    __try {
        const Address manager = at<Address>(game + registry);
        if (!manager) return {};
        const auto entries = at<Address>(manager + 0x20);
        const auto count = at<unsigned short>(manager + 0x28);
        auto result = inspect(game, reinterpret_cast<const volatile Entry*>(entries), count);
        if (at<Address>(game + registry) != manager || at<Address>(manager + 0x20) != entries ||
            at<unsigned short>(manager + 0x28) != count) return {};
        return result;
    } __except(GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ||
               GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ?
                   EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return {};
    }
}

bool replace(Wait* slot, Wait expected, Wait next) noexcept {
    // Only the aligned pointer in the emulated device table changes. The
    // target function and the game's own instructions stay unmodified.
    DWORD before = 0, ignored = 0;
    if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &before)) return false;
    auto* address = reinterpret_cast<void* volatile*>(slot);
    auto* old = InterlockedCompareExchangePointer(address,
        reinterpret_cast<void*>(next), reinterpret_cast<void*>(expected));
    const bool swapped = old == reinterpret_cast<void*>(expected);
    if (!VirtualProtect(slot, sizeof(*slot), before, &ignored)) {
        if (swapped) InterlockedCompareExchangePointer(address,
            reinterpret_cast<void*>(expected), reinterpret_cast<void*>(next));
        VirtualProtect(slot, sizeof(*slot), before, &ignored);
        return false;
    }
    return swapped;
}
} // namespace menu

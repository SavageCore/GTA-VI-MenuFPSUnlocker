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
static_assert(inputSize() == 50);

bool matchesLayout(Address image) noexcept {
    // SHA-256 of all ranges concatenated in declaration order. Run only at
    // startup. A missing provider or unreadable image must never enable a hook.
    constexpr BYTE expected[] = {
        0xc6, 0xc7, 0xf6, 0xca, 0x52, 0x92, 0xfc, 0xe5, 0x18, 0x0f, 0xa2, 0x1e, 0x92, 0x8d, 0xc0, 0x74,
        0xa2, 0x85, 0x70, 0xa6, 0xac, 0x65, 0xac, 0x8c, 0x7c, 0xd4, 0x8d, 0x90, 0x3a, 0xa5, 0xb8, 0x17
    };
    BYTE input[inputSize()], digest[sizeof(expected)]{};
    DWORD offset = 0;
    for (auto range : checkRanges) {
        std::memcpy(input + offset, reinterpret_cast<const void*>(image + range.rva), range.length);
        offset += range.length;
    }
    const auto status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, input, sizeof(input),
                                   digest, sizeof(digest));
    return status == 0 && std::memcmp(digest, expected, sizeof(expected)) == 0;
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
} // namespace

const Runtime* identify(Address host, std::wstring_view name) noexcept {
    for (const Runtime& r : builds) {
        if (name.size() != r.exe.size() ||
            _wcsnicmp(name.data(), r.exe.data(), name.size()) != 0 ||
            !matches(host, r.stamp, r.imageSize)) continue;
        const auto table = host + r.tableRva;
        if (std::memcmp(reinterpret_cast<const void*>(host + r.buildRva), r.build.data(), r.build.size()) ||
            at<Address>(table + 78 * 8) != host + r.intervalRva ||
            at<Address>(table + 80 * 8) != host + r.waitRva ||
            at<Address>(table + 81 * 8) != host + r.statsRva) return nullptr;
        return &r;
    }
    return nullptr;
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
    } __except(GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ?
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

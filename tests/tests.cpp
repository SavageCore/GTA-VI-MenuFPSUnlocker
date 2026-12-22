#include "runtime.hpp"
#include "log.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

using namespace menu;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); std::exit(1); } } while (false)

namespace {
struct Fixture {
    Address vt[6]{};
    struct App { Address table; unsigned char pad[50]; unsigned char state; };
    static_assert(offsetof(App, state) == 0x3a);
    App pause{reinterpret_cast<Address>(vt), {}, 0};
    App map{reinterpret_cast<Address>(vt), {}, 0};
    Entry entries[4] = {{0, 0, 0}, {pauseId, 0, reinterpret_cast<Address>(&pause)},
                        {mapId, 0, reinterpret_cast<Address>(&map)}, {0xffffffff, 0, 0}};
    Address base = reinterpret_cast<Address>(vt) - 0x1000;
    Fixture() { vt[5] = base + appAccessor; }
    Screen screen() const { return inspect(base, entries, 4).screen; }
};

UINT seenKind, seenTimeout, seenFlags;
HRESULT response;
unsigned calls, tokens;
HRESULT WINAPI fake(void*, UINT kind, UINT timeout, const void*, UINT flags, std::uint64_t* token) {
    ++calls;
    seenKind = kind; seenTimeout = timeout; seenFlags = flags;
    if (kind == 0 && (response == S_OK || (response == S_FALSE && (flags & 2)))) *token = ++tokens;
    return response;
}
HRESULT WINAPI other(void*, UINT, UINT, const void*, UINT, std::uint64_t*) { return E_UNEXPECTED; }

void policy() {
    Fixture fx;
    std::uint64_t token = 7;
    CHECK(!compatibleGame(0));
    CHECK(!compatibleGame(reinterpret_cast<Address>(GetModuleHandleW(nullptr))));
    CHECK(fx.screen() == Screen::other);
    CHECK(inspect(0, nullptr, 1).screen == Screen::unknown);
    CHECK(inspect(0, fx.entries, 4097).screen == Screen::unknown);
    CHECK(sample(0).screen == Screen::unknown);
    fx.vt[5] = 0;
    CHECK(fx.screen() == Screen::unknown);
    fx.vt[5] = fx.base + appAccessor;
    fx.map.state = 255;
    CHECK(fx.screen() == Screen::unknown);
    fx.map.state = 2;
    CHECK(fx.screen() == Screen::map);
    fx.map.state = 0;
    auto flip = [&] { return decide(fx.screen(), false, flipReturn, 2, INFINITE, nullptr, 0, &token); };
    for (int i = 0; i < 50; ++i) {
        CHECK(flip() == Action::original);
        fx.pause.state = 1;
        CHECK(flip() == Action::original);
        fx.pause.state = 2;
        CHECK(fx.screen() == Screen::pause && flip() == Action::flip);
        fx.pause.state = 3;
        CHECK(flip() == Action::flip);
        fx.map.state = 2;
        CHECK(fx.screen() == Screen::map && flip() == Action::flip);
        fx.map.state = 0;
        fx.pause.state = 0;
        CHECK(flip() == Action::original);
    }
    for (auto s : {Screen::unknown, Screen::other, Screen::pause, Screen::map}) {
        CHECK(decide(s, true, flipReturn, 2, INFINITE, nullptr, 0, &token) == Action::original);
        CHECK(decide(s, false, 1, 2, INFINITE, nullptr, 0, &token) == Action::original);
        CHECK(decide(s, false, flipReturn, 2, 20, nullptr, 0, &token) == Action::original);
        CHECK(decide(s, false, flipReturn, 1, INFINITE, nullptr, 0, &token) == Action::original);
        CHECK(decide(s, false, flipReturn, 2, INFINITE, nullptr, 1, &token) == Action::original);
        CHECK(decide(s, false, flipReturn, 2, INFINITE, &fx, 0, &token) == Action::original);
        CHECK(decide(s, false, flipReturn, 2, INFINITE, nullptr, 0, nullptr) == Action::original);
        CHECK(decide(s, false, pollReturn, 0, 0, nullptr, 2, &token) == Action::original);
    }
    fx.map.state = 2;
    response = S_FALSE;
    for (int i = 0; i < 100000; ++i) {
        CHECK(forward(fake, flip(), nullptr, 2, INFINITE, nullptr, 0, &token) == S_OK);
        CHECK(seenKind == 2 && seenTimeout == 0 && seenFlags == 0 && token == 7);
    }
    CHECK(tokens == 0 && calls == 100000);
    const auto action = decide(fx.screen(), false, originReturn, 0, INFINITE, nullptr, 0, &token);
    CHECK(action == Action::origin);
    CHECK(forward(fake, action, nullptr, 0, INFINITE, nullptr, 0, &token) == S_OK);
    CHECK(tokens == 1 && token == 1 && seenTimeout == 0 && seenFlags == 2);
    response = E_FAIL;
    CHECK(forward(fake, flip(), nullptr, 2, INFINITE, nullptr, 0, &token) == E_FAIL);
    fx.map.state = 0;
    response = S_FALSE;
    CHECK(forward(fake, flip(), nullptr, 2, INFINITE, nullptr, 0, &token) == S_FALSE);
    CHECK(seenTimeout == INFINITE && seenFlags == 0);
    puts("PASS 50 UI cycles, 100000 map waits, origin tokens, error and filter cases");
}

void swaps() {
    auto slot = static_cast<Wait*>(VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    CHECK(slot);
    *slot = fake;
    DWORD prev;
    CHECK(VirtualProtect(slot, 4096, PAGE_READONLY, &prev));
    for (int i = 0; i < 100; ++i) {
        CHECK(replace(slot, fake, other));
        CHECK(!replace(slot, fake, fake));
        CHECK(*slot == other);
        CHECK(replace(slot, other, fake));
        CHECK(*slot == fake);
    }
    MEMORY_BASIC_INFORMATION mbi{};
    CHECK(VirtualQuery(slot, &mbi, sizeof(mbi)) && mbi.Protect == PAGE_READONLY);
    CHECK(VirtualFree(slot, 0, MEM_RELEASE));
    puts("PASS 100 slot install/restore cycles, conflict detection and protection restore");
}

void rotation() {
    namespace fs = std::filesystem;
    auto file = fs::temp_directory_path() / (L"menu-test-" + std::to_wstring(GetCurrentProcessId()) + L".log");
    const fs::path archive = file.wstring() + L".1";
    CHECK(!fs::exists(file) && !fs::exists(archive));
    {
        DiagnosticLog log(file.c_str(), "observe", 512);
        log.start();
        for (int i = 0; i < 80; ++i) log.line("sample %d", i);
    }
    for (const auto& f : {file, archive}) {
        std::ifstream input(f);
        std::string first;
        CHECK(std::getline(input, first));
        CHECK(first.find("Starting MenuFPSUnlocker v" MENU_FPS_VERSION " mode=observe") != std::string::npos);
        CHECK(fs::file_size(f) < 600);
    }
    fs::remove(file);
    fs::remove(archive);
    puts("PASS rolling diagnostic log, version and mode");
}

void timing() {
    LONG minimum = 0, lower = MenuClock::elapsedFloor;
    BYTE policyFlag = 1;
    DWORD ticks = 0;
    const TimerFields fields{&minimum, &lower, &policyFlag, &ticks};
    MenuClock clock;
    for (float cap : {20.f, 30.f, 40.f, 60.f, 1000.f}) {
        const auto initial = std::bit_cast<LONG>(1.f / cap);
        minimum = initial;
        for (int fps : {24, 30, 45, 60, 75, 120, 144, 240}) {
            double elapsed = 0;
            for (int k = 0; k < fps; ++k) {
                CHECK(clock.enter(fields));
                const float dt = 1.f / static_cast<float>(fps);
                elapsed += (std::max)(std::bit_cast<float>(minimum), dt);
            }
            CHECK(std::abs(elapsed - 1.) < 0.00001);
            clock.leave(fields);
            CHECK(minimum == initial);
        }
    }
    minimum = std::bit_cast<LONG>(1.f / 30.f);
    CHECK(clock.enter(fields));
    const LONG replacement = std::bit_cast<LONG>(1.f / 60.f);
    minimum = replacement;
    CHECK(!clock.enter(fields) && !clock.enter(fields));
    clock.leave(fields);
    CHECK(minimum == replacement);
    lower = 0;
    CHECK(!clock.enter(fields) && minimum == replacement);
    clock.leave(fields);
    lower = MenuClock::elapsedFloor;
    policyFlag = 0;
    CHECK(clock.enter(fields) && minimum == replacement);
    clock.leave(fields);
    policyFlag = 1;
    minimum = 0;
    CHECK(!clock.enter(fields) && minimum == 0);

    ClockWatch watch;
    CHECK(!watch.tooFast(true, 2000, 2300));
    CHECK(!watch.tooFast(true, 2000, 4000));
    CHECK(!watch.tooFast(false, 2000, 4000));
    CHECK(!watch.tooFast(true, 100, 800));
    CHECK(!watch.tooFast(true, 2000, 4000));
    CHECK(watch.tooFast(true, 2000, 4000));
    puts("PASS simulated clock at 24-240 FPS, conflicts, restoration and overspeed protection");
}

void checkRuntimeGuards(BYTE* image, const Runtime& rt) {
    const auto host = reinterpret_cast<Address>(image);
    auto* slots = reinterpret_cast<Address*>(image + rt.tableRva);
    const char* reason = nullptr;
    CHECK(!identify(host, L"unknown.exe", &reason) && std::strstr(reason, "executable"));
    for (auto i : {78, 80, 81}) {
        ++slots[i];
        CHECK(!identify(host, rt.exe, &reason) && std::strstr(reason, "device table"));
        --slots[i];
    }
    if (!rt.build.empty()) {
        image[rt.buildRva] ^= 1;
        CHECK(!identify(host, rt.exe, &reason) && std::strstr(reason, "build ID"));
        image[rt.buildRva] ^= 1;
    }
    for (DWORD offset : {0ul, rt.waitSize / 2, rt.waitSize - 1}) {
        image[rt.waitRva + offset] ^= 1;
        CHECK(!identify(host, rt.exe, &reason) && std::strstr(reason, "fingerprint"));
        image[rt.waitRva + offset] ^= 1;
    }
}

void runtimeProfiles() {
    for (const auto& rt : builds) {
        auto* image = static_cast<BYTE*>(VirtualAlloc(nullptr, rt.imageSize, MEM_RESERVE, PAGE_NOACCESS));
        CHECK(image && VirtualAlloc(image, 4096, MEM_COMMIT, PAGE_READWRITE));
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image);
        dos->e_magic = IMAGE_DOS_SIGNATURE;
        dos->e_lfanew = 0x80;
        auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
        nt->Signature = IMAGE_NT_SIGNATURE;
        nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
        nt->FileHeader.TimeDateStamp = rt.stamp;
        nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        nt->OptionalHeader.SizeOfImage = rt.imageSize;
        const auto host = reinterpret_cast<Address>(image);
        const char* reason = nullptr;
        CHECK(!identify(host, rt.exe, &reason) && std::strstr(reason, "unreadable"));
        if (!rt.build.empty()) {
            CHECK(VirtualAlloc(image + rt.buildRva, rt.build.size(), MEM_COMMIT, PAGE_READWRITE));
            std::memcpy(image + rt.buildRva, rt.build.data(), rt.build.size());
        }
        CHECK(VirtualAlloc(image + rt.waitRva, rt.waitSize, MEM_COMMIT, PAGE_READWRITE));
        CHECK(VirtualAlloc(image + rt.tableRva, 82 * sizeof(Address), MEM_COMMIT, PAGE_READWRITE));
        auto* slots = reinterpret_cast<Address*>(image + rt.tableRva);
        slots[78] = host + rt.intervalRva;
        slots[80] = host + rt.waitRva;
        slots[81] = host + rt.statsRva;
        checkRuntimeGuards(image, rt);
        // Even a matching marker and valid table cannot authorize synthetic code.
        CHECK(!identify(host, rt.exe, &reason) && std::strstr(reason, "fingerprint"));
        // Exercise positive selection in CI with a private copy of the profiles
        // and the standard SHA-256 test vector for "abc".
        auto fixtures = std::to_array(builds);
        auto& current = fixtures[static_cast<size_t>(&rt - builds)];
        current.waitSize = 3;
        current.waitDigest = parseDigest("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        std::memcpy(image + rt.waitRva, "abc", 3);
        CHECK(identify(host, rt.exe, &reason, fixtures) == &current && !reason);
        CHECK(!identify(host, rt.exe, &reason) && std::strstr(reason, "fingerprint"));
        ++nt->FileHeader.TimeDateStamp;
        CHECK(!identify(host, rt.exe, &reason, fixtures) && std::strstr(reason, "timestamp"));
        --nt->FileHeader.TimeDateStamp;
        ++nt->OptionalHeader.SizeOfImage;
        CHECK(!identify(host, rt.exe, &reason, fixtures) && std::strstr(reason, "image size"));
        CHECK(VirtualFree(image, 0, MEM_RELEASE));
    }
    puts("PASS runtime profiles, build IDs, image faults, device entries and fingerprints");
}

// SEC_IMAGE_NO_EXECUTE maps PE sections in their normal layout without
// loading dependencies or running any code from the runtime or title.
void checkImage(const wchar_t* file, bool game) {
    auto h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(h != INVALID_HANDLE_VALUE);
    HANDLE mapping = CreateFileMappingW(h, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    CHECK(mapping);
    auto* data = static_cast<const unsigned char*>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0));
    CHECK(data);
    auto address = reinterpret_cast<Address>(data);
    if (game) {
        CHECK(compatibleGame(address));
        // Make a private, sparse test fixture. Never alter the mapped file.
        auto* copy = static_cast<BYTE*>(VirtualAlloc(nullptr, gameSize, MEM_RESERVE, PAGE_NOACCESS));
        CHECK(copy);
        const auto local = reinterpret_cast<Address>(copy);
        CHECK(VirtualAlloc(copy, 4096, MEM_COMMIT, PAGE_READWRITE));
        std::memcpy(copy, data, 4096);
        CHECK(!compatibleGame(local)); // Header alone, unreadable check ranges.
        for (auto range : checkRanges) {
            CHECK(VirtualAlloc(copy + range.rva, range.length, MEM_COMMIT, PAGE_READWRITE));
            std::memcpy(copy + range.rva, data + range.rva, range.length);
        }
        CHECK(compatibleGame(local));
        unsigned mutations = 0;
        for (auto range : checkRanges) {
            for (DWORD i = 0; i < range.length; ++i) {
                copy[range.rva + i] ^= 1;
                CHECK(!compatibleGame(local));
                copy[range.rva + i] ^= 1;
                ++mutations;
            }
        }
        CHECK(compatibleGame(local));
        CHECK(VirtualFree(copy, 0, MEM_RELEASE));
        std::printf("PASS rejected incomplete image and %u single-byte changes\n", mutations);
    } else {
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(address);
        const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(address + dos->e_lfanew);
        const Runtime* rt = nullptr;
        const auto name = std::filesystem::path(file).filename().wstring();
        for (const auto& candidate : builds) {
            if (_wcsicmp(name.c_str(), candidate.exe.data()) == 0 &&
                nt->FileHeader.TimeDateStamp == candidate.stamp &&
                nt->OptionalHeader.SizeOfImage == candidate.imageSize) {
                rt = &candidate;
                break;
            }
        }
        CHECK(rt);
        auto* copy = static_cast<BYTE*>(VirtualAlloc(nullptr, rt->imageSize, MEM_RESERVE, PAGE_NOACCESS));
        CHECK(copy && VirtualAlloc(copy, 4096, MEM_COMMIT, PAGE_READWRITE));
        std::memcpy(copy, data, 4096);
        if (!rt->build.empty()) {
            CHECK(VirtualAlloc(copy + rt->buildRva, rt->build.size(), MEM_COMMIT, PAGE_READWRITE));
            std::memcpy(copy + rt->buildRva, data + rt->buildRva, rt->build.size());
        }
        CHECK(VirtualAlloc(copy + rt->waitRva, rt->waitSize, MEM_COMMIT, PAGE_READWRITE));
        std::memcpy(copy + rt->waitRva, data + rt->waitRva, rt->waitSize);
        CHECK(VirtualAlloc(copy + rt->tableRva, 82 * sizeof(Address), MEM_COMMIT, PAGE_READWRITE));
        const auto original = reinterpret_cast<const Address*>(address + rt->tableRva);
        auto* local = reinterpret_cast<Address*>(copy + rt->tableRva);
        auto base = nt->OptionalHeader.ImageBase;
        if (original[80] == address + rt->waitRva) base = address;
        const auto relocated = reinterpret_cast<Address>(copy);
        for (auto i : {78, 80, 81}) local[i] = relocated + original[i] - base;
        const char* reason = nullptr;
        CHECK(identify(relocated, name, &reason) == rt && !reason);
        checkRuntimeGuards(copy, *rt);
        CHECK(identify(relocated, name, &reason) == rt && !reason);
        std::printf("PASS runtime %s\n", rt->label);
        CHECK(VirtualFree(copy, 0, MEM_RELEASE));
    }
    UnmapViewOfFile(data);
    CloseHandle(mapping);
    CloseHandle(h);
    puts("PASS local image layout");
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc >= 3) {
        checkImage(argv[1], true);
        for (int i = 2; i < argc; ++i) checkImage(argv[i], false);
    } else if (argc == 2) {
        wchar_t exe[MAX_PATH];
        CHECK(GetModuleFileNameW(nullptr, exe, MAX_PATH));
        auto log = std::filesystem::path(exe).parent_path() / "MenuFPSUnlocker.log";
        auto before = std::filesystem::exists(log) ? std::filesystem::file_size(log) : 0;
        HMODULE mod = LoadLibraryW(argv[1]);
        CHECK(mod && GetProcAddress(mod, "ViceHookOnLoad"));
        for (int i = 0; i < 100; ++i) {
            std::ifstream in(log);
            std::string line;
            in.seekg(static_cast<std::streamoff>(before));
            while (std::getline(in, line)) {
                if (line.find("Inactive: unsupported runtime") != std::string::npos) {
                    puts("PASS unsupported process, real ASI loaded and inactive");
                    return 0;
                }
            }
            Sleep(20);
        }
        CHECK(false);
    } else {
        runtimeProfiles();
        policy();
        swaps();
        rotation();
        timing();
    }
}

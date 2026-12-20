#include "update.hpp"
#include <roapi.h>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace menu::updates;
namespace fs = std::filesystem;

void expect(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

template<class Action>
void reject(Action action, const char* message) {
    try { action(); } catch (...) { return; }
    throw std::runtime_error(message);
}

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    expect(in.good(), "Cannot read test file");
    return {std::istreambuf_iterator<char>(in), {}};
}

std::string metadata(const std::string& tag, const std::string& data) {
    const auto name = "MenuFPSUnlocker-" + tag + "-win64.zip";
    return "{\"draft\":false,\"prerelease\":false,\"tag_name\":\"" + tag +
        "\",\"assets\":[{\"name\":\"" + name + "\",\"state\":\"uploaded\",\"size\":" +
        std::to_string(data.size()) + ",\"browser_download_url\":\"https://github.com/"
        "davidbelesp/GTA-VI-MenuFPSUnlocker/releases/download/" + tag + "/" + name +
        "\",\"digest\":\"sha256:" + sha256(data) + "\"}]}";
}

void releases() {
    expect(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
           "Incorrect SHA-256");
    auto json = metadata("v0.1.10", "x");
    expect(parseRelease(json, "v0.1.9").has_value(), "Numeric ordering failed");
    expect(!parseRelease(json, "v0.1.10") && !parseRelease(json, "v0.2.0"), "Downgrade allowed");
    for (auto tag : {"v0.2", "0.2.0", "v0.2.1-rc", "v0.2.1.1", "v1.2.03", "v1.2.4294967296",
                     "v-1.0.0", "v1.2.", "v0.3.0/../file"})
        reject([&] { parseRelease(metadata(tag, "x"), version); }, "Bad tag accepted");
    auto invalid = [&](const std::string& from, const std::string& to) {
        auto changed = json;
        changed.replace(json.find(from), from.size(), to);
        reject([&] { parseRelease(changed, "v0.1.9"); }, "Bad release accepted");
    };
    invalid("draft\":false", "draft\":true");
    invalid("prerelease\":false", "prerelease\":true");
    invalid("size\":1", "size\":99999999");
    invalid("uploaded", "open");
    invalid("github.com", "example.com");
    invalid("sha256:", "bogus:");
    invalid("win64.zip", "arm64.zip");
    invalid("]}", "," + json.substr(json.find("[{") + 1));
    reject([] { parseRelease("???", version); }, "Bad JSON accepted");
}

std::string verifyLocal(const fs::path& path) {
    auto zip = read(path);
    auto asset = *parseRelease(metadata(version, zip), "v0.0.0");
    auto plugin = verify(asset, zip);
    zip.at(1) ^= 1;
    reject([&] { verify(asset, zip); }, "Tampered ZIP accepted");
    zip[1] ^= 1;
    asset.tag = "v999.0.0";
    reject([&] { verify(asset, zip); }, "Wrong DLL version accepted");
    return plugin;
}

void simulate(const fs::path& root) {
    releases();
    const auto plugin = verifyLocal(root / "good.zip");
    for (auto name : {"missing.zip", "corrupt.zip", "duplicate.zip", "badpe.zip", "large.zip", "junk.zip"}) {
        expect(fs::is_regular_file(root / name), "ZIP fixture missing");
        reject([&] { verifyLocal(root / name); }, "Invalid archive accepted");
    }

    auto target = root / "MenuFPSUnlocker.asi";
    auto backup = root / "MenuFPSUnlocker.asi.bak";
    auto flag = root / "MenuFPSUnlocker.no-update";
    const auto original = read(target);
    const auto hash = sha256(original);
    expect(plugin != original, "Upgrade fixture is not distinct");
    std::ofstream(flag).close();
    expect(!enabled(target), "Offline marker ignored");
    reject([&] { install(target, hash, plugin); }, "Offline installation allowed");
    fs::remove(flag);
    reject([&] { install(target, "stale", plugin); }, "Changed installation replaced");
    const auto locked = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(locked != INVALID_HANDLE_VALUE, "Cannot lock test installation");
    reject([&] { install(target, hash, plugin); }, "Locked installation replaced");
    CloseHandle(locked);
    expect(read(target) == original && !fs::exists(backup), "Failed update modified original");

    // Map the test ASI as an image without executing it, then replace the file on disk.
    const auto mapped = LoadLibraryExW(target.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    expect(mapped != nullptr, "Cannot map test plugin");
    install(target, hash, plugin);
    expect(read(target) == plugin && read(backup) == original, "Wrong installed file or backup");
    FreeLibrary(mapped);
    install(target, sha256(plugin), original);
    expect(read(target) == original && read(backup) == plugin, "Backup rotation failed");
    for (const auto& file : fs::directory_iterator(root))
        expect(file.path().extension() != L".tmp", "Staging file left behind");
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 1;
    int result = 0;
    try {
        expect(argc >= 2, "Expected fixture directory, --verify ZIP or --probe");
        if (std::wstring_view(argv[1]) == L"--probe") {
            // Explicit read-only integration test. Never load or install the downloaded code.
            const auto asset = latest("v0.0.0");
            expect(asset.has_value(), "No release found");
            const auto bytes = verify(*asset, download(*asset));
            std::cout << "GitHub " << asset->tag << " verified ASI sha256 " << sha256(bytes) << '\n';
            std::cout << version << (latest(version) ? " update available" : " no upgrade") << '\n';
        } else if (argc == 3 && std::wstring_view(argv[1]) == L"--verify") {
            std::cout << "Verified ASI sha256 " << sha256(verifyLocal(argv[2])) << '\n';
        } else {
            simulate(argv[1]);
            std::cout << "PASS release validation, upgrade and rollback copy\n";
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        result = 1;
    } catch (...) {
        std::cerr << "Unexpected WinRT error\n";
        result = 1;
    }
    RoUninitialize();
    return result;
}

#include "update.hpp"
#include "log.hpp"
#include <bcrypt.h>
#include <miniz.h>
#include <roapi.h>
#include <array>
#include <cstring>
#include <stdexcept>

namespace menu::updates {
namespace fs = std::filesystem;
namespace {
constexpr wchar_t filename[] = L"MenuFPSUnlocker.asi";

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct Archive {
    mz_zip_archive zip{};
    explicit Archive(std::string_view bytes) {
        require(mz_zip_reader_init_mem(&zip, bytes.data(), bytes.size(), 0) != 0, "Invalid ZIP");
    }
    ~Archive() { mz_zip_reader_end(&zip); }

    // Extract the two root files in memory. Never construct a path from a ZIP entry.
    std::string read(std::string_view name, size_t limit) {
        std::string result;
        const auto count = mz_zip_reader_get_num_files(&zip);
        require(count <= 64, "Too many ZIP entries");
        for (mz_uint i = 0; i < count; ++i) {
            mz_zip_archive_file_stat stat{};
            require(mz_zip_reader_file_stat(&zip, i, &stat) != 0, "Invalid ZIP directory");
            if (name != stat.m_filename) continue;
            require(result.empty() && !stat.m_is_directory && !stat.m_is_encrypted &&
                    stat.m_is_supported && stat.m_uncomp_size && stat.m_uncomp_size <= limit &&
                    mz_zip_reader_get_filename(&zip, i, nullptr, 0) == name.size() + 1,
                    "Duplicate, oversized or invalid ZIP entry");
            result.resize(stat.m_uncomp_size);
            require(mz_zip_reader_extract_to_mem(&zip, i, result.data(), result.size(), 0) != 0,
                    "ZIP extraction failed");
        }
        require(!result.empty(), "Missing required ZIP entry");
        return result;
    }
};

void validatePlugin(std::string_view bytes, std::string_view tag) {
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    require(bytes.size() >= sizeof(dos) + sizeof(nt), "Truncated ASI");
    std::memcpy(&dos, bytes.data(), sizeof(dos));
    require(dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew >= static_cast<LONG>(sizeof(dos)) &&
            static_cast<size_t>(dos.e_lfanew) <= bytes.size() - sizeof(nt), "Invalid PE header");
    std::memcpy(&nt, bytes.data() + dos.e_lfanew, sizeof(nt));
    require(nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
            (nt.FileHeader.Characteristics & IMAGE_FILE_DLL) &&
            nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
            bytes.find("ViceHookOnLoad") != bytes.npos &&
            bytes.find("Starting MenuFPSUnlocker " + std::string(tag) + " mode=") != bytes.npos,
            "Expected an x64 MenuFPSUnlocker ASI matching the tag");
}

struct File {
    HANDLE handle;
    ~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
};

std::string readPlugin(const fs::path& path) {
    File file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                          OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    require(file.handle != INVALID_HANDLE_VALUE && GetFileInformationByHandle(file.handle, &info) &&
            !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
            info.nNumberOfLinks == 1 && !info.nFileSizeHigh && info.nFileSizeLow &&
            info.nFileSizeLow <= maxPlugin, "Cannot verify installed ASI");
    std::string bytes(info.nFileSizeLow, '\0');
    DWORD read{};
    require(ReadFile(file.handle, bytes.data(), info.nFileSizeLow, &read, nullptr) &&
            read == bytes.size(), "Cannot read installed ASI");
    return bytes;
}

fs::path modulePath(HMODULE module) {
    wchar_t path[1024]{};
    const DWORD n = GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
    require(n && n < std::size(path), "Module path unavailable");
    return path;
}

struct Apartment {
    Apartment() { require(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED)), "WinRT init failed"); }
    ~Apartment() { RoUninitialize(); }
};

void run(HMODULE self) {
    const auto host = modulePath(nullptr).parent_path();
    const auto target = host / L"mods" / filename;
    if (!enabled(target)) return;
    DiagnosticLog log((host / L"MenuFPSUnlocker.update.log").c_str(), "update", 65536);
    try {
        // ViceHook may load a temporary copy. Only replace a matching canonical installation.
        const auto original = readPlugin(target);
        validatePlugin(original, version);
        const auto loaded = modulePath(self);
        if (_wcsicmp(loaded.c_str(), target.c_str()) != 0)
            require(readPlugin(loaded) == original, "Loaded copy does not match mods folder");
        const auto hash = sha256(original);
        Apartment apartment;
        const auto asset = latest(version);
        if (!asset) {
            log.line("%s: no newer stable release.", version);
            return;
        }
        const auto plugin = verify(*asset, download(*asset));
        install(target, hash, plugin);
        log.line("%s -> %s installed. Restart to activate. Backup: MenuFPSUnlocker.asi.bak",
                 version, asset->tag.c_str());
    } catch (const std::exception& e) {
        log.line("%s: update skipped. %s", version, e.what());
    } catch (...) {
        log.line("%s: update skipped. Cannot read release metadata.", version);
    }
}

DWORD WINAPI threadMain(void* arg) noexcept {
    const auto self = static_cast<HMODULE>(arg);
    try { run(self); } catch (...) { /* Startup and rendering must remain independent. */ }
    FreeLibraryAndExitThread(self, 0);
}
} // namespace

std::string sha256(std::string_view bytes) {
    std::array<BYTE, 32> digest{};
    require(bytes.size() <= MAXDWORD &&
            BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0,
                       reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())),
                       static_cast<ULONG>(bytes.size()), digest.data(), static_cast<ULONG>(digest.size())) >= 0,
            "SHA-256 unavailable");
    constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    for (const BYTE b : digest) {
        hex += digits[b >> 4];
        hex += digits[b & 15];
    }
    return hex;
}

std::string verify(const Asset& asset, std::string_view zip) {
    require(zip.size() == asset.size && zip.size() <= maxArchive && sha256(zip) == asset.digest,
            "Release ZIP size or SHA-256 mismatch");
    Archive archive(zip);
    const auto plugin = archive.read("MenuFPSUnlocker.asi", maxPlugin);
    auto sums = archive.read("SHA256SUMS.txt", 1024);
    while (!sums.empty() && (sums.back() == '\r' || sums.back() == '\n')) sums.pop_back();
    require(sums == sha256(plugin) + "  MenuFPSUnlocker.asi", "ASI SHA-256 mismatch");
    validatePlugin(plugin, asset.tag);
    return plugin;
}

bool enabled(const fs::path& target) {
    const auto flag = target.parent_path() / L"MenuFPSUnlocker.no-update";
    return GetFileAttributesW(flag.c_str()) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
}

void install(const fs::path& target, std::string_view originalHash, std::string_view plugin) {
    require(target.filename() == filename && enabled(target) && !plugin.empty() &&
            plugin.size() <= maxPlugin, "Updates disabled or invalid target");
    const fs::path backup = target.wstring() + L".bak";
    const fs::path staged = target.wstring() + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    const DWORD attrs = GetFileAttributesW(backup.c_str());
    require((attrs == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND) ||
            !(attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)), "Unsafe backup path");
    const auto handle = CreateFileW(staged.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
    require(handle != INVALID_HANDLE_VALUE, "Cannot create staging file in mods");
    try {
        {
            File file{handle};
            DWORD written{};
            require(WriteFile(file.handle, plugin.data(), static_cast<DWORD>(plugin.size()),
                              &written, nullptr) && written == plugin.size() && FlushFileBuffers(file.handle),
                    "Cannot write update");
        }
        require(readPlugin(staged) == plugin && sha256(readPlugin(target)) == originalHash &&
                enabled(target), "File changed or update disabled during download");
        if (!ReplaceFileW(target.c_str(), staged.c_str(), backup.c_str(), 0, nullptr, nullptr)) {
            const auto code = GetLastError();
            // A partial ReplaceFile failure can leave the original under its backup name.
            if (code == ERROR_UNABLE_TO_MOVE_REPLACEMENT_2) MoveFileW(backup.c_str(), target.c_str());
            throw std::runtime_error("Cannot replace ASI (Windows " + std::to_string(code) + ")");
        }
    } catch (...) {
        DeleteFileW(staged.c_str());
        throw;
    }
}

void start(HMODULE self) noexcept {
    HMODULE ref{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                            reinterpret_cast<LPCWSTR>(self), &ref)) return;
    HANDLE thread = CreateThread(nullptr, 0, threadMain, ref, 0, nullptr);
    if (thread) CloseHandle(thread);
    else FreeLibrary(ref);
}
} // namespace menu::updates

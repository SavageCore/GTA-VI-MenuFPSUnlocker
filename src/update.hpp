#pragma once
#include <Windows.h>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace menu::updates {
inline constexpr char version[] = "v" MENU_FPS_VERSION;
inline constexpr size_t maxArchive = 8 * 1024 * 1024;
inline constexpr size_t maxPlugin = 4 * 1024 * 1024;

struct Asset {
    std::string tag;
    std::string path;
    std::string digest;
    size_t size;
};

// A valid release at or below 'current' returns nullopt. Invalid data throws.
std::optional<Asset> parseRelease(std::string_view json, std::string_view current);
std::optional<Asset> latest(std::string_view current);
std::string download(const Asset& asset);
std::string sha256(std::string_view bytes);
std::string verify(const Asset& asset, std::string_view zip);
bool enabled(const std::filesystem::path& target);
void install(const std::filesystem::path& target, std::string_view originalHash,
             std::string_view plugin);
void start(HMODULE self) noexcept;
} // namespace menu::updates

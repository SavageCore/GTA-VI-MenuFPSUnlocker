#include "update.hpp"
#include <winhttp.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <array>
#include <charconv>
#include <memory>
#include <stdexcept>

namespace menu::updates {
namespace {
constexpr char repo[] = "/davidbelesp/GTA-VI-MenuFPSUnlocker";
using Version = std::array<unsigned, 3>;

Version parseVersion(std::string_view tag) {
    constexpr auto error = "Expected a stable vX.Y.Z release tag";
    if (!tag.starts_with('v')) throw std::runtime_error(error);
    tag.remove_prefix(1);
    Version numbers{};
    for (size_t i = 0; i < numbers.size(); ++i) {
        const auto end = tag.find('.');
        const auto part = tag.substr(0, end);
        if (part.empty() || (part.size() > 1 && part.front() == '0') ||
            (end == tag.npos) != (i == numbers.size() - 1)) throw std::runtime_error(error);
        const auto last = part.data() + part.size();
        const auto [ptr, ec] = std::from_chars(part.data(), last, numbers[i]);
        if (ec != std::errc{} || ptr != last) throw std::runtime_error(error);
        if (end != tag.npos) tag.remove_prefix(end + 1);
    }
    return numbers;
}

using Internet = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
void check(bool ok) {
    if (!ok) throw std::runtime_error("WinHTTP error " + std::to_string(GetLastError()));
}

std::string get(const wchar_t* host, const wchar_t* path, size_t limit, bool asset = false) {
    Internet session(WinHttpOpen(L"MenuFPSUnlocker", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                 nullptr, nullptr, 0), WinHttpCloseHandle);
    check(session && WinHttpSetTimeouts(session.get(), 4000, 5000, 5000, 10000));
    Internet connection(WinHttpConnect(session.get(), host, INTERNET_DEFAULT_HTTPS_PORT, 0),
                        WinHttpCloseHandle);
    check(!!connection);
    Internet request(WinHttpOpenRequest(connection.get(), L"GET", path, nullptr, nullptr,
                                        nullptr, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH),
                     WinHttpCloseHandle);
    DWORD disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    check(request && WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE,
                                      &disabled, sizeof(disabled)));
    check(WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0) != FALSE);
    check(WinHttpReceiveResponse(request.get(), nullptr) != FALSE);
    DWORD status{}, size = sizeof(status);
    check(WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                              nullptr, &status, &size, nullptr) != FALSE);
    // Only the canonical release URL may redirect, once, to GitHub's HTTPS asset service.
    if (asset && (status == 302 || status == 303 || status == 307)) {
        wchar_t location[8192]{};
        size = sizeof(location);
        check(WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, nullptr, location,
                                  &size, nullptr) != FALSE);
        std::wstring_view url(location);
        for (const auto* cdn : {L"release-assets.githubusercontent.com", L"objects.githubusercontent.com"}) {
            const std::wstring prefix = std::wstring(L"https://") + cdn + L"/";
            if (url.starts_with(prefix)) return get(cdn, location + prefix.size() - 1, limit);
        }
        throw std::runtime_error("Unexpected download redirect");
    }
    if (status != 200) throw std::runtime_error("GitHub HTTP " + std::to_string(status));

    std::string body;
    char buffer[16384];
    DWORD read{};
    do {
        check(WinHttpReadData(request.get(), buffer, sizeof(buffer), &read) != FALSE);
        if (read > limit - body.size()) throw std::runtime_error("GitHub response exceeds size limit");
        body.append(buffer, read);
    } while (read);
    return body;
}
} // namespace

std::optional<Asset> parseRelease(std::string_view json, std::string_view current) {
    using namespace winrt::Windows::Data::Json;
    auto release = JsonObject::Parse(winrt::to_hstring(json));
    if (release.GetNamedBoolean(L"draft") || release.GetNamedBoolean(L"prerelease"))
        throw std::runtime_error("Release is not stable");
    auto tag = winrt::to_string(release.GetNamedString(L"tag_name"));
    if (parseVersion(tag) <= parseVersion(current)) return std::nullopt;

    const auto name = "MenuFPSUnlocker-" + tag + "-win64.zip";
    const auto path = std::string(repo) + "/releases/download/" + tag + "/" + name;
    std::optional<Asset> result;
    for (const auto& entry : release.GetNamedArray(L"assets")) {
        const auto obj = entry.GetObject();
        if (winrt::to_string(obj.GetNamedString(L"name")) != name) continue;
        const double size = obj.GetNamedNumber(L"size");
        const auto hash = winrt::to_string(obj.GetNamedString(L"digest"));
        if (result || obj.GetNamedString(L"state") != L"uploaded" ||
            winrt::to_string(obj.GetNamedString(L"browser_download_url")) != "https://github.com" + path ||
            !(size > 0 && size <= maxArchive) || static_cast<size_t>(size) != size ||
            !hash.starts_with("sha256:") || hash.size() != 71 ||
            hash.find_first_not_of("0123456789abcdef", 7) != hash.npos)
            throw std::runtime_error("Invalid Windows release asset");
        result = Asset{tag, path, hash.substr(7), static_cast<size_t>(size)};
    }
    if (!result) throw std::runtime_error("Windows release ZIP missing");
    return result;
}

std::optional<Asset> latest(std::string_view current) {
    const auto path = winrt::to_hstring(std::string("/repos") + repo + "/releases/latest");
    return parseRelease(get(L"api.github.com", path.c_str(), 256 * 1024), current);
}

std::string download(const Asset& asset) {
    return get(L"github.com", winrt::to_hstring(asset.path).c_str(), asset.size, true);
}
} // namespace menu::updates

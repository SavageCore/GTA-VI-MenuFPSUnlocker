#pragma once
#include <Windows.h>
#include <cstdio>
#include <cstdarg>
#include <cwchar>
#include <share.h>

namespace menu {
// Only the worker writes. Each flushed line is visible to the summary tool.
// Keep one previous file, and never truncate the current log if rotation fails.
class DiagnosticLog {
    FILE* file_ = nullptr;
    wchar_t path_[1100]{}, previous_[1104]{};
    const char* mode_;
    const long long limit_;
    bool rotate_ = true;

    void open() noexcept {
        file_ = _wfsopen(path_, L"ab", _SH_DENYNO);
        if (file_) _fseeki64(file_, 0, SEEK_END);
    }

    void write(const char* text) noexcept {
        if (!file_) return;
        SYSTEMTIME now;
        GetLocalTime(&now);
        std::fprintf(file_, "[%04u-%02u-%02u %02u:%02u:%02u.%03u] %s\r\n",
                     now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
                     now.wSecond, now.wMilliseconds, text);
        std::fflush(file_);
    }

    void header() noexcept {
        char text[128];
        sprintf_s(text, "Starting MenuFPSUnlocker v" MENU_FPS_VERSION " mode=%s timer=continuous", mode_);
        write(text);
    }

    bool rotateIfFull() noexcept {
        if (!file_ || !rotate_ || _ftelli64(file_) < limit_) return false;
        std::fclose(file_);
        file_ = nullptr;
        if (!MoveFileExW(path_, previous_, MOVEFILE_REPLACE_EXISTING)) {
            // A reader may still hold the file. Retry on the next launch.
            rotate_ = false;
        }
        open();
        return rotate_;
    }

public:
    DiagnosticLog(const wchar_t* path, const char* mode, long long limit = 1024 * 1024) noexcept
        : mode_(mode), limit_(limit) {
        if (std::wcslen(path) >= _countof(path_)) return;
        wcscpy_s(path_, path);
        swprintf_s(previous_, L"%ls.1", path);
        open();
    }
    DiagnosticLog(const DiagnosticLog&) = delete;
    DiagnosticLog& operator=(const DiagnosticLog&) = delete;
    ~DiagnosticLog() { if (file_) std::fclose(file_); }

    void start() noexcept {
        rotateIfFull();
        header();
    }

    void line(const char* fmt, ...) noexcept {
        if (!file_) return;
        if (rotateIfFull()) header();
        char text[512];
        va_list args;
        va_start(args, fmt);
        const int length = vsnprintf_s(text, sizeof(text), _TRUNCATE, fmt, args);
        va_end(args);
        if (length >= 0) write(text);
    }
};
} // namespace menu

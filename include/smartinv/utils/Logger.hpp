#pragma once

#include <atomic>
#include <cstdarg>
#include <cstdio>

#if defined(SMARTINV_PRELOADER_ENABLED)
#include <android/log.h>
#endif

namespace smartinv::utils {

class Logger {
public:
    static constexpr const char* kTag = "SmartInventory";

    static void setDebugEnabled(bool enabled) noexcept {
        sDebugEnabled.store(enabled, std::memory_order_relaxed);
    }

    [[nodiscard]] static bool isDebugEnabled() noexcept {
        return sDebugEnabled.load(std::memory_order_relaxed);
    }

    static void info(const char* fmt, ...) noexcept {
        va_list args;
        va_start(args, fmt);
        logV(Level::Info, fmt, args);
        va_end(args);
    }

    static void warn(const char* fmt, ...) noexcept {
        va_list args;
        va_start(args, fmt);
        logV(Level::Warn, fmt, args);
        va_end(args);
    }

    static void error(const char* fmt, ...) noexcept {
        va_list args;
        va_start(args, fmt);
        logV(Level::Error, fmt, args);
        va_end(args);
    }

    static void debug(const char* fmt, ...) noexcept {
        if (!isDebugEnabled()) return;
        va_list args;
        va_start(args, fmt);
        logV(Level::Debug, fmt, args);
        va_end(args);
    }

private:
    enum class Level { Debug, Info, Warn, Error };

    static void logV(Level level, const char* fmt, va_list args) noexcept {
#if defined(SMARTINV_PRELOADER_ENABLED)
        int prio = ANDROID_LOG_INFO;
        switch (level) {
            case Level::Debug: prio = ANDROID_LOG_DEBUG; break;
            case Level::Info:  prio = ANDROID_LOG_INFO;  break;
            case Level::Warn:  prio = ANDROID_LOG_WARN;  break;
            case Level::Error: prio = ANDROID_LOG_ERROR; break;
        }
        __android_log_vprint(prio, kTag, fmt, args);
#else
        const char* prefix = "INFO";
        switch (level) {
            case Level::Debug: prefix = "DEBUG"; break;
            case Level::Info:  prefix = "INFO";  break;
            case Level::Warn:  prefix = "WARN";  break;
            case Level::Error: prefix = "ERROR"; break;
        }
        std::fprintf(stderr, "[%s][%s] ", kTag, prefix);
        std::vfprintf(stderr, fmt, args);
        std::fprintf(stderr, "\n");
#endif
    }

    static inline std::atomic<bool> sDebugEnabled{false};
};

} // namespace smartinv::utils

#include "logging/GLoggingService.h"
namespace TUS::Logging {
    namespace {
        /**
         * @brief Maps a LogLevel onto a scale where a bigger number is more severe.
         *
         * The numeric values of LogLevel are not ordered by severity (for example
         * _INFO_ = 3 is bigger than _CRITICAL_ = 2), so they must not be compared
         * directly. _NONE_ is above every real severity, so nothing passes it.
         */
        int severity(LogLevel level) {
            switch (level) {
                case LogLevel::_DEBUG_:    return 0;
                case LogLevel::_INFO_:     return 1;
                case LogLevel::_WARNING_:  return 2;
                case LogLevel::_ERROR_:    return 3;
                case LogLevel::_CRITICAL_: return 4;
                case LogLevel::_NONE_:     return 5;
            }
            return 5;
        }

        /**
         * @brief Tells whether a message of level @p messageLevel must be printed
         * when the logger is configured with @p configuredLevel.
         */
        bool isEnabled(LogLevel configuredLevel, LogLevel messageLevel) {
            return severity(messageLevel) >= severity(configuredLevel);
        }
    } // namespace

    GLoggingService::GLoggingService(LogLevel level) {
        std::scoped_lock<std::mutex> lock(initMutex);
        if (!isInitialized) {
            google::InitGoogleLogging("libtusclient");
            FLAGS_logtostderr = true; // Log to stderr by default
            isInitialized = true;
        }
        instanceCount++;
        GLoggingService::init(level);
    }

    GLoggingService::~GLoggingService() {
        std::scoped_lock<std::mutex> lock(initMutex);
        if (--instanceCount == 0 && isInitialized) {
            google::ShutdownGoogleLogging();
            isInitialized = false;
        }
    }

    void GLoggingService::log(const std::string &message, LogLevel level) {
        switch (level) {
            using enum LogLevel;
            case _DEBUG_:
                DLOG(INFO) << message; // Debug logs are only enabled in debug mode
                break;
            case _INFO_:
                LOG(INFO) << message;
                break;
            case _WARNING_:
                LOG(WARNING) << message;
                break;
            case _ERROR_:
                LOG(ERROR) << message;
                break;
            case _CRITICAL_:
                LOG(FATAL) << message; // FATAL will terminate the program

            default:
                break;
        }
    }

    void GLoggingService::setLevel(LogLevel level) {
        m_level = level;
    }

    void GLoggingService::init(LogLevel level) {
        GLoggingService::setLevel(level);
    }

    void GLoggingService::debug(const std::string &message) {
        if (isEnabled(m_level, LogLevel::_DEBUG_)) {
            log(message, LogLevel::_DEBUG_);
        }
    }

    void GLoggingService::info(const std::string &message) {
        if (isEnabled(m_level, LogLevel::_INFO_)) {
            log(message, LogLevel::_INFO_);
        }
    }

    void GLoggingService::warning(const std::string &message) {
        if (isEnabled(m_level, LogLevel::_WARNING_)) {
            log(message, LogLevel::_WARNING_);
        }
    }

    void GLoggingService::error(const std::string &message) {
        if (isEnabled(m_level, LogLevel::_ERROR_)) {
            log(message, LogLevel::_ERROR_);
        }
    }

    void GLoggingService::critical(const std::string &message) {
        if (isEnabled(m_level, LogLevel::_CRITICAL_)) {
            log(message, LogLevel::_CRITICAL_);
        }
    }
} // namespace TUS::Logging

/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */

#include <gtest/gtest.h>

#include <string>

#include "logging/GLoggingService.h"

using TUS::Logging::GLoggingService;
using TUS::Logging::LogLevel;

namespace {
    /// Which of the messages sent by logAtEachSeverity() reached stderr.
    struct Printed {
        bool debug;
        bool info;
        bool warning;
        bool error;
    };

    /**
     * Sends one message for each severity (except critical, which terminates
     * the program) to a logger configured with @p configured, and reports which
     * ones were printed.
     */
    Printed logAtEachSeverity(LogLevel configured) {
        GLoggingService logger(configured);

        testing::internal::CaptureStderr();
        logger.debug("message-debug");
        logger.info("message-info");
        logger.warning("message-warning");
        logger.error("message-error");
        const std::string output = testing::internal::GetCapturedStderr();

        const auto contains = [&output](const char *text) {
            return output.find(text) != std::string::npos;
        };
        return {contains("message-debug"), contains("message-info"),
                contains("message-warning"), contains("message-error")};
    }
} // namespace

// Note: debug messages are not checked for the _DEBUG_ level, because they are
// printed with DLOG, which is compiled out in release builds.

TEST(GLoggingServiceTest, InfoLevelPrintsInfoWarningAndError) {
    const Printed printed = logAtEachSeverity(LogLevel::_INFO_);
    EXPECT_FALSE(printed.debug);
    EXPECT_TRUE(printed.info);
    EXPECT_TRUE(printed.warning);
    EXPECT_TRUE(printed.error);
}

TEST(GLoggingServiceTest, WarningLevelPrintsWarningAndError) {
    const Printed printed = logAtEachSeverity(LogLevel::_WARNING_);
    EXPECT_FALSE(printed.debug);
    EXPECT_FALSE(printed.info);
    EXPECT_TRUE(printed.warning);
    EXPECT_TRUE(printed.error);
}

TEST(GLoggingServiceTest, ErrorLevelPrintsOnlyError) {
    const Printed printed = logAtEachSeverity(LogLevel::_ERROR_);
    EXPECT_FALSE(printed.debug);
    EXPECT_FALSE(printed.info);
    EXPECT_FALSE(printed.warning);
    EXPECT_TRUE(printed.error);
}

TEST(GLoggingServiceTest, DebugLevelPrintsEverythingAboveDebug) {
    const Printed printed = logAtEachSeverity(LogLevel::_DEBUG_);
    EXPECT_TRUE(printed.info);
    EXPECT_TRUE(printed.warning);
    EXPECT_TRUE(printed.error);
}

TEST(GLoggingServiceTest, NoneLevelPrintsNothing) {
    const Printed printed = logAtEachSeverity(LogLevel::_NONE_);
    EXPECT_FALSE(printed.debug);
    EXPECT_FALSE(printed.info);
    EXPECT_FALSE(printed.warning);
    EXPECT_FALSE(printed.error);
}

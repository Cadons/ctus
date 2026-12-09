/*
 * Copyright (c) 2024 Matteo Cadoni
 * This file is part of libtusclient, licensed under the MIT License.
 * See the LICENSE file in the project root for more information.
 */
#include <gtest/gtest.h>
#include <glog/logging.h>
#include <memory>

#include "http/Request.h"
#include "logging/GLoggingService.h"

using TUS::Logging::GLoggingService;
using TUS::Logging::LogLevel;

TEST(GLoggingServiceTest, CriticalDoesNotTerminateTheProcess) {
    GLoggingService logger(LogLevel::_DEBUG_);
    logger.critical("critical message from the test");
    // Before the fix this was LOG(FATAL), which aborts the whole application.
    SUCCEED();
}

TEST(GLoggingServiceTest, DoesNotReinitializeOrShutDownHostGlog) {
    // The host application owns glog: the library must neither call InitGoogleLogging()
    // again (that aborts the process) nor shut glog down when its loggers are destroyed.
    if (!google::IsGoogleLoggingInitialized()) {
        google::InitGoogleLogging("ctus-test-host");
    }
    {
        auto first = std::make_unique<GLoggingService>(LogLevel::_INFO_);
        auto second = std::make_unique<GLoggingService>(LogLevel::_INFO_);
        first->info("logging from the library");
    }
    EXPECT_TRUE(google::IsGoogleLoggingInitialized());
}

TEST(GLoggingServiceTest, DefaultRequestCallbacksDoNotPrint) {
    const TUS::Http::Request request("http://localhost:3000/files");
    testing::internal::CaptureStdout();
    testing::internal::CaptureStderr();
    request.getOnSuccessCallback()("HTTP/1.1 200 OK\r\nX-Secret: value\r\n", "response body");
    request.getOnErrorCallback()("HTTP/1.1 500 Internal Server Error\r\n", "error body");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
    EXPECT_EQ(testing::internal::GetCapturedStderr(), "");
}

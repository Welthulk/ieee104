/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file test_api.cpp
 * @brief Unit tests for the general C API functions (include/iec104/iec104.h).
 *
 * These tests use only the public C header, like a library user would.
 */
#include "iec104/iec104.h"

#include <cstring>
#include <gtest/gtest.h>
#include <string>

// Rule: the version string reported by the built library (CMakeLists.txt,
// project VERSION) matches the IEC104_VERSION_* macros in iec104.h.
TEST(Api, VersionStringMatchesMacros) {
    const char* v = iec104_version_string();
    ASSERT_NE(v, nullptr);
    const std::string expected = std::to_string(IEC104_VERSION_MAJOR) + "." +
                                 std::to_string(IEC104_VERSION_MINOR) + "." +
                                 std::to_string(IEC104_VERSION_PATCH);
    EXPECT_EQ(v, expected);
}

// Rule: iec104_status_string() never returns NULL, also for values that are
// not a declared status code (C callers can pass any int).
// Source: iec104.h (API contract).
TEST(Api, StatusStringNeverNull) {
    EXPECT_STREQ(iec104_status_string(IEC104_OK), "ok");
    EXPECT_STREQ(iec104_status_string(IEC104_ERR_MALFORMED), "malformed frame");
    EXPECT_STREQ(iec104_status_string(IEC104_ERR_WOULD_BLOCK), "would block");
    EXPECT_STREQ(iec104_status_string(IEC104_ERR_WRONG_STATE), "not allowed in this state");
    EXPECT_STREQ(iec104_status_string(static_cast<iec104_status>(-50)), "unknown status");
}

// Rule: add_point and update accept only what the station can send with its
// profile; a rejected update leaves the stored value unchanged.
TEST(Api, PointsMustBeEncodable) {
    iec104_server* s = nullptr;
    ASSERT_EQ(iec104_server_create(nullptr, nullptr, &s), IEC104_OK);
    iec104_object c{};
    c.type = 15;
    c.ioa = 10;
    c.value = 1;
    c.qualifier = 40; // sequence number 0..31
    EXPECT_EQ(iec104_server_add_point(s, 1, &c, 1), IEC104_ERR_OUT_OF_RANGE);
    c.qualifier = 3;
    ASSERT_EQ(iec104_server_add_point(s, 1, &c, 1), IEC104_OK);
    c.qualifier = 40;
    c.value = 99;
    EXPECT_EQ(iec104_server_update(s, 1, &c), IEC104_ERR_OUT_OF_RANGE);
    iec104_object big{};
    big.type = 1;
    big.ioa = 16777216; // more than the 3-octet IOA
    EXPECT_NE(iec104_server_add_point(s, 1, &big, 1), IEC104_OK);
    iec104_server_destroy(s);
}

// Rule: sizes given by the caller are checked before anything is allocated
// for them (review finding R2): a huge count is a status, not an abort.
TEST(Api, SendCountIsChecked) {
    iec104_server* s = nullptr;
    ASSERT_EQ(iec104_server_create(nullptr, nullptr, &s), IEC104_OK);
    iec104_object o{};
    o.type = 13;
    o.ioa = 1;
    EXPECT_EQ(iec104_server_send(s, 0, 1, IEC104_COT_SPONTANEOUS, &o, SIZE_MAX / 2U),
              IEC104_ERR_OUT_OF_RANGE);
    EXPECT_EQ(iec104_server_send(s, 0, 1, IEC104_COT_SPONTANEOUS, &o, IEC104_MAX_SEND_OBJECTS + 1U),
              IEC104_ERR_OUT_OF_RANGE);
    iec104_server_destroy(s);
}

// Rule: every function of the C API is noexcept for C++ callers: nothing
// thrown inside can reach the caller (it ends the process instead).
static_assert(noexcept(iec104_version_string()), "C API must be noexcept");
static_assert(noexcept(iec104_server_poll(nullptr, 0)), "C API must be noexcept");
static_assert(noexcept(iec104_client_connect_paths(nullptr, nullptr, 0, nullptr)),
              "C API must be noexcept");

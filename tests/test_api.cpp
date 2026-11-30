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

#include <array>
#include <cstring>
#include <gtest/gtest.h>
#include <string>
#include <vector>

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

// Rule: times are checked field by field; a time out of range gives 0 or
// OUT_OF_RANGE, never a plausible-looking number (review finding R9).
TEST(Api, TimeFieldsAreChecked) {
    iec104_time t{};
    t.year = 2026;
    t.month = 11;
    t.day = 30;
    t.hour = 12;
    EXPECT_EQ(iec104_time_check(&t), IEC104_OK);
    EXPECT_GT(iec104_time_to_unix_ms(&t), 0);
    iec104_time bad = t;
    bad.month = 13;
    bad.day = 40;
    bad.hour = 99;
    bad.second = 200;
    EXPECT_EQ(iec104_time_check(&bad), IEC104_ERR_OUT_OF_RANGE);
    EXPECT_EQ(iec104_time_to_unix_ms(&bad), 0); // the review saw 1802487663392 here
    for (const auto set :
         {+[](iec104_time& x) { x.month = 0; }, +[](iec104_time& x) { x.hour = 24; },
          +[](iec104_time& x) { x.minute = 60; }, +[](iec104_time& x) { x.millisecond = 1000; },
          +[](iec104_time& x) { x.year = 2100; }}) {
        iec104_time x = t;
        set(x);
        EXPECT_EQ(iec104_time_check(&x), IEC104_ERR_OUT_OF_RANGE);
    }
    EXPECT_EQ(iec104_time_check(nullptr), IEC104_ERR_INVALID_ARGUMENT);
}

// Rule: a short float value outside the float range is rejected instead of
// going out as infinity (review finding R9).
TEST(Api, FloatOutOfRangeRejected) {
    iec104_server* s = nullptr;
    ASSERT_EQ(iec104_server_create(nullptr, nullptr, &s), IEC104_OK);
    iec104_object f{};
    f.type = 13;
    f.ioa = 1;
    f.value = 1e300;
    EXPECT_EQ(iec104_server_add_point(s, 1, &f, 1), IEC104_ERR_OUT_OF_RANGE);
    f.value = 3.0e38;
    EXPECT_EQ(iec104_server_add_point(s, 1, &f, 1), IEC104_OK);
    iec104_server_destroy(s);
}

// Rule: iec104_server_send() queues all ASDUs of a call or none, so that a
// retry after WOULD_BLOCK cannot duplicate anything (review finding R7).
TEST(Api, SendIsAllOrNothing) {
    iec104_server* s = nullptr;
    ASSERT_EQ(iec104_server_create(nullptr, nullptr, &s), IEC104_OK);
    iec104_group_config g{};
    iec104_group_config_init(&g);
    g.buffer_size = 10;
    g.overflow = IEC104_OVERFLOW_REJECT;
    uint32_t group = 0;
    ASSERT_EQ(iec104_server_add_group(s, &g, &group), IEC104_OK);
    std::vector<iec104_object> many(1000); // about 34 ASDUs: more than the buffer holds
    for (std::size_t i = 0; i < many.size(); ++i) {
        many[i].type = 13;
        many[i].ioa = static_cast<uint32_t>(i + 1U);
    }
    EXPECT_EQ(iec104_server_send(s, 0, 1, IEC104_COT_SPONTANEOUS, many.data(), many.size()),
              IEC104_ERR_WOULD_BLOCK);
    iec104_group_stats st{};
    ASSERT_EQ(iec104_server_get_group_stats(s, group, &st), IEC104_OK);
    EXPECT_EQ(st.buffered, 0U); // nothing taken (before: the first 10 ASDUs)
    EXPECT_EQ(iec104_server_send(s, 0, 1, IEC104_COT_SPONTANEOUS, many.data(), 50), IEC104_OK);
    ASSERT_EQ(iec104_server_get_group_stats(s, group, &st), IEC104_OK);
    EXPECT_EQ(st.buffered, 2U); // 50 short floats: two ASDUs
    iec104_server_destroy(s);
}

// Rule (review C5): the calendar is checked; the year is known, so leap years are.
TEST(Api, TimeCalendarIsChecked) {
    iec104_time t{};
    t.year = 2026;
    t.month = 2;
    t.day = 28;
    EXPECT_EQ(iec104_time_check(&t), IEC104_OK);
    t.day = 29;
    EXPECT_EQ(iec104_time_check(&t), IEC104_ERR_OUT_OF_RANGE);
    t.year = 2028;
    EXPECT_EQ(iec104_time_check(&t), IEC104_OK);
    t.year = 2026;
    t.month = 4;
    t.day = 31;
    EXPECT_EQ(iec104_time_check(&t), IEC104_ERR_OUT_OF_RANGE);
}

// Rule (review C2): a received time with fields out of range reaches the
// application marked invalid. The frame is the one of the review: C_SC_TA_1
// (58) with month 15, day 0, hour 31, minute 63, second 65.
TEST(Api, ReceivedBadTimeIsMarkedInvalid) {
    const std::vector<uint8_t> asdu{0x3a, 0x01, 0x06, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00,
                                    0x01, 0xff, 0xff, 0x3f, 0x1f, 0x00, 0x0f, 0x7f};
    iec104_asdu_info info{};
    std::array<iec104_object, 4> objects{};
    size_t n = 0;
    ASSERT_EQ(iec104_decode_asdu(nullptr, asdu.data(), asdu.size(), &info, objects.data(),
                                 objects.size(), &n),
              IEC104_OK);
    ASSERT_EQ(n, 1U);
    EXPECT_EQ(objects[0].time.month, 15U);  // passed on as received ...
    EXPECT_EQ(objects[0].time.invalid, 1U); // ... but marked invalid
}

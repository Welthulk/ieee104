/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file test_type_table.cpp
 * @brief Consistency of the type table (src/codec/type_table.hpp).
 *
 * The table content itself is checked against a foreign implementation in
 * test_asdu_reference.cpp. These tests check the scope of version 1
 * and the internal consistency of the table.
 */
#include "codec/type_ids.hpp"
#include "codec/type_table.hpp"

#include <gtest/gtest.h>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iec104::codec;

// Rule: every IEC 104 type of the scope of version 1 and every CP24 type is in the table.
// Source: scope in type_table.hpp.
TEST(TypeTable, ScopeOfVersion1) {
    std::set<int> required{1, 3, 5, 7, 9, 11, 13, 15, 20, 21, 45, 46, 47, 48, 49, 50, 51, 70};
    for (int id = 30; id <= 40; ++id) {
        required.insert(id);
    }
    for (int id = 58; id <= 64; ++id) {
        required.insert(id);
    }
    for (int id = 100; id <= 107; ++id) {
        required.insert(id);
    }
    for (int id = 110; id <= 113; ++id) {
        required.insert(id);
    }
    const std::set<int> cp24{2, 4, 6, 8, 10, 12, 14, 16, 17, 18, 19};

    for (const int id : required) {
        const TypeInfo* t = find_type(static_cast<std::uint8_t>(id));
        ASSERT_NE(t, nullptr) << "type " << id;
        EXPECT_NE(t->time_tag, TimeTag::Cp24) << "type " << id;
    }
    for (const int id : cp24) {
        const TypeInfo* t = find_type(static_cast<std::uint8_t>(id));
        ASSERT_NE(t, nullptr) << "type " << id;
        EXPECT_EQ(t->time_tag, TimeTag::Cp24) << "type " << id;
    }
    std::size_t count = 0;
    (void)all_types(count);
    EXPECT_EQ(count, required.size() + cp24.size());
}

// Rule: entries sorted and unique; element count within bounds; a time tag,
// if any, is the last element; the name prefix matches the direction.
// Source: structure of type_table.hpp.
TEST(TypeTable, Consistency) {
    std::size_t count = 0;
    const TypeInfo* types = all_types(count);
    for (std::size_t i = 0; i < count; ++i) {
        const TypeInfo& t = types[i];
        SCOPED_TRACE(t.name);
        if (i > 0U) {
            EXPECT_LT(types[i - 1].id, t.id);
        }
        EXPECT_LE(t.element_count, kMaxElements);
        EXPECT_EQ(find_type(t.id), &t);
        if (t.time_tag == TimeTag::Cp56) {
            ASSERT_GE(t.element_count, 1U);
            EXPECT_EQ(t.elements[t.element_count - 1U], ElementKind::Cp56);
        }
        if (t.time_tag == TimeTag::Cp24) {
            ASSERT_GE(t.element_count, 1U);
            EXPECT_EQ(t.elements[t.element_count - 1U], ElementKind::Cp24);
        }
        // M_ = monitor direction, C_ and P_ = control direction.
        EXPECT_EQ(t.direction, t.name[0] == 'M' ? Direction::Monitor : Direction::Control);
    }
}

// Rule: object lengths for some types, derived from the element lengths.
// Source: docs/02_Technik_und_Quellen.md element lengths; e.g. M_ME_TF_1 = R32 4 + QDS 1 + CP56 7.
TEST(TypeTable, ObjectLength) {
    EXPECT_EQ(object_length(*find_type(1)), 1U);
    EXPECT_EQ(object_length(*find_type(36)), 12U);
    EXPECT_EQ(object_length(*find_type(39)), 11U);
    EXPECT_EQ(object_length(*find_type(102)), 0U);
    EXPECT_EQ(object_length(*find_type(107)), 9U);
}

// Rule: 136..255 is the private range; unassigned ids are not in the table.
// Source: docs/02_Technik_und_Quellen.md ("Typkennungen").
TEST(TypeTable, PrivateAndUnknown) {
    EXPECT_FALSE(is_private_type(135));
    EXPECT_TRUE(is_private_type(136));
    EXPECT_TRUE(is_private_type(255));
    EXPECT_EQ(find_type(0), nullptr);
    EXPECT_EQ(find_type(22), nullptr);
    EXPECT_EQ(find_type(120), nullptr); // file transfer: out of scope
    EXPECT_EQ(find_type(136), nullptr);
}

// Rule: the cause matrix (clause 9.5) is not filled in yet; every combination
// is allowed until it is (TODO(norm): 9.5).
// Source: type_table.hpp (N3 in docs/05_Normfragen_und_Festlegungen.md).
TEST(TypeTable, CauseMatrixIsOpen) {
    EXPECT_TRUE(is_cause_allowed(1, 3));
    EXPECT_TRUE(is_cause_allowed(100, 6));
}

// Rule: the type names used above the codec (codec/type_ids.hpp) are the
// table entries of the same name; no layer keeps its own numbers.
// Source: docs/02_Technik_und_Quellen.md ("Typkennungen"); names as in the table.
TEST(TypeIds, NamesMatchTheTable) {
    const std::pair<std::uint8_t, const char*> names[] = {
        {kSinglePoint, "M_SP_NA_1"},
        {kDoublePoint, "M_DP_NA_1"},
        {kStepPosition, "M_ST_NA_1"},
        {kBitstring, "M_BO_NA_1"},
        {kNormalized, "M_ME_NA_1"},
        {kScaled, "M_ME_NB_1"},
        {kShortFloat, "M_ME_NC_1"},
        {kIntegratedTotals, "M_IT_NA_1"},
        {kNormalizedNoQuality, "M_ME_ND_1"},
        {kSinglePointTime, "M_SP_TB_1"},
        {kIntegratedTotalsTime, "M_IT_TB_1"},
        {kSingleCommand, "C_SC_NA_1"},
        {kDoubleCommand, "C_DC_NA_1"},
        {kStepCommand, "C_RC_NA_1"},
        {kSetNormalized, "C_SE_NA_1"},
        {kSetScaled, "C_SE_NB_1"},
        {kSetShortFloat, "C_SE_NC_1"},
        {kBitstringCommand, "C_BO_NA_1"},
        {kSingleCommandTime, "C_SC_TA_1"},
        {kBitstringCommandTime, "C_BO_TA_1"},
        {kEndOfInit, "M_EI_NA_1"},
        {kInterrogation, "C_IC_NA_1"},
        {kCounterInterrogation, "C_CI_NA_1"},
        {kRead, "C_RD_NA_1"},
        {kClockSync, "C_CS_NA_1"},
        {kTest, "C_TS_NA_1"},
        {kResetProcess, "C_RP_NA_1"},
        {kTestWithTime, "C_TS_TA_1"},
    };
    for (const auto& [id, name] : names) {
        const TypeInfo* info = find_type(id);
        ASSERT_NE(info, nullptr) << int{id};
        EXPECT_STREQ(info->name, name);
    }
}

// Rule: a time-tagged type maps onto the type without time tag of the same
// kind: same name up to the time letter (M_ME_TE_1 -> M_ME_NB_1), CP56 removed,
// same elements otherwise (except C_TS_TA_1: TSC instead of FBP). Checked for every table entry the
// helper maps. Source: docs/02_Technik_und_Quellen.md ("Typkennungen").
TEST(TypeIds, WithoutTimeTagFollowsTheTable) {
    int mapped = 0;
    std::size_t count = 0;
    const TypeInfo* types = all_types(count);
    for (const TypeInfo& t : std::vector<TypeInfo>(types, types + count)) {
        const std::uint8_t base = without_time_tag(t.id);
        if (base == t.id) {
            continue;
        }
        ++mapped;
        const TypeInfo* b = find_type(base);
        ASSERT_NE(b, nullptr) << t.name;
        EXPECT_EQ(t.time_tag, TimeTag::Cp56) << t.name;
        EXPECT_EQ(b->time_tag, TimeTag::None) << t.name;
        EXPECT_EQ(std::string(t.name).substr(0, 5), std::string(b->name).substr(0, 5)) << t.name;
        EXPECT_EQ(t.element_count, b->element_count + 1U) << t.name;
        if (t.id == kTestWithTime) {
            continue; // C_TS_TA_1 carries a test counter (TSC) instead of the pattern (FBP)
        }
        for (std::size_t i = 0; i < b->element_count; ++i) {
            EXPECT_EQ(t.elements[i], b->elements[i]) << t.name << " element " << i;
        }
    }
    EXPECT_EQ(mapped, 8 + 7 + 1); // 30..37, 58..64, 107
}

// Rule: commands are 45..51 and 58..64; only 51 and 64 lack the S/E bit.
// Source: docs/02_Technik_und_Quellen.md ("Typkennungen", "Befehle").
TEST(TypeIds, CommandRanges) {
    int commands = 0;
    std::size_t count = 0;
    const TypeInfo* types = all_types(count);
    for (const TypeInfo& t : std::vector<TypeInfo>(types, types + count)) {
        if (is_command_type(t.id)) {
            ++commands;
            EXPECT_EQ(t.direction, Direction::Control) << t.name;
            EXPECT_EQ(t.name[0], 'C') << t.name;
        }
    }
    EXPECT_EQ(commands, 14);
    EXPECT_TRUE(is_bitstring_command(51));
    EXPECT_TRUE(is_bitstring_command(64));
    EXPECT_FALSE(is_bitstring_command(45));
    EXPECT_FALSE(is_bitstring_command(7)); // M_BO_NA_1 is no command
}

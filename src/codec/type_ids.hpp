/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file type_ids.hpp
 * @brief Type identifications and causes of transmission by name, in one place.
 *
 * The codec itself needs no type numbers (type_table.cpp drives it). The
 * layers above do: the station answers interrogations, the command table
 * checks S/E, the API maps types to value kinds. They use the names here
 * instead of literal numbers, and the helpers below instead of their own
 * ranges. tests/test_type_table.cpp checks every name against the table.
 *
 * Sources: docs/02_Technik_und_Quellen.md, "Typkennungen" and
 * "Übertragungsursachen".
 *
 * Layer: codec (constants, no I/O).
 */
#pragma once

#include <cstdint>

namespace iec104::codec {

// --- Monitor direction, without time tag ---
inline constexpr std::uint8_t kSinglePoint = 1;          ///< M_SP_NA_1
inline constexpr std::uint8_t kDoublePoint = 3;          ///< M_DP_NA_1
inline constexpr std::uint8_t kStepPosition = 5;         ///< M_ST_NA_1
inline constexpr std::uint8_t kBitstring = 7;            ///< M_BO_NA_1
inline constexpr std::uint8_t kNormalized = 9;           ///< M_ME_NA_1
inline constexpr std::uint8_t kScaled = 11;              ///< M_ME_NB_1
inline constexpr std::uint8_t kShortFloat = 13;          ///< M_ME_NC_1
inline constexpr std::uint8_t kIntegratedTotals = 15;    ///< M_IT_NA_1
inline constexpr std::uint8_t kNormalizedNoQuality = 21; ///< M_ME_ND_1

// --- Monitor direction, with CP56Time2a (30..37 in the order of 1, 3, .., 15) ---
inline constexpr std::uint8_t kSinglePointTime = 30;      ///< M_SP_TB_1
inline constexpr std::uint8_t kIntegratedTotalsTime = 37; ///< M_IT_TB_1

// --- Control direction: commands (45..51) and the same with CP56Time2a (58..64) ---
inline constexpr std::uint8_t kSingleCommand = 45;        ///< C_SC_NA_1
inline constexpr std::uint8_t kDoubleCommand = 46;        ///< C_DC_NA_1
inline constexpr std::uint8_t kStepCommand = 47;          ///< C_RC_NA_1
inline constexpr std::uint8_t kSetNormalized = 48;        ///< C_SE_NA_1
inline constexpr std::uint8_t kSetScaled = 49;            ///< C_SE_NB_1
inline constexpr std::uint8_t kSetShortFloat = 50;        ///< C_SE_NC_1
inline constexpr std::uint8_t kBitstringCommand = 51;     ///< C_BO_NA_1
inline constexpr std::uint8_t kSingleCommandTime = 58;    ///< C_SC_TA_1
inline constexpr std::uint8_t kBitstringCommandTime = 64; ///< C_BO_TA_1

// --- System information and system commands ---
inline constexpr std::uint8_t kEndOfInit = 70;             ///< M_EI_NA_1
inline constexpr std::uint8_t kInterrogation = 100;        ///< C_IC_NA_1
inline constexpr std::uint8_t kCounterInterrogation = 101; ///< C_CI_NA_1
inline constexpr std::uint8_t kRead = 102;                 ///< C_RD_NA_1
inline constexpr std::uint8_t kClockSync = 103;            ///< C_CS_NA_1
inline constexpr std::uint8_t kTest = 104;                 ///< C_TS_NA_1
inline constexpr std::uint8_t kResetProcess = 105;         ///< C_RP_NA_1
inline constexpr std::uint8_t kTestWithTime = 107;         ///< C_TS_TA_1

// --- Causes of transmission (cause field, 6 bits) ---
inline constexpr std::uint8_t kCotPeriodic = 1;
inline constexpr std::uint8_t kCotBackground = 2;
inline constexpr std::uint8_t kCotSpontaneous = 3;
inline constexpr std::uint8_t kCotInitialized = 4;
inline constexpr std::uint8_t kCotRequest = 5;
inline constexpr std::uint8_t kCotActivation = 6;
inline constexpr std::uint8_t kCotActivationCon = 7;
inline constexpr std::uint8_t kCotDeactivation = 8;
inline constexpr std::uint8_t kCotDeactivationCon = 9;
inline constexpr std::uint8_t kCotActivationTerm = 10;
inline constexpr std::uint8_t kCotStation = 20;     ///< 21..36 = interrogated by group 1..16
inline constexpr std::uint8_t kCotCounters = 37;    ///< 38..41 = counter group 1..4
inline constexpr std::uint8_t kCotUnknownType = 44; ///< 44..47: negative mirrors
inline constexpr std::uint8_t kCotUnknownCause = 45;
inline constexpr std::uint8_t kCotUnknownStation = 46;
inline constexpr std::uint8_t kCotUnknownIoa = 47;

/** @brief Commands 45..51 and 58..64 (not the system commands 100..107). */
constexpr bool is_command_type(std::uint8_t type) noexcept {
    return (type >= kSingleCommand && type <= kBitstringCommand) ||
           (type >= kSingleCommandTime && type <= kBitstringCommandTime);
}

/**
 * @brief The same type without its CP56Time2a time tag.
 *
 * 30..37 -> 1, 3, .., 15; 58..64 -> 45..51; 107 -> 104; every other type is
 * returned unchanged. Lets a switch name each kind once instead of twice.
 * Example: 35 (M_ME_TE_1) -> 11 (M_ME_NB_1).
 */
constexpr std::uint8_t without_time_tag(std::uint8_t type) noexcept {
    if (type >= kSinglePointTime && type <= kIntegratedTotalsTime) {
        return static_cast<std::uint8_t>(((type - kSinglePointTime) * 2U) + kSinglePoint);
    }
    if (type >= kSingleCommandTime && type <= kBitstringCommandTime) {
        return static_cast<std::uint8_t>(type - kSingleCommandTime + kSingleCommand);
    }
    if (type == kTestWithTime) {
        return kTest;
    }
    return type;
}

/** @brief Bitstring command (51, 64): no S/E bit, cannot be selected. */
constexpr bool is_bitstring_command(std::uint8_t type) noexcept {
    return without_time_tag(type) == kBitstringCommand && is_command_type(type);
}

} // namespace iec104::codec

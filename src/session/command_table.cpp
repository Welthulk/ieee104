/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file command_table.cpp
 * @brief Implementation of the command table.
 *
 * Layer: session (no I/O).
 */
#include "session/command_table.hpp"

namespace iec104::session {
using namespace codec; // type and cause names (codec/type_ids.hpp)

bool is_select(std::uint8_t type, const codec::InformationObject& object) noexcept {
    switch (without_time_tag(type)) {
    case kSingleCommand:
        return object.sco.select;
    case kDoubleCommand:
        return object.dco.select;
    case kStepCommand:
        return object.rco.select;
    case kSetNormalized:
    case kSetScaled:
    case kSetShortFloat:
        return object.qos.select;
    default:
        return false;
    }
}

iec104_status CommandTable::set(std::uint16_t common_address, std::uint32_t ioa,
                                const CommandPoint& point) {
    if (!is_command_type(point.type)) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    // Bitstring commands (51, 64) carry no S/E bit and cannot be selected.
    if (is_bitstring_command(point.type) && point.model == CommandModel::SelectExecute) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    points_[{common_address, ioa}] = point;
    return IEC104_OK;
}

bool CommandTable::has_station(std::uint16_t common_address) const {
    const auto it = points_.lower_bound({common_address, 0U});
    return it != points_.end() && it->first.first == common_address;
}

std::vector<std::uint16_t> CommandTable::stations() const {
    std::vector<std::uint16_t> result;
    for (const auto& entry : points_) {
        if (result.empty() || result.back() != entry.first.first) {
            result.push_back(entry.first.first);
        }
    }
    return result;
}

const CommandPoint* CommandTable::find(std::uint16_t common_address, std::uint32_t ioa) const {
    const auto it = points_.find({common_address, ioa});
    return it != points_.end() ? &it->second : nullptr;
}

} // namespace iec104::session

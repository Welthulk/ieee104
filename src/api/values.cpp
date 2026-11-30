/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file values.cpp
 * @brief Implementation of the value conversions (see values.hpp) and the time functions of
 *        the C API.
 *
 * Layer: API.
 */
#include "api/values.hpp"

#include "codec/type_ids.hpp"
#include "codec/type_table.hpp"

#include <array>
#include <cmath>
#include <limits>

namespace iec104::api {
namespace {

/** @brief Groups of types that share one mapping (table at iec104_object). */
enum class Kind : std::uint8_t {
    None,
    SinglePoint,          // 1, 30
    DoublePoint,          // 3, 31
    StepPosition,         // 5, 32
    Bitstring,            // 7, 33
    Normalized,           // 9, 34
    Scaled,               // 11, 35
    ShortFloat,           // 13, 36
    Totals,               // 15, 37
    NormalizedNoQds,      // 21
    SingleCommand,        // 45, 58
    DoubleCommand,        // 46, 59
    StepCommand,          // 47, 60
    SetNormalized,        // 48, 61
    SetScaled,            // 49, 62
    SetFloat,             // 50, 63
    BitCommand,           // 51, 64
    EndOfInit,            // 70
    Interrogation,        // 100
    CounterInterrogation, // 101
    Read,                 // 102
    ClockSync,            // 103
    ResetProcess,         // 105
    TestWithTime,         // 107
};

// A finite double beyond the float range would go out as infinity; infinity
// and NaN given as such are passed on unchanged.
bool fits_float(double v) noexcept {
    return !std::isfinite(v) ||
           std::fabs(v) <= static_cast<double>(std::numeric_limits<float>::max());
}

Kind kind_of(std::uint8_t type) noexcept {
    using namespace codec; // type names (codec/type_ids.hpp)
    if (type == kTestWithTime) {
        return Kind::TestWithTime; // C_TS_NA_1 (104) itself is not offered
    }
    // One case per kind: the time-tagged types 30..37 and 58..64 map onto
    // their types without time tag.
    switch (without_time_tag(type)) {
    case kSinglePoint:
        return Kind::SinglePoint;
    case kDoublePoint:
        return Kind::DoublePoint;
    case kStepPosition:
        return Kind::StepPosition;
    case kBitstring:
        return Kind::Bitstring;
    case kNormalized:
        return Kind::Normalized;
    case kScaled:
        return Kind::Scaled;
    case kShortFloat:
        return Kind::ShortFloat;
    case kIntegratedTotals:
        return Kind::Totals;
    case kNormalizedNoQuality:
        return Kind::NormalizedNoQds;
    case kSingleCommand:
        return Kind::SingleCommand;
    case kDoubleCommand:
        return Kind::DoubleCommand;
    case kStepCommand:
        return Kind::StepCommand;
    case kSetNormalized:
        return Kind::SetNormalized;
    case kSetScaled:
        return Kind::SetScaled;
    case kSetShortFloat:
        return Kind::SetFloat;
    case kBitstringCommand:
        return Kind::BitCommand;
    case kEndOfInit:
        return Kind::EndOfInit;
    case kInterrogation:
        return Kind::Interrogation;
    case kCounterInterrogation:
        return Kind::CounterInterrogation;
    case kRead:
        return Kind::Read;
    case kClockSync:
        return Kind::ClockSync;
    case kResetProcess:
        return Kind::ResetProcess;
    default:
        return Kind::None;
    }
}

/** @brief True for the kinds of the monitor direction (including end of initialization). */
bool is_monitor(Kind kind) noexcept {
    return kind <= Kind::NormalizedNoQds || kind == Kind::EndOfInit;
}

/** @brief Types whose objects end with a CP56Time2a time tag (from the type table). */
bool has_time_tag(std::uint8_t type) noexcept {
    const codec::TypeInfo* info = codec::find_type(type);
    return info != nullptr && info->time_tag == codec::TimeTag::Cp56;
}

/** @brief A double that must be a whole number in [lo, hi]. */
bool to_int(double v, double lo, double hi, long& out) noexcept {
    if (!std::isfinite(v) || v != std::floor(v) || v < lo || v > hi) {
        return false;
    }
    out = static_cast<long>(v);
    return true;
}

/**
 * @brief Fraction -> NVA raw value (value * 32768, docs/02_Technik_und_Quellen.md,
 *        "Informationselemente").
 *
 * The largest representable fraction is 1 - 2^-15; rounding to the nearest
 * raw value keeps decimal fractions like 0.1 as close as possible.
 */
bool to_nva(double v, std::int16_t& out) noexcept {
    if (!std::isfinite(v)) {
        return false;
    }
    const double raw = std::round(v * 32768.0);
    if (raw < -32768.0 || raw > 32767.0) {
        return false;
    }
    out = static_cast<std::int16_t>(raw);
    return true;
}

double from_nva(std::int16_t raw) noexcept {
    return static_cast<double>(raw) / 32768.0;
}

/** @brief Monitor-direction kinds (and end of initialization), see to_codec(). */
iec104_status monitor_to_codec(Kind kind, const iec104_object& in,
                               codec::InformationObject& o) noexcept {
    long n = 0;
    const iec104_status range = IEC104_ERR_OUT_OF_RANGE;
    switch (kind) {
    case Kind::None:
        return IEC104_ERR_INVALID_ARGUMENT;
    case Kind::SinglePoint:
        if (!to_int(in.value, 0, 1, n)) {
            return range;
        }
        o.siq = codec::Siq{n == 1, in.quality};
        break;
    case Kind::DoublePoint:
        if (!to_int(in.value, 0, 3, n)) {
            return range;
        }
        o.diq = codec::Diq{static_cast<codec::DoublePoint>(n), in.quality};
        break;
    case Kind::StepPosition:
        if (!to_int(in.value, -64, 63, n)) {
            return range;
        }
        o.vti = codec::Vti{static_cast<std::int8_t>(n), (in.flags & IEC104_FLAG_TRANSIENT) != 0U};
        o.qds = in.quality;
        break;
    case Kind::Bitstring:
        o.bsi = in.bits;
        o.qds = in.quality;
        break;
    case Kind::Normalized:
        if (!to_nva(in.value, o.nva)) {
            return range;
        }
        o.qds = in.quality;
        break;
    case Kind::NormalizedNoQds:
        if (!to_nva(in.value, o.nva)) {
            return range;
        }
        break;
    case Kind::Scaled:
        if (!to_int(in.value, -32768, 32767, n)) {
            return range;
        }
        o.sva = static_cast<std::int16_t>(n);
        o.qds = in.quality;
        break;
    case Kind::ShortFloat:
        if (!fits_float(in.value)) {
            return range;
        }
        o.r32 = static_cast<float>(in.value);
        o.qds = in.quality;
        break;
    case Kind::Totals:
        if (!to_int(in.value, -2147483648.0, 2147483647.0, n)) {
            return range;
        }
        o.bcr.counter = static_cast<std::int32_t>(n);
        o.bcr.sequence = in.qualifier;
        o.bcr.carry = (in.flags & IEC104_FLAG_CARRY) != 0U;
        o.bcr.adjusted = (in.flags & IEC104_FLAG_ADJUSTED) != 0U;
        o.bcr.invalid = (in.quality & IEC104_QUALITY_INVALID) != 0U;
        break;
    case Kind::EndOfInit:
        o.coi = codec::Coi{in.qualifier, (in.flags & IEC104_FLAG_PARAMETERS_CHANGED) != 0U};
        break;
    default:
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    return IEC104_OK;
}

/** @brief Control-direction kinds (commands and system commands), see to_codec(). */
iec104_status control_to_codec(Kind kind, const iec104_object& in,
                               codec::InformationObject& o) noexcept {
    long n = 0;
    const iec104_status range = IEC104_ERR_OUT_OF_RANGE;
    switch (kind) {
    case Kind::SingleCommand:
        if (!to_int(in.value, 0, 1, n)) {
            return range;
        }
        o.sco = codec::Sco{n == 1, false, in.qualifier, in.select != 0U};
        break;
    case Kind::DoubleCommand:
        if (!to_int(in.value, 0, 3, n)) {
            return range;
        }
        o.dco = codec::Dco{static_cast<std::uint8_t>(n), in.qualifier, in.select != 0U};
        break;
    case Kind::StepCommand:
        if (!to_int(in.value, 0, 3, n)) {
            return range;
        }
        o.rco = codec::Rco{static_cast<std::uint8_t>(n), in.qualifier, in.select != 0U};
        break;
    case Kind::SetNormalized:
        if (!to_nva(in.value, o.nva)) {
            return range;
        }
        o.qos = codec::Qos{in.qualifier, in.select != 0U};
        break;
    case Kind::SetScaled:
        if (!to_int(in.value, -32768, 32767, n)) {
            return range;
        }
        o.sva = static_cast<std::int16_t>(n);
        o.qos = codec::Qos{in.qualifier, in.select != 0U};
        break;
    case Kind::SetFloat:
        if (!fits_float(in.value)) {
            return range;
        }
        o.r32 = static_cast<float>(in.value);
        o.qos = codec::Qos{in.qualifier, in.select != 0U};
        break;
    case Kind::BitCommand:
        o.bsi = in.bits;
        break;
    case Kind::Interrogation:
        o.qoi = in.qualifier;
        break;
    case Kind::CounterInterrogation:
        if (in.bits > 3U) {
            return range;
        }
        o.qcc = codec::Qcc{in.qualifier, static_cast<std::uint8_t>(in.bits)};
        break;
    case Kind::Read:
        break;
    case Kind::ClockSync:
        if (to_cp56(in.time, o.cp56) != IEC104_OK) {
            return range;
        }
        break;
    case Kind::ResetProcess:
        o.qrp = in.qualifier;
        break;
    case Kind::TestWithTime:
        if (!to_int(in.value, 0, 65535, n)) {
            return range;
        }
        o.tsc = static_cast<std::uint16_t>(n);
        break;
    default:
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    return IEC104_OK;
}

} // namespace

bool value_type_supported(std::uint8_t type) noexcept {
    return kind_of(type) != Kind::None;
}

iec104_status to_cp56(const iec104_time& in, codec::Cp56Time2a& out) noexcept {
    if (in.year < 2000U || in.year > 2099U || in.second > 59U || in.millisecond > 999U) {
        return IEC104_ERR_OUT_OF_RANGE;
    }
    // The calendar: the year is known (2000..2099), so 31 February is not.
    static constexpr std::array<std::uint8_t, 12> kDays{31, 28, 31, 30, 31, 30,
                                                        31, 31, 30, 31, 30, 31};
    if (in.month >= 1U && in.month <= 12U) {
        const bool leap = in.year % 4U == 0U; // 2000 is a leap year, 2100 is out of range
        const unsigned last = kDays.at(in.month - 1U) + (in.month == 2U && leap ? 1U : 0U);
        if (in.day > last) {
            return IEC104_ERR_OUT_OF_RANGE;
        }
    }
    codec::Cp56Time2a t{};
    t.milliseconds = static_cast<std::uint16_t>((in.second * 1000U) + in.millisecond);
    t.minute = in.minute;
    t.hour = in.hour;
    t.day_of_month = in.day;
    t.day_of_week = in.day_of_week;
    t.month = in.month;
    t.year = static_cast<std::uint8_t>(in.year - 2000U);
    t.invalid = in.invalid != 0U;
    t.summer_time = in.summer_time != 0U;
    if (codec::validate(t) != IEC104_OK) {
        return IEC104_ERR_OUT_OF_RANGE;
    }
    out = t;
    return IEC104_OK;
}

iec104_time from_cp56(const codec::Cp56Time2a& in) noexcept {
    iec104_time t{};
    t.year = static_cast<std::uint16_t>(2000U + in.year);
    t.month = in.month;
    t.day = in.day_of_month;
    t.hour = in.hour;
    t.minute = in.minute;
    t.second = static_cast<std::uint8_t>(in.milliseconds / 1000U);
    t.millisecond = static_cast<std::uint16_t>(in.milliseconds % 1000U);
    t.day_of_week = in.day_of_week;
    t.summer_time = in.summer_time ? 1U : 0U;
    // A received time with a field out of range (e.g. month 15) is passed on
    // as it came, but marked invalid, so that an application that only looks
    // at the IV flag does not use it.
    codec::Cp56Time2a check{};
    t.invalid = in.invalid || to_cp56(t, check) != IEC104_OK ? 1U : 0U;
    return t;
}

iec104_status to_codec(const iec104_object& in, codec::InformationObject& out) noexcept {
    const Kind kind = kind_of(in.type);
    if (kind == Kind::None) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    codec::InformationObject o{};
    o.ioa = in.ioa;
    const iec104_status st =
        is_monitor(kind) ? monitor_to_codec(kind, in, o) : control_to_codec(kind, in, o);
    if (st != IEC104_OK) {
        return st;
    }
    if (has_time_tag(in.type) && to_cp56(in.time, o.cp56) != IEC104_OK) {
        return IEC104_ERR_OUT_OF_RANGE;
    }
    out = o;
    return IEC104_OK;
}

namespace {

/** @brief Monitor-direction kinds, see from_codec(). */
void monitor_from_codec(Kind kind, const codec::InformationObject& in, iec104_object& o) noexcept {
    switch (kind) {
    case Kind::SinglePoint:
        o.value = in.siq.on ? 1.0 : 0.0;
        o.quality = in.siq.quality;
        break;
    case Kind::DoublePoint:
        o.value = static_cast<double>(in.diq.state);
        o.quality = in.diq.quality;
        break;
    case Kind::StepPosition:
        o.value = in.vti.value;
        o.flags = in.vti.transient ? IEC104_FLAG_TRANSIENT : 0U;
        o.quality = in.qds;
        break;
    case Kind::Bitstring:
        o.bits = in.bsi;
        o.quality = in.qds;
        break;
    case Kind::Normalized:
        o.value = from_nva(in.nva);
        o.quality = in.qds;
        break;
    case Kind::NormalizedNoQds:
        o.value = from_nva(in.nva);
        break;
    case Kind::Scaled:
        o.value = in.sva;
        o.quality = in.qds;
        break;
    case Kind::ShortFloat:
        o.value = static_cast<double>(in.r32);
        o.quality = in.qds;
        break;
    case Kind::Totals:
        o.value = in.bcr.counter;
        o.qualifier = in.bcr.sequence;
        o.flags = static_cast<std::uint8_t>((in.bcr.carry ? IEC104_FLAG_CARRY : 0U) |
                                            (in.bcr.adjusted ? IEC104_FLAG_ADJUSTED : 0U));
        o.quality = in.bcr.invalid ? IEC104_QUALITY_INVALID : 0U;
        break;
    case Kind::EndOfInit:
        o.qualifier = in.coi.cause;
        o.flags = in.coi.parameters_changed ? IEC104_FLAG_PARAMETERS_CHANGED : 0U;
        break;
    default:
        break;
    }
}

/** @brief Control-direction kinds, see from_codec(). */
void control_from_codec(Kind kind, const codec::InformationObject& in, iec104_object& o) noexcept {
    switch (kind) {
    case Kind::SingleCommand:
        o.value = in.sco.on ? 1.0 : 0.0;
        o.qualifier = in.sco.qu;
        o.select = in.sco.select ? 1U : 0U;
        break;
    case Kind::DoubleCommand:
        o.value = in.dco.state;
        o.qualifier = in.dco.qu;
        o.select = in.dco.select ? 1U : 0U;
        break;
    case Kind::StepCommand:
        o.value = in.rco.state;
        o.qualifier = in.rco.qu;
        o.select = in.rco.select ? 1U : 0U;
        break;
    case Kind::SetNormalized:
        o.value = from_nva(in.nva);
        o.qualifier = in.qos.ql;
        o.select = in.qos.select ? 1U : 0U;
        break;
    case Kind::SetScaled:
        o.value = in.sva;
        o.qualifier = in.qos.ql;
        o.select = in.qos.select ? 1U : 0U;
        break;
    case Kind::SetFloat:
        o.value = static_cast<double>(in.r32);
        o.qualifier = in.qos.ql;
        o.select = in.qos.select ? 1U : 0U;
        break;
    case Kind::BitCommand:
        o.bits = in.bsi;
        break;
    case Kind::Interrogation:
        o.qualifier = in.qoi;
        break;
    case Kind::CounterInterrogation:
        o.qualifier = in.qcc.rqt;
        o.bits = in.qcc.frz;
        break;
    case Kind::Read:
        break;
    case Kind::ClockSync:
        o.time = from_cp56(in.cp56);
        break;
    case Kind::ResetProcess:
        o.qualifier = in.qrp;
        break;
    case Kind::TestWithTime:
        o.value = in.tsc;
        break;
    default:
        break;
    }
}

} // namespace

bool from_codec(std::uint8_t type, const codec::InformationObject& in,
                iec104_object& out) noexcept {
    const Kind kind = kind_of(type);
    if (kind == Kind::None) {
        return false;
    }
    iec104_object o{};
    o.type = type;
    o.ioa = in.ioa;
    if (is_monitor(kind)) {
        monitor_from_codec(kind, in, o);
    } else {
        control_from_codec(kind, in, o);
    }
    if (has_time_tag(type)) {
        o.time = from_cp56(in.cp56);
    }
    out = o;
    return true;
}

codec::AsduProfile to_profile(const iec104_link_config& c) noexcept {
    codec::AsduProfile p{};
    p.cot_length = c.cot_length;
    p.ca_length = c.ca_length;
    p.ioa_length = c.ioa_length;
    p.max_asdu_length = c.max_asdu_length;
    p.strict = c.tolerant == 0;
    return p;
}

iec104_asdu_info to_info(const codec::AsduHeader& h) noexcept {
    iec104_asdu_info i{};
    i.type = h.type_id;
    i.cause = h.cause;
    i.negative = h.negative ? 1U : 0U;
    i.test = h.test ? 1U : 0U;
    i.originator = h.originator;
    i.common_address = h.common_address;
    return i;
}

} // namespace iec104::api

// ---------------------------------------------------------------------------
// C API: time (the calendar arithmetic lives in the codec, cp56time2a.hpp)
// ---------------------------------------------------------------------------

extern "C" {

iec104_status iec104_time_from_unix_ms(int64_t unix_ms, iec104_time* out) noexcept {
    if (out == nullptr) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    iec104::codec::Cp56Time2a t{};
    const iec104_status st = iec104::codec::from_unix_ms(unix_ms, t);
    if (st != IEC104_OK) {
        return st;
    }
    *out = iec104::api::from_cp56(t);
    return IEC104_OK;
}

iec104_status iec104_decode_asdu(const iec104_link_config* config, const uint8_t* asdu,
                                 size_t length, iec104_asdu_info* info, iec104_object* objects,
                                 size_t capacity, size_t* count) noexcept {
    if (asdu == nullptr || info == nullptr || count == nullptr ||
        (objects == nullptr && capacity > 0U)) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    iec104_link_config c{};
    iec104_link_config_init(&c);
    if (config != nullptr) {
        c = *config;
    }
    const iec104::codec::AsduProfile profile = iec104::api::to_profile(c);
    if (!iec104::codec::is_valid(profile)) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    std::array<iec104::codec::InformationObject, iec104::codec::kMaxObjects> decoded{};
    iec104::codec::DecodedAsdu d{};
    const iec104_status st =
        iec104::codec::decode_asdu(asdu, length, profile, decoded.data(), decoded.size(), d);
    if (st != IEC104_OK) {
        return st;
    }
    *info = iec104::api::to_info(d.header);
    *count = d.object_count;
    if (d.type == nullptr || !iec104::api::value_type_supported(d.header.type_id)) {
        return IEC104_ERR_UNSUPPORTED;
    }
    if (capacity < d.object_count) {
        return IEC104_ERR_BUFFER_TOO_SMALL;
    }
    for (std::size_t i = 0; i < d.object_count; ++i) {
        // from_codec() only fails for types without mapping, excluded above.
        (void)iec104::api::from_codec(d.header.type_id, decoded[i], objects[i]);
    }
    return IEC104_OK;
}

int64_t iec104_time_to_unix_ms(const iec104_time* time) noexcept {
    iec104::codec::Cp56Time2a t{};
    if (time == nullptr || iec104::api::to_cp56(*time, t) != IEC104_OK) {
        return 0; // a field out of range: no plausible-looking number
    }
    return iec104::codec::to_unix_ms(t);
}

iec104_status iec104_time_check(const iec104_time* time) noexcept {
    if (time == nullptr) {
        return IEC104_ERR_INVALID_ARGUMENT;
    }
    iec104::codec::Cp56Time2a t{};
    return iec104::api::to_cp56(*time, t);
}

} // extern "C"

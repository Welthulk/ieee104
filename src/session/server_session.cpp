/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file server_session.cpp
 * @brief Implementation of the application layer of the controlled station.
 *
 * Layer: session (no I/O).
 */
#include "session/server_session.hpp"

#include "codec/type_ids.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace iec104::session {
using namespace codec; // type and cause names (codec/type_ids.hpp)
namespace {

/** @brief Stations with data points or command points, ascending, each once. */
std::vector<std::uint16_t> station_union(const ProcessImage& image, const CommandTable& commands) {
    std::vector<std::uint16_t> all = image.stations();
    const std::vector<std::uint16_t> more = commands.stations();
    all.insert(all.end(), more.begin(), more.end());
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return all;
}

constexpr std::uint8_t kLastGroup = 36;  // QOI 21..36 = group 1..16
constexpr std::uint8_t kAllCounters = 5; // RQT 5 = general counter request

/** @brief S/E bit of a command object; bitstring commands have none. */
/**
 * @brief True if two commands of @p type ask for the same action (state and
 *        qualifier), ignoring S/E: the execute must repeat what was selected.
 */
bool same_command(std::uint8_t type, const codec::InformationObject& a,
                  const codec::InformationObject& b) noexcept {
    switch (without_time_tag(type)) {
    case kSingleCommand:
        return a.sco.on == b.sco.on && a.sco.qu == b.sco.qu;
    case kDoubleCommand:
        return a.dco.state == b.dco.state && a.dco.qu == b.dco.qu;
    case kStepCommand:
        return a.rco.state == b.rco.state && a.rco.qu == b.rco.qu;
    case kSetNormalized:
        return a.nva == b.nva && a.qos.ql == b.qos.ql;
    case kSetScaled:
        return a.sva == b.sva && a.qos.ql == b.qos.ql;
    case kSetShortFloat: {
        // Compare the transmitted bit patterns, not float values (NaN, -0).
        std::array<std::uint8_t, 4> x{};
        std::array<std::uint8_t, 4> y{};
        codec::encode_r32(a.r32, x.data());
        codec::encode_r32(b.r32, y.data());
        return x == y && a.qos.ql == b.qos.ql;
    }
    default:
        return false;
    }
}

/** @brief Broadcast common address for the CA length of the profile (65535 or 255). */
std::uint16_t broadcast_address(const codec::AsduProfile& profile) noexcept {
    return profile.ca_length == 1U ? 0xFFU : 0xFFFFU;
}

/**
 * @brief Maximum command delay (amendment 1): true if a time-tagged command
 *        must be discarded because it is older than the configured maximum.
 */
bool is_late(std::uint8_t type, const codec::InformationObject& o,
             const StationContext& station) noexcept {
    const std::uint32_t max_delay = station.options->max_command_delay_ms;
    const bool time_tagged =
        (is_command_type(type) || type == kTestWithTime) && without_time_tag(type) != type;
    if (max_delay == 0U || !time_tagged) {
        return false;
    }
    // A time tag that is invalid (IV) or out of range cannot prove that the
    // command is in time; with the check enabled it is discarded as well.
    // TODO(norm): maximum command delay, amendment 1 clause 6; handling of
    // invalid time tags and of time tags in the future (N6).
    if (o.cp56.invalid || codec::validate(o.cp56) != IEC104_OK) {
        return true;
    }
    // Symmetric: a time tag further in the future than the maximum delay is
    // as implausible as one too old (the clocks of both sides disagree), and
    // would otherwise let any command through (E16).
    const std::int64_t age = station.clock.utc_ms - codec::to_unix_ms(o.cp56);
    return age > static_cast<std::int64_t>(max_delay) ||
           -age > static_cast<std::int64_t>(max_delay);
}

} // namespace

// ---------------------------------------------------------------------------
// Incoming requests
// ---------------------------------------------------------------------------

bool ServerSession::known_station(std::uint16_t common_address, std::uint8_t type,
                                  const StationContext& station) const {
    // A station is known by its data points or its command points. The
    // broadcast address is accepted for the system commands interrogation,
    // counter interrogation, clock sync and reset. Without any points the
    // application manages its stations itself.
    // TODO(norm): broadcast address per type, clause unknown
    // (docs/05_Normfragen_und_Festlegungen.md, N10).
    const ProcessImage& image = *station.image;
    const CommandTable& commands = *station.commands;
    if (image.empty() && commands.empty()) {
        return true;
    }
    const bool system = type == kInterrogation || type == kCounterInterrogation ||
                        type == kClockSync || type == kResetProcess;
    if (system && common_address == broadcast_address(profile_)) {
        return true;
    }
    return image.has_station(common_address) || commands.has_station(common_address);
}

bool ServerSession::overloaded(const codec::AsduHeader& header) {
    // Bounded answer queue: a peer that sends requests faster than it
    // acknowledges the answers gets no more answers until the queue drains.
    if (answers_ < kQueueLimit) {
        return false;
    }
    if (!overload_reported_ && observer_ != nullptr) {
        observer_->overloaded(header);
    }
    overload_reported_ = true;
    return true;
}

bool ServerSession::running(std::uint8_t type, const std::vector<std::uint16_t>& stations) const {
    return std::any_of(stations.begin(), stations.end(),
                       [&](std::uint16_t ca) { return running_.count({type, ca}) != 0U; });
}

void ServerSession::ends_request(std::uint8_t type, std::uint16_t station) {
    // The termination just queued (if it could be encoded) ends the interrogation.
    if (!queue_.empty() && queue_.back().points.empty() && queue_.back().event_id == 0U) {
        queue_.back().ends_type = type;
        queue_.back().ends_station = station;
        running_.insert({type, station});
    }
}

bool ServerSession::single_object(const codec::AsduHeader& header, const codec::DecodedAsdu& d,
                                  const std::uint8_t* asdu, std::size_t length) {
    if (d.object_count == 0U) {
        return false; // nothing to act on, nothing to answer
    }
    // A request in control direction carries exactly one object, without SQ
    // (docs/05_Normfragen_und_Festlegungen.md, E13). Taking only the first of
    // several would confirm the whole ASDU but execute a part of it.
    if (d.object_count == 1U && !header.sequence) {
        return true;
    }
    // Confirmation of the request's cause; a cause that is no request of a
    // control direction ASDU is answered as unknown cause (45), never mirrored.
    std::uint8_t cause = kCotUnknownCause;
    if (header.cause == kCotActivation) {
        cause = kCotActivationCon;
    } else if (header.cause == kCotDeactivation) {
        cause = kCotDeactivationCon;
    } else if (header.cause == kCotRequest) {
        cause = kCotRequest;
    }
    answer(asdu, length, cause, true);
    return false;
}

bool ServerSession::handle(const std::uint8_t* asdu, std::size_t length,
                           const StationContext& station, CommandHandler& handler) {
    // What the session queues while it handles a request answers it; only
    // that counts for the overload limit. Data the application sends from a
    // callback meanwhile (enqueue()) does not.
    answering_ = true;
    const bool handled = handle_request(asdu, length, station, handler);
    answering_ = false;
    return handled;
}

bool ServerSession::handle_request(const std::uint8_t* asdu, std::size_t length,
                                   const StationContext& station, CommandHandler& handler) {
    const ProcessImage& image = *station.image;
    observer_ = station.observer; // used by answer() for negative answers
    codec::AsduHeader header{};
    std::size_t header_length = 0;
    if (codec::decode_asdu_header(asdu, length, profile_, header, header_length) != IEC104_OK ||
        codec::is_private_type(header.type_id)) {
        return false; // nothing the session can answer; raw data for the application
    }
    std::array<codec::InformationObject, codec::kMaxObjects> objects{};
    codec::DecodedAsdu d{};
    const iec104_status st =
        codec::decode_asdu(asdu, length, profile_, objects.data(), objects.size(), d);
    if (st == IEC104_ERR_UNSUPPORTED) {
        // Unknown type, or a type the strict profile rejects: negative mirror
        // with cause 44 (docs/02_Technik_und_Quellen.md, "Übertragungsursachen").
        // This answer, too, counts for the limit (E14).
        if (!overloaded(header)) {
            answer(asdu, length, kCotUnknownType, true);
        }
        return true;
    }
    if (st != IEC104_OK) {
        return true; // malformed: no meaningful answer; the raw ASDU was already reported
    }
    if (d.type->direction == codec::Direction::Monitor) {
        return false; // data for the application
    }
    if (overloaded(header)) {
        return true;
    }
    if (!single_object(header, d, asdu, length)) {
        return true;
    }
    const codec::InformationObject& o = objects[0];
    const std::uint8_t type = header.type_id;

    // Maximum command delay (amendment 1): a command with time tag that is
    // older than the configured maximum is discarded without any answer.
    if (is_late(type, o, station)) {
        ++stats_.commands_discarded;
        if (station.observer != nullptr) {
            station.observer->discarded_command(header, o);
        }
        return true;
    }

    if (!known_station(header.common_address, type, station)) {
        answer(asdu, length, kCotUnknownStation, true);
        return true;
    }

    if (type == kInterrogation || type == kCounterInterrogation || type == kRead || type == kTest ||
        type == kTestWithTime) {
        ++stats_.requests;
    }
    switch (type) {
    case kInterrogation:
        answer_interrogation(d, o, station, asdu, length);
        break;
    case kCounterInterrogation:
        answer_counters(d, o, station, asdu, length);
        break;
    case kRead:
        answer_read(d, o, image, asdu, length);
        break;
    case kTest:
    case kTestWithTime:
        // The test command is confirmed by mirroring it (cause 7).
        answer(asdu, length, header.cause == kCotActivation ? kCotActivationCon : kCotUnknownCause,
               header.cause != kCotActivation);
        break;
    default:
        if (is_command_type(type) || type == kClockSync || type == kResetProcess) {
            answer_command(d, o, station, handler, asdu, length);
        } else {
            // Control-direction types the library does not implement yet
            // (parameters 110..113, delay acquisition 106): negative confirmation.
            answer(asdu, length,
                   header.cause == kCotActivation ? kCotActivationCon : kCotUnknownCause, true);
        }
        break;
    }
    return true;
}

void ServerSession::answer_interrogation(const codec::DecodedAsdu& d,
                                         const codec::InformationObject& o,
                                         const StationContext& station, const std::uint8_t* asdu,
                                         std::size_t length) {
    const ProcessImage& image = *station.image;
    const codec::AsduHeader& h = d.header;
    if (h.cause == kCotDeactivation) {
        // Stopping a running interrogation is not supported: negative DEACTCON.
        // TODO(norm): deactivation of an interrogation, clause 7.
        answer(asdu, length, kCotDeactivationCon, true);
        return;
    }
    if (h.cause != kCotActivation) {
        answer(asdu, length, kCotUnknownCause, true);
        return;
    }
    if (o.ioa != 0U) {
        answer(asdu, length, kCotUnknownIoa, true); // interrogation uses IOA 0
        return;
    }
    if (o.qoi < kCotStation || o.qoi > kLastGroup) {
        answer(asdu, length, kCotActivationCon, true);
        return;
    }
    // QOI 20..36 and the cause of the answers 20..36 have the same values:
    // station interrogation answers with 20, group n with 20 + n.
    const unsigned group = o.qoi == kCotStation ? 0U : static_cast<unsigned>(o.qoi - kCotStation);
    const std::vector<std::uint16_t> stations = addressed_stations(h.common_address, station);
    if (running(h.type_id, stations)) {
        answer(asdu, length, kCotActivationCon, true); // E14: one at a time
        return;
    }
    for (const std::uint16_t ca : stations) {
        // Confirmation, data, termination, each with the address of the
        // station (also when the request used the broadcast address).
        codec::AsduHeader reply = h;
        reply.common_address = ca;
        reply.cause = kCotActivationCon;
        push_encoded(reply, o);

        codec::AsduHeader data = h;
        data.common_address = ca;
        data.cause = o.qoi;
        push_job(data, image.select(ca, false, group));

        reply.cause = kCotActivationTerm;
        push_encoded(reply, o);
        ends_request(h.type_id, ca);
    }
}

void ServerSession::answer_counters(const codec::DecodedAsdu& d, const codec::InformationObject& o,
                                    const StationContext& station, const std::uint8_t* asdu,
                                    std::size_t length) {
    const ProcessImage& image = *station.image;
    const codec::AsduHeader& h = d.header;
    if (h.cause != kCotActivation) {
        answer(asdu, length, kCotUnknownCause, true);
        return;
    }
    if (o.ioa != 0U) {
        answer(asdu, length, kCotUnknownIoa, true);
        return;
    }
    if (o.qcc.rqt < 1U || o.qcc.rqt > kAllCounters) {
        answer(asdu, length, kCotActivationCon, true);
        return;
    }
    const unsigned group = o.qcc.rqt == kAllCounters ? 0U : o.qcc.rqt;
    const std::vector<std::uint16_t> stations = addressed_stations(h.common_address, station);
    if (running(h.type_id, stations)) {
        answer(asdu, length, kCotActivationCon, true); // E14: one at a time
        return;
    }
    for (const std::uint16_t ca : stations) {
        codec::AsduHeader reply = h;
        reply.common_address = ca;
        reply.cause = kCotActivationCon;
        push_encoded(reply, o);
        // FRZ 0 = read: report the counters. Freeze and reset (FRZ 1..3) are
        // confirmed, but the image has no frozen values to report.
        // TODO(norm): freeze/reset semantics of the counter interrogation, clause 7.
        if (o.qcc.frz == 0U) {
            codec::AsduHeader data = h;
            data.common_address = ca;
            data.cause = static_cast<std::uint8_t>(kCotCounters + (group == 0U ? 0U : group));
            data.negative = false;
            push_job(data, image.select(ca, true, group));
        }
        reply.cause = kCotActivationTerm;
        push_encoded(reply, o);
        ends_request(h.type_id, ca);
    }
}

void ServerSession::answer_read(const codec::DecodedAsdu& d, const codec::InformationObject& o,
                                const ProcessImage& image, const std::uint8_t* asdu,
                                std::size_t length) {
    const codec::AsduHeader& h = d.header;
    if (h.cause != kCotRequest) {
        answer(asdu, length, kCotUnknownCause, true);
        return;
    }
    const Point* p = image.find(h.common_address, o.ioa);
    if (p == nullptr) {
        answer(asdu, length, kCotUnknownIoa, true);
        return;
    }
    codec::AsduHeader data = h;
    data.type_id = p->type;
    data.cause = kCotRequest;
    push_encoded(data, p->value);
}

void ServerSession::answer_command(const codec::DecodedAsdu& d, const codec::InformationObject& o,
                                   const StationContext& station, CommandHandler& handler,
                                   const std::uint8_t* asdu, std::size_t length) {
    const codec::AsduHeader& h = d.header;
    const bool command = is_command_type(h.type_id);
    if (command && !station.commands->empty()) {
        const CommandPoint* point = station.commands->find(h.common_address, o.ioa);
        if (point == nullptr) {
            answer(asdu, length, kCotUnknownIoa, true);
            return;
        }
        answer_point_command(d, o, *point, station, handler, asdu, length);
        return;
    }
    // Without command points the application alone decides about every command.
    if (h.cause == kCotDeactivation && command) {
        answer(asdu, length, kCotDeactivationCon, false);
        return;
    }
    if (h.cause != kCotActivation) {
        answer(asdu, length, kCotUnknownCause, true);
        return;
    }
    execute(d, o, station, handler, asdu, length);
}

void ServerSession::answer_point_command(const codec::DecodedAsdu& d,
                                         const codec::InformationObject& o,
                                         const CommandPoint& point, const StationContext& station,
                                         CommandHandler& handler, const std::uint8_t* asdu,
                                         std::size_t length) {
    const codec::AsduHeader& h = d.header;
    const auto key = std::make_pair(h.common_address, o.ioa);
    if (h.type_id != point.type) {
        // The point exists but accepts another type (e.g. only with time tag).
        answer(asdu, length, h.cause == kCotDeactivation ? kCotDeactivationCon : kCotActivationCon,
               true);
        return;
    }
    if (h.cause == kCotDeactivation) {
        // Breaking off a selection: confirmed if one exists, else negative.
        const bool selected = selections_.erase(key) > 0U;
        answer(asdu, length, kCotDeactivationCon, !selected);
        return;
    }
    if (h.cause != kCotActivation) {
        answer(asdu, length, kCotUnknownCause, true);
        return;
    }
    if (is_select(h.type_id, o)) {
        if (point.model == CommandModel::Direct) {
            answer(asdu, length, kCotActivationCon, true); // no select on this point
            return;
        }
        const bool accepted = handler.on_command(h, o);
        ++(accepted ? stats_.commands_accepted : stats_.commands_rejected);
        answer(asdu, length, kCotActivationCon, !accepted);
        if (accepted) {
            selections_[key] =
                Selection{h.type_id, o, station.clock.monotonic_ms + point.select_timeout_ms};
        } else {
            selections_.erase(key);
        }
        return;
    }
    if (point.model == CommandModel::SelectExecute) {
        // Execute only the command that was selected, and only in time.
        const auto it = selections_.find(key);
        const bool valid =
            it != selections_.end() && station.clock.monotonic_ms <= it->second.valid_until_ms &&
            it->second.type == h.type_id && same_command(h.type_id, it->second.object, o);
        if (it != selections_.end()) {
            selections_.erase(it);
        }
        if (!valid) {
            answer(asdu, length, kCotActivationCon, true);
            return;
        }
    }
    execute(d, o, station, handler, asdu, length);
}

void ServerSession::execute(const codec::DecodedAsdu& d, const codec::InformationObject& o,
                            const StationContext& station, CommandHandler& handler,
                            const std::uint8_t* asdu, std::size_t length) {
    const codec::AsduHeader& h = d.header;
    const bool accepted = handler.on_command(h, o);
    ++(accepted ? stats_.commands_accepted : stats_.commands_rejected);
    answer(asdu, length, kCotActivationCon, !accepted);
    // Termination after an executed command; a select is only confirmed.
    if (accepted && is_command_type(h.type_id) && station.options->command_termination &&
        !is_select(h.type_id, o)) {
        answer(asdu, length, kCotActivationTerm, false);
    }
}

// ---------------------------------------------------------------------------
// Outgoing
// ---------------------------------------------------------------------------

std::vector<std::uint16_t> ServerSession::addressed_stations(std::uint16_t common_address,
                                                             const StationContext& station) const {
    if (common_address != broadcast_address(profile_)) {
        return {common_address};
    }
    // Broadcast: every known station answers with its own address. Without
    // any points the application manages its stations: the request is
    // answered once, with the broadcast address.
    std::vector<std::uint16_t> all = station_union(*station.image, *station.commands);
    if (all.empty()) {
        all.push_back(common_address);
    }
    return all;
}

void ServerSession::on_started(const ProcessImage& image, const CommandTable& commands,
                               const SessionOptions& options) {
    if (!options.send_end_of_init || init_sent_) {
        return;
    }
    init_sent_ = true;
    // One end of initialization per station (type 70, cause 4, IOA 0;
    // docs/05_Normfragen_und_Festlegungen.md, N8).
    for (const std::uint16_t station : station_union(image, commands)) {
        codec::AsduHeader h{};
        h.type_id = kEndOfInit;
        h.cause = kCotInitialized;
        h.originator = originator_;
        h.common_address = station;
        codec::InformationObject o{};
        o.coi = codec::Coi{options.cause_of_init, false};
        push_encoded(h, o);
    }
}

iec104_status ServerSession::enqueue(const std::uint8_t* asdu, std::size_t length) {
    if (queue_.size() >= kQueueLimit) {
        return IEC104_ERR_WOULD_BLOCK;
    }
    if (length == 0U) {
        return IEC104_OK;
    }
    Item item{};
    item.asdu.assign(asdu, asdu + length); // data of the application, no answer
    queue_.push_back(std::move(item));
    return IEC104_OK;
}

void ServerSession::enqueue_event(const std::uint8_t* asdu, std::size_t length, std::uint64_t id) {
    Item item{};
    item.asdu.assign(asdu, asdu + length);
    item.event_id = id;
    queue_.push_back(std::move(item));
}

void ServerSession::drop_events() {
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
                                [](const Item& i) { return i.event_id != 0U; }),
                 queue_.end());
}

void ServerSession::drop_event(std::uint64_t id) {
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
                                [id](const Item& i) { return i.event_id == id; }),
                 queue_.end());
}

void ServerSession::answer(const std::uint8_t* asdu, std::size_t length, std::uint8_t cause,
                           bool negative) {
    push_ready(mirror(asdu, length, cause, negative));
    if (negative) {
        ++stats_.negative_answers;
        if (observer_ != nullptr) {
            observer_->negative_answer(asdu, length, cause);
        }
    }
}

void ServerSession::push_ready(std::vector<std::uint8_t> asdu) {
    if (asdu.empty()) {
        return;
    }
    Item item{};
    item.asdu = std::move(asdu);
    item.answer = answering_;
    answers_ += answering_ ? 1U : 0U;
    queue_.push_back(std::move(item));
}

void ServerSession::push_encoded(const codec::AsduHeader& header,
                                 const codec::InformationObject& object) {
    std::array<std::uint8_t, codec::kMaxAsduLength> buf{};
    std::size_t n = 0;
    if (codec::encode_asdu(header, &object, 1, profile_, buf.data(), buf.size(), n) == IEC104_OK) {
        push_ready({buf.begin(), buf.begin() + static_cast<long>(n)});
    }
}

void ServerSession::push_job(const codec::AsduHeader& header, std::vector<Point> points) {
    if (points.empty()) {
        return; // nothing to report: confirmation and termination follow directly
    }
    Item item{};
    item.header = header;
    item.points = std::move(points);
    item.answer = answering_;
    answers_ += answering_ ? 1U : 0U;
    queue_.push_back(std::move(item));
}

std::vector<std::uint8_t> ServerSession::mirror(const std::uint8_t* asdu, std::size_t length,
                                                std::uint8_t cause, bool negative) const {
    // The answer is the request itself with a new cause and P/N bit; only the
    // data unit identifier changes. This also works for types the codec
    // does not know (cause 44).
    codec::AsduHeader h{};
    std::size_t header_length = 0;
    if (codec::decode_asdu_header(asdu, length, profile_, h, header_length) != IEC104_OK) {
        return {};
    }
    h.cause = cause;
    h.negative = negative;
    std::vector<std::uint8_t> out(asdu, asdu + length);
    std::size_t written = 0;
    if (codec::encode_asdu_header(h, profile_, out.data(), out.size(), written) != IEC104_OK) {
        return {};
    }
    return out;
}

void ServerSession::pump(AsduSender& sender) {
    while (!queue_.empty() && sender.can_send()) {
        Item& item = queue_.front();
        if (item.points.empty()) {
            if (sender.send(item.asdu.data(), item.asdu.size()) != IEC104_OK) {
                return;
            }
            if (item.event_id != 0U) {
                sender.sent_event(item.event_id);
            }
            if (item.ends_type != 0U) {
                running_.erase({item.ends_type, item.ends_station}); // interrogation complete
            }
            pop_front();
            continue;
        }
        if (!pump_job(item, sender)) {
            return;
        }
        if (item.next >= item.points.size()) {
            pop_front();
        }
    }
}

void ServerSession::pop_front() {
    if (queue_.front().answer) {
        --answers_;
    }
    queue_.pop_front();
    if (answers_ < kQueueLimit / 2U) {
        overload_reported_ = false;
    }
}

bool ServerSession::pump_job(Item& job, AsduSender& sender) {
    // Collect the next run of points of the same type (at most 127).
    const std::uint8_t type = job.points[job.next].type;
    std::vector<codec::InformationObject> objects;
    for (std::size_t i = job.next;
         i < job.points.size() && job.points[i].type == type && objects.size() < codec::kMaxObjects;
         ++i) {
        objects.push_back(job.points[i].value);
    }
    codec::AsduHeader h = job.header;
    h.type_id = type;
    h.sequence = false;
    std::array<std::uint8_t, codec::kMaxAsduLength> buf{};
    std::size_t n = 0;
    std::size_t used = 0;
    if (codec::encode_asdu_fitting(h, objects.data(), objects.size(), profile_, buf.data(),
                                   buf.size(), n, used) != IEC104_OK) {
        // Some point of the run cannot be encoded. Send the first one alone; only
        // a point that fails on its own is left out (and reported), so that one
        // bad point never hides the valid ones of the same run.
        if (codec::encode_asdu(h, objects.data(), 1, profile_, buf.data(), buf.size(), n) !=
            IEC104_OK) {
            if (observer_ != nullptr) {
                observer_->skipped_point(h, objects.front());
            }
            ++job.next;
            return true;
        }
        used = 1;
    }
    if (sender.send(buf.data(), n) != IEC104_OK) {
        return false;
    }
    job.next += used;
    return true;
}

} // namespace iec104::session

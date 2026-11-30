/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file fuzz_station.cpp
 * @brief libFuzzer target: a controlled station over many requests (with state).
 *
 * fuzz_session feeds one ASDU into a fresh session. This target keeps one
 * session and one process image for the whole input, so that sequences are
 * reached: requests while earlier answers wait (window full), select then
 * execute, updates of the image between requests, points that cannot be
 * encoded. The input is a program of records:
 *
 *   op 0  length n, then n octets   one ASDU from the controlling station
 *   op 1  budget b                  the window takes b more ASDUs (pump)
 *   op 2  ioa, value                update of a point in the image
 *   op 3  -                         a point whose value cannot be encoded
 *   op 4  count c                   the last ASDU again, c * 64 times (reaches
 *                                   the limit of the queue with a short input)
 *
 * Invariants (abort on violation):
 *   - no crash, no sanitizer finding;
 *   - the answer queue stays bounded (kQueueLimit plus the answers of one
 *     request), whatever the peer sends and however full the window is;
 *   - every answer has a valid length and an answer cause, and decodes again
 *     (except the mirror of an unknown type, cause 44);
 *   - the application is asked at most once per command request.
 *
 * Build:  cmake --preset fuzz && cmake --build --preset fuzz
 * Run:    ./build/fuzz/fuzz_station -max_total_time=300 fuzz/corpus_station
 */
#include "codec/asdu.hpp"
#include "session/process_image.hpp"
#include "session/server_session.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

using namespace iec104;

namespace {

class Sender : public session::AsduSender {
  public:
    std::size_t budget{0};
    std::size_t sent{0};
    bool can_send() override { return budget > 0U; }
    iec104_status send(const std::uint8_t* asdu, std::size_t length) override {
        if (budget == 0U) {
            return IEC104_ERR_WOULD_BLOCK;
        }
        check_answer(asdu, length);
        --budget;
        ++sent;
        return IEC104_OK;
    }

  private:
    static bool answer_cause(std::uint8_t cause) {
        return cause == 4U || cause == 5U || cause == 7U || cause == 9U || cause == 10U ||
               (cause >= 20U && cause <= 41U) || (cause >= 44U && cause <= 47U);
    }
    static void check_answer(const std::uint8_t* asdu, std::size_t length) {
        if (length == 0U || length > codec::kMaxAsduLength) {
            std::abort();
        }
        codec::AsduHeader h{};
        std::size_t n = 0;
        if (codec::decode_asdu_header(asdu, length, codec::kIec104Profile, h, n) != IEC104_OK ||
            !answer_cause(h.cause)) {
            std::abort();
        }
        if (h.cause != 44U) {
            std::array<codec::InformationObject, codec::kMaxObjects> objects{};
            codec::DecodedAsdu d{};
            if (codec::decode_asdu(asdu, length, codec::kIec104Profile, objects.data(),
                                   objects.size(), d) != IEC104_OK) {
                std::abort();
            }
        }
    }
};

class Handler : public session::CommandHandler {
  public:
    std::size_t calls{0};
    bool on_command(const codec::AsduHeader& /*header*/,
                    const codec::InformationObject& /*object*/) override {
        ++calls;
        return (calls % 2U) == 0U;
    }
};

session::ProcessImage make_image() {
    session::ProcessImage image;
    for (std::uint32_t i = 0; i < 64U; ++i) {
        codec::InformationObject o{};
        o.ioa = 100U + i;
        o.sva = static_cast<std::int16_t>(i);
        (void)image.set(1, 11, o, static_cast<std::uint16_t>(1U << (i % 16U)));
    }
    codec::InformationObject c{};
    c.ioa = 200;
    (void)image.set(1, 15, c, 1);
    (void)image.set(2, 1, c, 2);
    return image;
}

session::CommandTable make_commands() {
    session::CommandTable table;
    (void)table.set(1, 6000, session::CommandPoint{45, session::CommandModel::SelectExecute, 5000});
    (void)table.set(1, 5000, session::CommandPoint{49, session::CommandModel::Direct, 0});
    (void)table.set(1, 6001, session::CommandPoint{58, session::CommandModel::Direct, 0});
    return table;
}

bool is_command(std::uint8_t type) {
    return (type >= 45U && type <= 51U) || (type >= 58U && type <= 64U) || type == 103U ||
           type == 105U;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    session::ProcessImage image = make_image();
    static const session::CommandTable commands = make_commands();
    session::SessionOptions options;
    options.max_command_delay_ms = 10000;
    session::ServerSession s(codec::kIec104Profile, 0);
    Handler handler;
    Sender sender;
    const session::StationContext station{&image, &commands, &options,
                                          session::SessionClock{1000, 1795604465931LL}};
    s.on_started(image, commands, options);

    std::size_t command_requests = 0;
    const std::uint8_t* last = nullptr; // last ASDU of op 0
    std::size_t last_length = 0;
    std::size_t i = 0;
    while (i < size) {
        const std::uint8_t op = data[i++] % 5U;
        if (op == 0U) {
            if (i >= size) {
                break;
            }
            const std::size_t n = std::min<std::size_t>(data[i++], size - i);
            if (n > 0U && n <= codec::kMaxAsduLength) {
                command_requests += is_command(data[i]) ? 1U : 0U;
                (void)s.handle(data + i, n, station, handler);
                last = data + i;
                last_length = n;
            }
            i += n;
        } else if (op == 4U) {
            if (i >= size) {
                break;
            }
            const std::size_t repeat = std::size_t{data[i++]} * 64U;
            for (std::size_t r = 0; last != nullptr && r < repeat; ++r) {
                command_requests += is_command(last[0]) ? 1U : 0U;
                (void)s.handle(last, last_length, station, handler);
            }
        } else if (op == 1U) {
            if (i >= size) {
                break;
            }
            sender.budget = data[i++];
            s.pump(sender);
        } else if (op == 2U) {
            if (i + 1U >= size) {
                break;
            }
            codec::InformationObject o{};
            o.ioa = 100U + (data[i] % 64U);
            o.sva = static_cast<std::int16_t>(data[i + 1U]);
            (void)image.update(1, 11, o);
            i += 2U;
        } else {
            codec::InformationObject bad{};
            bad.ioa = 300;
            bad.bcr.sequence = 40; // 0..31: cannot be encoded
            (void)image.set(1, 15, bad, 1);
        }
        // Bounded, however the peer behaves: the limit plus what one request adds.
        if (s.queued_answers() > session::ServerSession::kQueueLimit + 16U ||
            s.queued() > (2U * session::ServerSession::kQueueLimit) + 16U) {
            std::abort();
        }
    }
    if (handler.calls > command_requests) {
        std::abort();
    }
    sender.budget = 1000000;
    s.pump(sender);
    return 0;
}

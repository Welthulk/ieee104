/*
 * SPDX-FileCopyrightText: 2026 SOPTIM AG
 * SPDX-License-Identifier: LicenseRef-Proprietary
 * Author: Udo Schmitz (SOPTIM AG)
 * All rights reserved by SOPTIM AG.
 */
/**
 * @file test_tls_session.cpp
 * @brief TLS sessions of the transport layer, directly over a socket pair.
 *
 * For what the C API cannot show on 127.0.0.1 alone: which host a session is
 * resumed for, data waiting inside the TLS session, and a TLS 1.2
 * renegotiation while the peer sends.
 * Certificates: test PKI of tools/make_test_certs.sh (server names localhost
 * and 127.0.0.1). Rules: docs/06_Anleitung.md, section 7 and "Regeln".
 */
#include "transport/link.hpp"
#include "transport/tcp.hpp"
#include "transport/tls.hpp"

#include <array>
#include <gtest/gtest.h>
#include <memory>
#include <poll.h>
#include <string>
#include <sys/socket.h>

using namespace iec104::transport;

namespace {

std::string cert(const std::string& name) {
    return std::string(IEC104_TEST_CERT_DIR) + "/" + name;
}

TlsSettings settings(const std::string& name) {
    TlsSettings s;
    s.ca_file = cert("ca.pem");
    s.certificate_file = cert(name + ".pem");
    s.private_key_file = cert(name + ".key");
    return s;
}

/** @brief A client and a server session on both ends of a socket pair. */
struct Pair {
    Socket a;
    Socket b;
    std::unique_ptr<TlsSession> client;
    std::unique_ptr<TlsSession> server;

    bool open(TlsContext& client_ctx, TlsContext& server_ctx, const std::string& connect_name) {
        std::array<int, 2> fds{};
        if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, fds.data()) != 0) {
            return false;
        }
        a = Socket(fds[0]);
        b = Socket(fds[1]);
        if (client_ctx.create_session(a, connect_name, client) != IEC104_OK ||
            server_ctx.create_session(b, "", server) != IEC104_OK) {
            return false;
        }
        bool client_done = false;
        bool server_done = false;
        for (int i = 0; i < 1000 && !(client_done && server_done); ++i) {
            const iec104_status c = client_done ? IEC104_OK : client->handshake();
            const iec104_status s = server_done ? IEC104_OK : server->handshake();
            if ((c != IEC104_OK && c != IEC104_ERR_WOULD_BLOCK) ||
                (s != IEC104_OK && s != IEC104_ERR_WOULD_BLOCK)) {
                return false;
            }
            client_done = c == IEC104_OK;
            server_done = s == IEC104_OK;
        }
        return client_done && server_done;
    }

    /** @brief The server sends @p text; the client reads it (and the session tickets before it). */
    std::string transfer(const std::string& text, std::size_t chunk = 64) {
        std::size_t written = 0;
        EXPECT_EQ(
            server->write(reinterpret_cast<const std::uint8_t*>(text.data()), text.size(), written),
            IEC104_OK);
        std::string got;
        std::array<std::uint8_t, 64> buf{};
        for (int i = 0; i < 1000 && got.size() < text.size(); ++i) {
            std::size_t n = 0;
            if (client->read(buf.data(), std::min(chunk, buf.size()), n) == IEC104_OK) {
                got.append(reinterpret_cast<const char*>(buf.data()), n);
                if (got.size() < text.size()) {
                    EXPECT_TRUE(client->has_buffered_input()) << "rest of the record waits";
                }
            }
        }
        return got;
    }
};

class TlsSessions : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!tls_available()) {
            GTEST_SKIP() << "library built without TLS";
        }
        std::string error;
        ASSERT_EQ(create_tls_context(TlsRole::Client, settings("client"), client_ctx_, error),
                  IEC104_OK)
            << error;
        ASSERT_EQ(create_tls_context(TlsRole::Server, settings("server"), server_ctx_, error),
                  IEC104_OK)
            << error;
    }

    /** @brief One connection to @p name; true if it resumed an earlier session. */
    bool resumed(const std::string& name) {
        Pair p;
        EXPECT_TRUE(p.open(*client_ctx_, *server_ctx_, name)) << name;
        EXPECT_EQ(p.transfer("hello"), "hello"); // also takes the TLS 1.3 session ticket
        const bool r = p.client->info().resumed;
        // Orderly end (close_notify), as the link does it: otherwise OpenSSL
        // marks the session as not resumable.
        p.client->shutdown();
        p.server->shutdown();
        return r;
    }

    std::shared_ptr<TlsContext> client_ctx_;
    std::shared_ptr<TlsContext> server_ctx_;
};

} // namespace

// Rule (review of 1.1.0): resumption skips the check of certificate and name,
// so a session is offered only to the host it was made with. The certificate
// of the test server names both 127.0.0.1 and localhost.
TEST_F(TlsSessions, ResumedOnlyForTheSameHost) {
    EXPECT_FALSE(resumed("127.0.0.1"));
    EXPECT_TRUE(resumed("127.0.0.1"));
    EXPECT_FALSE(resumed("localhost")) << "session of 127.0.0.1 offered to another host";
    EXPECT_TRUE(resumed("localhost"));
}

// Rule (review of 1.1.0): data decrypted but not yet read stays inside the
// TLS session, where poll() does not see it; has_buffered_input() reports it,
// so that the link reads on after back-pressure.
TEST_F(TlsSessions, BufferedInputIsReported) {
    Pair p;
    ASSERT_TRUE(p.open(*client_ctx_, *server_ctx_, "127.0.0.1"));
    EXPECT_FALSE(p.client->has_buffered_input());
    EXPECT_EQ(p.transfer(std::string(40, 'x'), 6), std::string(40, 'x')); // 6 octets at a time
    EXPECT_FALSE(p.client->has_buffered_input());
}

namespace {

struct RecordingSink : LinkSink {
    bool closed{false};
    LinkCloseReason reason{LinkCloseReason::None};
    int renewals{0};
    std::string errors;
    void on_asdu(std::uint32_t /*id*/, const std::uint8_t* /*asdu*/, std::size_t /*n*/) override {}
    void on_state(std::uint32_t /*id*/, iec104::apci::State /*state*/) override {}
    void on_closed(std::uint32_t /*id*/, LinkCloseReason r,
                   iec104::apci::CloseReason /*p*/) override {
        closed = true;
        reason = r;
    }
    void on_tls(std::uint32_t /*id*/, TlsEvent event, const std::string& text) override {
        renewals += event == TlsEvent::Renewal && text == "renegotiation complete" ? 1 : 0;
        if (event == TlsEvent::Error) {
            errors += text + "; ";
        }
    }
};

} // namespace

// Rule (review of 1.1.0): during a TLS 1.2 renegotiation started by the client,
// data of the station that arrives before its handshake answer must not end
// the link. Before the fix the client answered the first TESTFR act, the write
// drove the handshake, met the second record and OpenSSL failed ("unexpected
// record"). Now the link writes nothing until the handshake is done.
TEST_F(TlsSessions, RenegotiationWhileThePeerSends) {
    TlsSettings cs = settings("client");
    cs.max_version = kTls12;
    cs.renewal_interval_ms = 1000;
    cs.peer_name = "*";
    std::shared_ptr<TlsContext> client_ctx;
    std::string error;
    ASSERT_EQ(create_tls_context(TlsRole::Client, cs, client_ctx, error), IEC104_OK) << error;

    std::array<int, 2> fds{};
    ASSERT_EQ(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, fds.data()), 0);
    Socket server_socket(fds[1]);
    std::unique_ptr<TlsSession> server;
    ASSERT_EQ(server_ctx_->create_session(server_socket, "", server), IEC104_OK);
    Link link;
    RecordingSink sink;
    iec104::apci::TimeMs now = 1000;
    ASSERT_EQ(link.init_connecting(1, iec104::apci::ApciConfig{}, Socket(fds[0]), now, client_ctx,
                                   "localhost"),
              IEC104_OK);
    bool server_done = false;
    for (int i = 0; i < 200 && (link.connecting() || !server_done); ++i) {
        link.service(POLLIN | POLLOUT, now, sink);
        server_done = server_done || server->handshake() == IEC104_OK;
    }
    ASSERT_FALSE(link.connecting());
    ASSERT_FALSE(sink.closed) << sink.errors;

    now += 1500; // renewal interval over: the client sends its ClientHello
    link.service(0, now, sink);
    ASSERT_TRUE(link.connecting() == false && !sink.closed);
    // Two TESTFR act in two records, before the station has read the ClientHello.
    const std::array<std::uint8_t, 6> testfr_act{0x68, 0x04, 0x43, 0x00, 0x00, 0x00};
    for (int r = 0; r < 2; ++r) {
        std::size_t written = 0;
        ASSERT_EQ(server->write(testfr_act.data(), testfr_act.size(), written), IEC104_OK);
    }
    std::string received;
    std::array<std::uint8_t, 256> buf{};
    for (int i = 0; i < 200 && !sink.closed && received.size() < 12U; ++i) {
        link.service(POLLIN | POLLOUT, now, sink);
        std::size_t n = 0;
        if (server->read(buf.data(), buf.size(), n) == IEC104_OK) {
            received.append(reinterpret_cast<const char*>(buf.data()), n);
        }
    }
    EXPECT_FALSE(sink.closed) << "closed, reason " << static_cast<int>(sink.reason) << ": "
                              << sink.errors;
    const std::string con("\x68\x04\x83\x00\x00\x00", 6);
    EXPECT_EQ(received, con + con) << "both TESTFR answered after the handshake";
    EXPECT_EQ(sink.renewals, 1);
}

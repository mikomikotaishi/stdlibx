#include <version>
#include "Macros.hpp"

import stdx;

#if defined(STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY) \
    && defined(STDLIBX_EXECUTION_AVAILABLE) && defined(STDLIBX_NET_ASYNC_TASKS)
using stdx::collections::Vector;
using stdx::net::Endpoint;
using stdx::net::IPAddress;
using stdx::net::Reactor;
using stdx::net::TcpListener;
using stdx::net::TcpStream;
using stdx::net::ws::AsyncWebSocket;
using stdx::net::ws::CloseCode;
using stdx::net::ws::Listener;
using stdx::net::ws::Opcode;
using stdx::thread::Thread;

using namespace stdx::test;

namespace {
    [[nodiscard]]
    Endpoint loopback_any_port() {
        return Endpoint(IPAddress::loopback(IPAddress::Family::IPV4), 0);
    }

    /// Builds an unmasked server->client frame (servers must not mask).
    [[nodiscard]]
    Vector<byte> server_frame(Opcode opcode, StringView payload, bool fin = true) {
        Vector<byte> out;
        out.push_back(static_cast<byte>((fin ? 0x80u : 0x00u) | static_cast<u8>(opcode)));
        const usize len = payload.size();
        out.push_back(static_cast<byte>(len)); // test payloads stay <= 125, mask bit clear
        for (char c: payload) {
            out.push_back(static_cast<byte>(c));
        }
        return out;
    }

    /// Reads one client frame's payload off a blocking socket, unmasking it.
    [[nodiscard]]
    String read_client_frame(TcpStream& peer, Opcode& opcode_out) {
        Array<byte, 2> header = {};
        static_cast<void>(peer.receive_exactly(Span<byte>(header.data(), 2)));
        opcode_out = static_cast<Opcode>(static_cast<u8>(header[0]) & 0x0Fu);
        const u8 len = static_cast<u8>(header[1]) & 0x7Fu; // test frames are short
        const bool masked = (static_cast<u8>(header[1]) & 0x80u) != 0;

        Array<byte, 4> mask = {};
        if (masked) {
            static_cast<void>(peer.receive_exactly(Span<byte>(mask.data(), 4)));
        }
        Vector<byte> payload(len, byte{0});
        if (len > 0) {
            static_cast<void>(peer.receive_exactly(Span<byte>(payload.data(), len)));
        }
        String out;
        for (usize i = 0; i < len; ++i) {
            out += static_cast<char>(static_cast<u8>(payload[i]) ^ static_cast<u8>(mask[i % 4]));
        }
        return out;
    }

    /// A listener that records everything it is handed.
    struct RecordingListener: public Listener {
        bool opened = false;
        Vector<String> texts;
        bool pinged = false;
        bool closed = false;
        u16 close_code = 0;
        String error;

        void on_open() override {
            opened = true;
        }

        void on_text(StringView text) override {
            texts.push_back(String(text));
        }

        void on_ping(Span<const byte>) override {
            pinged = true;
        }

        void on_close(u16 code, StringView) override {
            closed = true;
            close_code = code;
        }

        void on_error(StringView message) override {
            error = String(message);
        }
    };

    /// Accepts one connection and returns the server side as a blocking peer.
    [[nodiscard]]
    TcpStream accept_one(TcpListener& listener) {
        while (true) {
            if (Optional<TcpStream> peer = listener.try_accept()) {
                return Ops::move(*peer);
            }
            Thread::sleep_for(1ms);
        }
    }
}

/**
 * @brief The run loop delivers text messages and a close to the listener.
 */
void test_async_ws_receives_text_and_close() {
    Reactor reactor;
    TcpListener listener = TcpListener::bind(loopback_any_port());
    listener.socket().set_blocking(false);
    const Endpoint bound = listener.local_endpoint();

    // The "server": a blocking peer that sends two text frames then a close.
    Thread server([bound] -> void {
        TcpStream client = TcpStream::connect(bound);
        client.send_all(Span<const byte>(server_frame(Opcode::TEXT, "hello").data(), server_frame(Opcode::TEXT, "hello").size()));
        client.send_all(Span<const byte>(server_frame(Opcode::TEXT, "world").data(), server_frame(Opcode::TEXT, "world").size()));
        const Vector<byte> close = server_frame(Opcode::CLOSE, "");
        client.send_all(Span<const byte>(close.data(), close.size()));
        // Read the echoed close so the peer's write side does not RST early.
        Array<byte, 8> drain = {};
        static_cast<void>(client.receive(Span<byte>(drain.data(), drain.size())));
    });

    TcpStream peer = accept_one(listener);
    peer.socket().set_blocking(false);

    RecordingListener recorder;
    AsyncWebSocket<TcpStream> ws(reactor, Ops::move(peer));
    reactor.run_until(ws.run(recorder));

    server.join();

    expect(recorder.opened, "on_open fired before any frame");
    expect_eq(recorder.texts.size(), 2uz, "both text messages were delivered");
    if (recorder.texts.size() == 2) {
        expect_eq(recorder.texts[0], "hello"s, "first message");
        expect_eq(recorder.texts[1], "world"s, "second message");
    }
    expect(recorder.closed, "on_close fired");
    expect(recorder.error.empty(), "no error was reported");
}

/**
 * @brief A fragmented message is reassembled before on_text.
 */
void test_async_ws_reassembles_fragments() {
    Reactor reactor;
    TcpListener listener = TcpListener::bind(loopback_any_port());
    listener.socket().set_blocking(false);
    const Endpoint bound = listener.local_endpoint();

    Thread server([bound] -> void {
        TcpStream client = TcpStream::connect(bound);
        const Vector<byte> f1 = server_frame(Opcode::TEXT, "Hel", false);
        const Vector<byte> f2 = server_frame(Opcode::CONTINUATION, "lo", true);
        const Vector<byte> close = server_frame(Opcode::CLOSE, "");
        client.send_all(Span<const byte>(f1.data(), f1.size()));
        client.send_all(Span<const byte>(f2.data(), f2.size()));
        client.send_all(Span<const byte>(close.data(), close.size()));
        Array<byte, 8> drain = {};
        static_cast<void>(client.receive(Span<byte>(drain.data(), drain.size())));
    });

    TcpStream peer = accept_one(listener);
    peer.socket().set_blocking(false);

    RecordingListener recorder;
    AsyncWebSocket<TcpStream> ws(reactor, Ops::move(peer));
    reactor.run_until(ws.run(recorder));
    server.join();

    expect_eq(recorder.texts.size(), 1uz, "one reassembled message");
    if (!recorder.texts.empty()) {
        expect_eq(recorder.texts[0], "Hello"s, "fragments were joined in order");
    }
}

/**
 * @brief An async send produces a correctly masked client frame on the wire.
 */
void test_async_ws_send_text_masks() {
    Reactor reactor;
    TcpListener listener = TcpListener::bind(loopback_any_port());
    listener.socket().set_blocking(false);
    const Endpoint bound = listener.local_endpoint();

    String got;
    Opcode got_opcode = Opcode::CONTINUATION;
    Thread server([bound, &got, &got_opcode] -> void {
        TcpStream client = TcpStream::connect(bound);
        got = read_client_frame(client, got_opcode);
    });

    TcpStream peer = accept_one(listener);
    peer.socket().set_blocking(false);

    AsyncWebSocket<TcpStream> ws(reactor, Ops::move(peer));
    reactor.run_until(ws.send_text("ping!"));
    server.join();

    expect(got_opcode == Opcode::TEXT, "a text frame was sent");
    expect_eq(got, "ping!"s, "the masked payload unmasks to the sent text");
}
#endif

int main(int argc, char* argv[]) {
    #if defined(STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY) \
        && defined(STDLIBX_EXECUTION_AVAILABLE) && defined(STDLIBX_NET_ASYNC_TASKS)
    return run(argc, argv, {
        {"WebSocketAsync.receives_text_and_close", test_async_ws_receives_text_and_close},
        {"WebSocketAsync.reassembles_fragments", test_async_ws_reassembles_fragments},
        {"WebSocketAsync.send_text_masks", test_async_ws_send_text_masks},
    });
    #else
    System::out.println("[test] Test disabled (needs STDLIBX_NET_ASYNC_TASKS + OpenSSL).");
    return System::EXIT_SUCCESS;
    #endif
}

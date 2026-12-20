#pragma once

using stdx::collections::Vector;

// The asynchronous WebSocket surface needs both the reactor's sender operations
// (STDLIBX_EXECUTION_AVAILABLE) and its run_until entry point
// (STDLIBX_NET_ASYNC_TASKS), exactly as net/async.inl and NetAsyncTest.cpp gate
// themselves. OpenSSL gates the handshake/wss transport it shares with the sync
// core.
#if defined(STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY) \
    && defined(STDLIBX_EXECUTION_AVAILABLE) && defined(STDLIBX_NET_ASYNC_TASKS)

/**
 * @namespace stdx::net::ws
 * @brief WebSocket (RFC 6455) client types in the shape of {@code java.net.http.WebSocket}.
 */
export namespace stdx::net::ws {
    /**
     * @class Listener
     * @brief Callbacks for an {@link AsyncWebSocket}, mirroring {@code java.net.http.WebSocket.Listener}.
     *
     * The reactor delivers events here as they arrive: a full text or binary
     * message, a ping/pong, or a close. Every method has a default no-op, so a
     * subclass overrides only what it cares about — the same ergonomics as
     * Java's interface with default methods. Control frames are handled by the
     * socket (a ping is auto-ponged, a close is echoed) before the corresponding
     * callback fires, so a listener sees them for observation, not obligation.
     *
     * Callbacks run on the reactor's own thread, one at a time, between frame
     * reads — never concurrently. A callback must not block that thread (it would
     * stall every other connection on the same reactor); to do slow work, hand it
     * off elsewhere and return promptly.
     */
    class Listener {
    public:
        virtual ~Listener() = default;

        /**
         * @brief Called once, after the handshake, before any frame is read.
         */
        virtual void on_open() {}

        /**
         * @brief Called with each complete text message.
         * @param text The reassembled UTF-8 payload (valid only during the call).
         */
        virtual void on_text([[maybe_unused]] StringView text) {}

        /**
         * @brief Called with each complete binary message.
         * @param data The reassembled payload (valid only during the call).
         */
        virtual void on_binary([[maybe_unused]] Span<const byte> data) {}

        /**
         * @brief Called when a ping arrives (already answered with a pong).
         * @param payload The ping's application data.
         */
        virtual void on_ping([[maybe_unused]] Span<const byte> payload) {}

        /**
         * @brief Called when a pong arrives (a keepalive or a reply to our ping).
         * @param payload The pong's application data.
         */
        virtual void on_pong([[maybe_unused]] Span<const byte> payload) {}

        /**
         * @brief Called once when the peer closes, after the close is echoed.
         * @param code The close status code (1005 if the peer sent none).
         * @param reason The close reason text, if any.
         *
         * No further callback fires after this; the run loop completes.
         */
        virtual void on_close([[maybe_unused]] u16 code, [[maybe_unused]] StringView reason) {}

        /**
         * @brief Called if the connection fails with a protocol or transport error.
         * @param message A description of what went wrong.
         *
         * Terminal, like {@link on_close}: the run loop stops after this.
         */
        virtual void on_error([[maybe_unused]] StringView message) {}
    };

    /**
     * @class AsyncWebSocket
     * @brief A reactor-driven RFC 6455 connection delivering frames to a {@link Listener}.
     *
     * The asynchronous counterpart of {@link WebSocket}, in the shape of
     * {@code java.net.http.WebSocket}: instead of a blocking {@code receive()},
     * a {@link run} coroutine reads frames and dispatches them to a
     * {@link Listener}, and the {@code send_*} operations return
     * {@link Reactor::Task} coroutines. All of it is driven on one reactor
     * thread via {@code reactor.run_until(socket.run(listener))}.
     *
     * It reuses the pure {@link FrameCodec} and the {@link WebSocket}'s own
     * message-assembly rules; only the I/O is different — {@code co_await
     * reactor.receive/send_all} over the transport in place of blocking calls.
     * The transport must be non-blocking (its {@code try_*} answering "not yet"
     * with an empty Optional is what every reactor operation is built on) and
     * already handshaked (the opening handshake is done synchronously by
     * {@link AsyncWebSocketClient} before the reactor sees the stream).
     *
     * @warning TLS renegotiation is not handled: the reactor's receive/send wait
     * on a fixed readiness direction, while a mid-stream TLS renegotiation can
     * transiently want the opposite one. The handshake is completed synchronously
     * before this point, so the data phase is safe unless the peer forces a
     * renegotiation — which this client does not initiate and which is rare for
     * wss. A plaintext ws transport has no such caveat.
     *
     * @tparam Stream The connected, non-blocking transport (TcpStream or TlsStream).
     */
    template <typename Stream>
    class [[nodiscard]] AsyncWebSocket {
    private:
        static constexpr usize READ_CHUNK = 16 * 1024;

        Reactor* _reactor; ///< The loop driving all I/O; not owned.
        Stream _stream; ///< The owned transport.
        Vector<byte> _inbound; ///< Bytes read but not yet decoded into frames.
        bool _closed = false; ///< Whether a close has been sent or received.

        /**
         * @brief A fresh 4-byte masking key for an outgoing client frame.
         * @throws WebSocketException if the CSPRNG fails.
         */
        [[nodiscard]]
        static Array<byte, 4> new_mask() {
            Array<byte, 4> key = {};
            if (RAND_bytes(reinterpret_cast<unsigned char*>(key.data()), 4) != 1) {
                throw WebSocketException("failed to generate frame mask");
            }
            return key;
        }

        /**
         * @brief Encodes a frame and writes it through the reactor.
         * @param opcode The frame opcode.
         * @param payload The unmasked payload.
         * @return A task that completes when the whole frame has been written.
         */
        [[nodiscard]]
        Reactor::Task<void> write_frame(Opcode opcode, Vector<byte> payload) {
            Frame frame = {
                .opcode = opcode,
                .fin = true,
                .payload = Ops::move(payload),
            };
            const Vector<byte> wire = FrameCodec::encode(frame, new_mask());
            co_await _reactor->send_all(_stream, Span<const byte>(wire.data(), wire.size()));
            co_return;
        }

        /**
         * @brief Reads one whole frame, awaiting the reactor as bytes are needed.
         * @return The next frame, or an empty Optional at end of stream.
         * @throws WebSocketException if the stream ends mid-frame or a frame is invalid.
         */
        [[nodiscard]]
        Reactor::Task<Optional<Frame>> read_frame() {
            while (true) {
                FrameCodec::DecodeResult result =
                    FrameCodec::decode(Span<const byte>(_inbound.data(), _inbound.size()));
                if (result.complete) {
                    _inbound.erase(
                        _inbound.begin(),
                        _inbound.begin() + static_cast<isize>(result.consumed)
                    );
                    co_return Optional<Frame>(Ops::move(result.frame));
                }

                Array<byte, READ_CHUNK> chunk{};
                const usize n = co_await _reactor->receive(_stream, Span<byte>(chunk.data(), chunk.size()));
                if (n == 0) {
                    if (_inbound.empty()) {
                        co_return nullopt; // clean end of stream between frames
                    }
                    throw WebSocketException("connection closed mid-frame");
                }
                _inbound.insert(_inbound.end(), chunk.data(), chunk.data() + n);
            }
        }

        /**
         * @brief Decodes a close frame's payload into a status code and reason.
         * @param payload The CLOSE frame payload.
         * @return The code (1005 if absent) and the reason text.
         */
        [[nodiscard]]
        static Pair<u16, StringView> parse_close(Span<const byte> payload) noexcept {
            if (payload.size() < 2) {
                return {u16{1005}, StringView{}}; // 1005: "no status code present"
            }
            const u16 code = static_cast<u16>(
                (static_cast<u16>(static_cast<u8>(payload[0])) << 8)
                | static_cast<u16>(static_cast<u8>(payload[1]))
            );
            const StringView reason(
                reinterpret_cast<const char*>(payload.data() + 2), payload.size() - 2
            );
            return {code, reason};
        }
    public:
        AsyncWebSocket() = DELETE_METHOD("An AsyncWebSocket is always connected; take one from AsyncWebSocketClient.");

        /**
         * @brief Adopts a connected, handshaked, non-blocking transport bound to @p reactor.
         * @param reactor The loop that will drive this connection.
         * @param stream The transport to take ownership of.
         * @param leftover Bytes already read past the handshake response (the first frames).
         */
        AsyncWebSocket(Reactor& reactor, Stream stream, Vector<byte> leftover = {}) noexcept:
            _reactor{&reactor}, _stream{Ops::move(stream)}, _inbound{Ops::move(leftover)} {}

        /**
         * @brief Reads and dispatches frames to @p listener until the connection closes.
         * @param listener The callbacks to deliver events to.
         * @return A task that completes when the peer closes or the stream ends.
         *
         * The heart of the async surface: drive it with
         * {@code reactor.run_until(socket.run(listener))}. It calls
         * {@link Listener::on_open} once, then loops reading frames — answering
         * pings with pongs, echoing a close, reassembling fragmented data
         * messages — and delivers each complete message or control event to the
         * listener. A protocol or transport failure is reported through
         * {@link Listener::on_error} and ends the loop rather than propagating,
         * so the single callback surface sees every outcome.
         */
        [[nodiscard]]
        Reactor::Task<void> run(Listener& listener) {
            listener.on_open();

            Vector<byte> assembled;
            Optional<MessageType> pending; // type of the message being reassembled

            try {
                while (true) {
                    Optional<Frame> maybe = co_await read_frame();
                    if (!maybe.has_value()) {
                        // Stream ended between frames without a close frame.
                        if (!_closed) {
                            listener.on_close(1006, "connection closed"); // 1006: abnormal
                            _closed = true;
                        }
                        co_return;
                    }
                    Frame frame = Ops::move(*maybe);

                    if (is_control_opcode(frame.opcode)) {
                        if (frame.opcode == Opcode::CLOSE) {
                            const auto [code, reason] = parse_close(
                                Span<const byte>(frame.payload.data(), frame.payload.size())
                            );
                            if (!_closed) {
                                co_await write_frame(Opcode::CLOSE, Ops::move(frame.payload));
                                _closed = true;
                            }
                            listener.on_close(code, reason);
                            co_return;
                        }
                        if (frame.opcode == Opcode::PING) {
                            Vector<byte> echo = frame.payload;
                            listener.on_ping(Span<const byte>(frame.payload.data(), frame.payload.size()));
                            co_await write_frame(Opcode::PONG, Ops::move(echo));
                        } else { // PONG
                            listener.on_pong(Span<const byte>(frame.payload.data(), frame.payload.size()));
                        }
                        continue;
                    }

                    // Data frame: establish or continue the message under assembly.
                    if (frame.opcode == Opcode::TEXT || frame.opcode == Opcode::BINARY) {
                        if (pending.has_value()) {
                            throw WebSocketException("a new data frame arrived before the previous message finished");
                        }
                        pending = (frame.opcode == Opcode::TEXT) ? MessageType::TEXT : MessageType::BINARY;
                        assembled.clear();
                    } else { // CONTINUATION
                        if (!pending.has_value()) {
                            throw WebSocketException("a continuation frame arrived with no message to continue");
                        }
                    }
                    assembled.insert(assembled.end(), frame.payload.begin(), frame.payload.end());

                    if (frame.fin) {
                        if (*pending == MessageType::TEXT) {
                            listener.on_text(
                                StringView(reinterpret_cast<const char*>(assembled.data()), assembled.size())
                            );
                        } else {
                            listener.on_binary(Span<const byte>(assembled.data(), assembled.size()));
                        }
                        pending = nullopt;
                    }
                }
            } catch (const Exception& e) {
                listener.on_error(e.what());
                co_return;
            }
        }

        /**
         * @brief Sends a text message.
         * @param text The UTF-8 payload.
         * @return A task that completes when the frame has been written.
         */
        [[nodiscard]]
        Reactor::Task<void> send_text(StringView text) {
            Vector<byte> payload(
                reinterpret_cast<const byte*>(text.data()),
                reinterpret_cast<const byte*>(text.data()) + text.size()
            );
            co_await write_frame(Opcode::TEXT, Ops::move(payload));
            co_return;
        }

        /**
         * @brief Sends a binary message.
         * @param data The payload.
         * @return A task that completes when the frame has been written.
         */
        [[nodiscard]]
        Reactor::Task<void> send_binary(Span<const byte> data) {
            Vector<byte> payload(data.begin(), data.end());
            co_await write_frame(Opcode::BINARY, Ops::move(payload));
            co_return;
        }

        /**
         * @brief Sends a ping.
         * @param payload The ping data (at most 125 bytes).
         * @return A task that completes when the frame has been written.
         */
        [[nodiscard]]
        Reactor::Task<void> send_ping(Span<const byte> payload = {}) {
            Vector<byte> data(payload.begin(), payload.end());
            co_await write_frame(Opcode::PING, Ops::move(data));
            co_return;
        }

        /**
         * @brief Sends a close frame and marks the connection closed locally.
         * @param code The close status code.
         * @param reason A short reason (at most 123 bytes).
         * @return A task that completes when the close has been written.
         */
        [[nodiscard]]
        Reactor::Task<void> send_close(CloseCode code = CloseCode::NORMAL, StringView reason = "") {
            Vector<byte> payload;
            const u16 value = static_cast<u16>(code);
            payload.push_back(static_cast<byte>((value >> 8) & 0xFFu));
            payload.push_back(static_cast<byte>(value & 0xFFu));
            const usize reason_len = Math::min(reason.size(), usize{123});
            for (usize i = 0; i < reason_len; ++i) {
                payload.push_back(static_cast<byte>(reason[i]));
            }
            co_await write_frame(Opcode::CLOSE, Ops::move(payload));
            _closed = true;
            co_return;
        }

        /**
         * @brief Whether a close has been sent or received.
         * @return true once the connection is closing or closed.
         */
        [[nodiscard]]
        bool is_closed() const noexcept {
            return _closed;
        }

        /**
         * @brief The underlying transport.
         * @return A reference to the owned stream.
         */
        [[nodiscard]]
        Stream& stream() noexcept {
            return _stream;
        }
    };

    /**
     * @class AsyncWebSocketClient
     * @brief Opens reactor-driven WebSocket connections, the async counterpart of {@link WebSocketClient}.
     *
     * The opening handshake is performed synchronously (blocking), exactly as
     * {@link WebSocketClient} does, because the handshake is a strict
     * request/response with no concurrency to gain from the reactor — and doing
     * it blocking sidesteps the TLS handshake-direction ambiguity the reactor's
     * fixed-interest senders would otherwise face. Once the 101 is verified, the
     * transport is switched to non-blocking and handed to an
     * {@link AsyncWebSocket} bound to @p reactor for the data phase.
     *
     * @code{.cpp}
     * Reactor reactor;
     * AsyncWebSocketClient client;
     * AsyncWebSocket<TlsStream> ws = client.connect_tls(reactor, Uri("wss://host/"));
     * MyListener listener;
     * reactor.run_until(ws.run(listener));
     * @endcode
     */
    class [[nodiscard]] AsyncWebSocketClient {
    private:
        WebSocketClient _sync; ///< Reuses the synchronous handshake machinery.
    public:
        /**
         * @brief Builds a client with a default TLS configuration.
         * @throws TlsException if the TLS context cannot be created.
         */
        THROWS(TlsException)
        AsyncWebSocketClient() = default;

        /**
         * @brief Opens a secure (wss) connection and binds it to @p reactor.
         * @param reactor The loop that will drive the connection.
         * @param uri A {@code wss://} URI.
         * @return A reactor-driven AsyncWebSocket over a verified TLS transport.
         * @throws WebSocketException, and transport/TLS exceptions, if the handshake fails.
         */
        [[nodiscard]]
        THROWS(WebSocketException, UnknownHostException, SocketException, ConnectException, TlsException, CertificateException)
        AsyncWebSocket<TlsStream> connect_tls(Reactor& reactor, const Uri& uri) {
            WebSocket<TlsStream> sync = _sync.connect_tls(uri);
            return adopt(reactor, Ops::move(sync));
        }

        /**
         * @brief Opens a plaintext (ws) connection and binds it to @p reactor.
         * @param reactor The loop that will drive the connection.
         * @param uri A {@code ws://} URI.
         * @return A reactor-driven AsyncWebSocket over a plaintext TCP transport.
         * @throws WebSocketException, and transport exceptions, if the handshake fails.
         */
        [[nodiscard]]
        THROWS(WebSocketException, UnknownHostException, SocketException, ConnectException)
        AsyncWebSocket<TcpStream> connect_plain(Reactor& reactor, const Uri& uri) {
            WebSocket<TcpStream> sync = _sync.connect_plain(uri);
            return adopt(reactor, Ops::move(sync));
        }
    private:
        /**
         * @brief Converts a handshaked synchronous WebSocket into a reactor-bound async one.
         * @tparam Stream The transport type.
         * @param reactor The loop to bind to.
         * @param sync The connected synchronous socket to take over.
         * @return The async socket, with its transport set non-blocking.
         *
         * The transport is switched to non-blocking here, after the blocking
         * handshake: every reactor operation relies on try_* answering "not yet"
         * with an empty Optional, which a blocking descriptor never does. Any
         * bytes the handshake read past the 101 response are carried over so the
         * first frame is not lost.
         */
        template <typename Stream>
        [[nodiscard]]
        static AsyncWebSocket<Stream> adopt(Reactor& reactor, WebSocket<Stream> sync) {
            sync.stream()
                .socket()
                .set_blocking(false);
            Vector<byte> leftover = sync.take_inbound();
            return AsyncWebSocket<Stream>(reactor, Ops::move(sync).into_stream(), Ops::move(leftover));
        }
    };
}
#endif

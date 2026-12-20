#pragma once

using stdx::collections::Vector;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::net::ws
 * @brief WebSocket (RFC 6455) client types in the shape of {@code java.net.http.WebSocket}.
 */
export namespace stdx::net::ws {
    /**
     * @enum MessageType
     * @brief Whether a received message is text or binary.
     */
    enum class MessageType : u8 {
        TEXT,   ///< A UTF-8 text message.
        BINARY, ///< A binary message.
    };

    /**
     * @struct Message
     * @brief One complete application message, reassembled from its fragments.
     *
     * The synchronous counterpart of the data delivered to
     * {@code java.net.http.WebSocket.Listener.onText}/{@code onBinary}: a whole
     * message, with fragmentation already resolved and control frames already
     * handled out of band.
     */
    struct Message {
        MessageType type = MessageType::TEXT; ///< Whether the payload is text or binary.
        Vector<byte> data; ///< The complete, reassembled payload.

        /**
         * @brief The payload as text.
         * @return A view over the payload bytes (no transcoding).
         */
        [[nodiscard]]
        StringView text() const noexcept {
            return StringView(reinterpret_cast<const char*>(data.data()), data.size());
        }
    };

    /**
     * @enum CloseCode
     * @brief The common RFC 6455 §7.4 close status codes.
     *
     * Not exhaustive — the wire carries a plain u16 and any registered code is
     * valid — but it names the ones a client commonly sends.
     */
    enum class CloseCode : u16 {
        NORMAL = 1000, ///< Normal closure; the purpose is fulfilled.
        GOING_AWAY = 1001, ///< An endpoint is going away (e.g. navigating off a page).
        PROTOCOL_ERROR = 1002, ///< A protocol error was detected.
        UNSUPPORTED = 1003, ///< The peer received data it cannot accept.
        INVALID_PAYLOAD = 1007, ///< A message's payload was not consistent with its type.
        POLICY_VIOLATION = 1008, ///< A message violated policy.
        MESSAGE_TOO_BIG = 1009, ///< A message was too big to process.
        INTERNAL_ERROR = 1011, ///< The server hit an unexpected condition.
    };

    /**
     * @class WebSocket
     * @brief A synchronous RFC 6455 client connection over a plaintext or TLS transport.
     *
     * Shaped after {@code java.net.http.WebSocket} — {@link send_text},
     * {@link send_binary}, {@link send_ping}, {@link send_close} — but blocking
     * rather than future-returning: {@link receive} waits for and returns the
     * next application message. The asynchronous, listener-and-{@code Task}
     * surface Java exposes layers onto this later, once the reactor-driven async
     * story lands; the frame codec and handshake it rests on are the same either
     * way.
     *
     * Control frames are handled inside {@link receive}: a ping is answered with
     * a pong automatically and a close is surfaced as end-of-stream, so a caller
     * loop sees only application messages. Fragmented data messages are
     * reassembled before being returned.
     *
     * One connection is not safe to use from two threads at once; a full-duplex
     * caller (sending while another thread receives) is the case the async layer
     * exists to serve without that hazard.
     *
     * @tparam Stream The underlying connected transport (TcpStream for {@code ws},
     * TlsStream for {@code wss}); any {@link stdx::net::ByteStream}.
     */
    template <typename Stream>
    class [[nodiscard]] WebSocket {
    private:
        static constexpr usize READ_CHUNK = 16 * 1024;

        Stream _stream; ///< The owned transport carrying framed bytes.
        Vector<byte> _inbound; ///< Bytes read but not yet consumed by the decoder.
        bool _closed = false; ///< Whether a close frame has been seen or sent.

        /**
         * @brief A fresh 4-byte masking key for an outgoing frame.
         * @return Four random bytes.
         * @throws WebSocketException if the CSPRNG fails.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        static Array<byte, 4> new_mask() {
            Array<byte, 4> key = {};
            if (RAND_bytes(reinterpret_cast<unsigned char*>(key.data()), 4) != 1) {
                throw WebSocketException("failed to generate frame mask");
            }
            return key;
        }

        /**
         * @brief Encodes and writes one frame to the transport.
         * @param opcode The frame opcode.
         * @param payload The unmasked payload.
         * @param fin Whether this is the final fragment.
         * @throws WebSocketException, and transport exceptions on write failure.
         */
        THROWS(WebSocketException)
        void write_frame(Opcode opcode, Span<const byte> payload, bool fin = true) {
            Frame frame = {
                .opcode = opcode,
                .fin = fin,
            };
            frame.payload.assign(payload.begin(), payload.end());
            const Vector<byte> wire = FrameCodec::encode(frame, new_mask());
            _stream.send_all(Span<const byte>(wire.data(), wire.size()));
        }

        /**
         * @brief Decodes the next frame, reading more bytes as needed.
         * @return The next whole frame.
         * @throws WebSocketException if the stream ends mid-frame or the frame is invalid.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        Frame read_frame() {
            while (true) {
                FrameCodec::DecodeResult result = FrameCodec::decode(Span<const byte>(_inbound.data(), _inbound.size()));
                if (result.complete) {
                    _inbound.erase(
                        _inbound.begin(),
                        _inbound.begin() + static_cast<isize>(result.consumed)
                    );
                    return Ops::move(result.frame);
                }
                Array<byte, READ_CHUNK> chunk = {};
                const usize n = _stream.receive(Span<byte>(chunk.data(), chunk.size()));
                if (n == 0) {
                    throw WebSocketException("connection closed mid-frame");
                }
                _inbound.insert(_inbound.end(), chunk.data(), chunk.data() + n);
            }
        }
    public:
        WebSocket() = DELETE_METHOD("A WebSocket is always connected; take one from WebSocketClient::connect().");

        /**
         * @brief Adopts an already-upgraded transport.
         * @param stream The connected, handshaked transport to take ownership of.
         *
         * Called by the client after a successful handshake; a caller does not
         * normally construct one directly.
         */
        explicit WebSocket(Stream stream) noexcept:
            _stream{Ops::move(stream)} {}

        /**
         * @brief Sends a text message in a single frame.
         * @param text The UTF-8 payload.
         * @throws WebSocketException on an encode or transport failure.
         */
        THROWS(WebSocketException)
        void send_text(StringView text) {
            write_frame(Opcode::TEXT,
                Span<const byte>(reinterpret_cast<const byte*>(text.data()), text.size()));
        }

        /**
         * @brief Sends a binary message in a single frame.
         * @param data The payload.
         * @throws WebSocketException on an encode or transport failure.
         */
        THROWS(WebSocketException)
        void send_binary(Span<const byte> data) {
            write_frame(Opcode::BINARY, data);
        }

        /**
         * @brief Sends a ping, optionally carrying application data.
         * @param data The ping payload (at most 125 bytes).
         * @throws WebSocketException if the payload is too long or the write fails.
         */
        THROWS(WebSocketException)
        void send_ping(Span<const byte> data = {}) {
            write_frame(Opcode::PING, data);
        }

        /**
         * @brief Sends a close frame with a status code and optional reason.
         * @param code The close status code.
         * @param reason A short UTF-8 reason (at most 123 bytes, to fit with the code).
         * @throws WebSocketException if the write fails.
         *
         * Marks the connection closed locally. The close payload is the 2-byte
         * big-endian code followed by the reason, per RFC 6455 §5.5.1.
         */
        THROWS(WebSocketException)
        void send_close(CloseCode code = CloseCode::NORMAL, StringView reason = "") {
            Vector<byte> payload;
            const u16 value = static_cast<u16>(code);
            payload.push_back(static_cast<byte>((value >> 8) & 0xFFu));
            payload.push_back(static_cast<byte>(value & 0xFFu));
            const usize reason_len = Math::min(reason.size(), 123uz);
            for (usize i = 0; i < reason_len; ++i) {
                payload.push_back(static_cast<byte>(reason[i]));
            }
            write_frame(Opcode::CLOSE, Span<const byte>(payload.data(), payload.size()));
            _closed = true;
        }

        /**
         * @brief Waits for and returns the next application message.
         * @return The next message, or an empty Optional if the peer has closed.
         * @throws WebSocketException on a protocol or transport failure.
         *
         * Handles control frames transparently: an incoming ping is answered with
         * a pong and the wait continues; an incoming close is acknowledged (a
         * close is echoed back) and reported as end-of-stream (an empty Optional).
         * Fragmented data messages are gathered across their CONTINUATION frames
         * and returned whole.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        Optional<Message> receive() {
            if (_closed) {
                return nullopt;
            }

            Vector<byte> assembled;
            Optional<MessageType> type; // set by the first data frame of the message

            while (true) {
                Frame frame = read_frame();

                if (is_control_opcode(frame.opcode)) {
                    if (frame.opcode == Opcode::CLOSE) {
                        // Echo the close (RFC 6455 §5.5.1) and report end-of-stream.
                        if (!_closed) {
                            write_frame(Opcode::CLOSE, Span<const byte>(frame.payload.data(), frame.payload.size()));
                            _closed = true;
                        }
                        return nullopt;
                    }
                    if (frame.opcode == Opcode::PING) {
                        write_frame(Opcode::PONG, Span<const byte>(frame.payload.data(), frame.payload.size()));
                    }
                    // A PONG is an unsolicited keepalive or a reply to our ping;
                    // nothing to do. In both cases, keep waiting for data.
                    continue;
                }

                // Data frame. The first fragment names the message type; a
                // CONTINUATION must not, and a new non-continuation mid-message
                // is a protocol error.
                if (frame.opcode == Opcode::TEXT || frame.opcode == Opcode::BINARY) {
                    if (type.has_value()) {
                        throw WebSocketException("a new data frame arrived before the previous message finished");
                    }
                    type = (frame.opcode == Opcode::TEXT) ? MessageType::TEXT : MessageType::BINARY;
                } else { // CONTINUATION
                    if (!type.has_value()) {
                        throw WebSocketException("a continuation frame arrived with no message to continue");
                    }
                }

                assembled.insert(assembled.end(), frame.payload.begin(), frame.payload.end());

                if (frame.fin) {
                    return Message {
                        .type = *type,
                        .data = Ops::move(assembled)
                    };
                }
            }
        }

        /**
         * @brief Whether the connection has been closed in either direction.
         * @return true once a close frame has been sent or received.
         */
        [[nodiscard]]
        bool is_closed() const noexcept {
            return _closed;
        }

        /**
         * @brief The underlying transport, for settings or the descriptor.
         * @return A reference to the owned stream.
         */
        [[nodiscard]]
        Stream& stream() noexcept {
            return _stream;
        }

        /**
         * @brief Seeds the inbound buffer with bytes already read off the transport.
         * @param data Bytes belonging to the frame stream, read before this owned the socket.
         *
         * The handshake reader may pull the server's first frame into the same
         * read as the 101 response; those bytes are handed here so the first
         * {@link receive} decodes them instead of blocking for data that already
         * arrived. Not part of normal use.
         */
        void prime(Span<const byte> data) {
            _inbound.insert(_inbound.end(), data.begin(), data.end());
        }

        /**
         * @brief Hands over any undecoded buffered bytes, clearing them from this socket.
         * @return The bytes read but not yet turned into frames.
         *
         * The companion to {@link prime}, used when transferring ownership of the
         * connection to an asynchronous driver: the leftover handshake/frame bytes
         * must move with the transport so the reader downstream sees them first.
         */
        [[nodiscard]]
        Vector<byte> take_inbound() {
            return Ops::move(_inbound);
        }

        /**
         * @brief Relinquishes the underlying transport, consuming this socket.
         * @return The owned stream.
         *
         * For handing a handshaked connection to an {@link AsyncWebSocket}. Call
         * {@link take_inbound} first if the buffered bytes are needed; after this
         * the socket is moved-from.
         */
        [[nodiscard]]
        Stream into_stream() && noexcept {
            return Ops::move(_stream);
        }
    };
}
#endif

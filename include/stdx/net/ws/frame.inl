#pragma once

using stdx::collections::Vector;

/**
 * @namespace stdx::net::ws
 * @brief WebSocket (RFC 6455) client types in the shape of {@code java.net.http.WebSocket}.
 */
export namespace stdx::net::ws {
    /**
     * @class WebSocketException
     * @brief A WebSocket protocol-level failure, distinct from a transport fault.
     * @extends ProtocolException
     *
     * A dropped connection surfaces as a {@code SocketException}/{@code TlsException};
     * this covers what the WebSocket layer itself rejects — a reserved opcode, a
     * frame that claims a length the peer never sends, a control frame that is
     * fragmented or oversized, a server frame that arrives masked.
     */
    class WebSocketException : public ProtocolException {
    public:
        using ProtocolException::ProtocolException;
    };

    /**
     * @enum Opcode
     * @brief The RFC 6455 frame opcodes.
     *
     * The data opcodes ({@code CONTINUATION}, {@code TEXT}, {@code BINARY}) carry
     * application payload; the control opcodes ({@code CLOSE}, {@code PING},
     * {@code PONG}) carry protocol signalling and are constrained — never
     * fragmented, payload at most 125 bytes.
     */
    enum class Opcode : u8 {
        CONTINUATION = 0x0, ///< A continuation of a fragmented data message.
        TEXT = 0x1, ///< The first (or only) fragment of a UTF-8 text message.
        BINARY = 0x2, ///< The first (or only) fragment of a binary message.
        CLOSE = 0x8, ///< A close frame, optionally carrying a status code and reason.
        PING = 0x9, ///< A ping; the peer must answer with a matching pong.
        PONG = 0xA, ///< A pong, answering a ping or sent unsolicited as a keepalive.
    };

    /**
     * @brief Whether @p opcode is a control opcode (CLOSE/PING/PONG).
     * @param opcode The opcode to classify.
     * @return true for control opcodes, false for data opcodes.
     */
    [[nodiscard]]
    inline bool is_control_opcode(Opcode opcode) noexcept {
        return (static_cast<u8>(opcode) & 0x08u) != 0;
    }

    /**
     * @struct Frame
     * @brief One decoded WebSocket frame: its header flags and unmasked payload.
     *
     * A decoder yields these; an encoder consumes the same fields. The payload is
     * always held unmasked — masking is a wire concern applied at encode time and
     * removed at decode time, never something the rest of the code sees.
     */
    struct Frame {
        Opcode opcode = Opcode::TEXT; ///< The frame's opcode.
        bool fin = true; ///< Whether this frame is the final fragment of its message.
        Vector<byte> payload; ///< The unmasked application payload.
    };

    /**
     * @class FrameCodec
     * @brief Pure RFC 6455 frame encoding and decoding, with no I/O.
     *
     * Everything here is byte manipulation over in-memory buffers: it neither
     * reads nor writes a socket, which is what lets the whole wire format be
     * tested offline. A {@code WebSocket} drives it by feeding received bytes to
     * {@link decode} and writing {@link encode}'s output to the transport.
     *
     * Masking follows the client rule: a client MUST mask every frame it sends
     * with a fresh 32-bit key (RFC 6455 §5.3), and a server MUST NOT mask, so
     * {@link encode} always masks and {@link decode} rejects a masked frame as a
     * server protocol error.
     */
    class FrameCodec {
    public:
        /// The largest payload a control frame may carry (RFC 6455 §5.5).
        static constexpr usize MAX_CONTROL_PAYLOAD = 125;

        /**
         * @brief Encodes @p frame into masked client wire bytes.
         * @param frame The frame to encode (payload given unmasked).
         * @param mask_key The 4-byte masking key, typically random per frame.
         * @return The complete wire frame: header, mask key, and masked payload.
         * @throws WebSocketException if a control frame is too long or fragmented.
         *
         * The length is written in the narrowest of RFC 6455's three forms (7-bit,
         * 16-bit, or 64-bit), each big-endian — the "network byte order the wire
         * formats here all share" that the IO layer's byte-order default exists to
         * respect.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        static Vector<byte> encode(const Frame& frame, const Array<byte, 4>& mask_key) {
            if (is_control_opcode(frame.opcode)) {
                if (!frame.fin) {
                    throw WebSocketException("a control frame cannot be fragmented");
                }
                if (frame.payload.size() > MAX_CONTROL_PAYLOAD) {
                    throw WebSocketException("a control frame payload cannot exceed 125 bytes");
                }
            }

            Vector<byte> out;
            const u8 fin_bit = frame.fin ? 0x80u : 0x00u;
            out.push_back(static_cast<byte>(fin_bit | static_cast<u8>(frame.opcode)));

            // Payload length, plus the always-set mask bit (0x80) in the same octet.
            const usize length = frame.payload.size();
            if (length <= 125) {
                out.push_back(static_cast<byte>(0x80u | static_cast<u8>(length)));
            } else if (length <= 0xFFFFu) {
                out.push_back(static_cast<byte>(0x80u | 126u));
                out.push_back(static_cast<byte>((length >> 8) & 0xFFu));
                out.push_back(static_cast<byte>(length & 0xFFu));
            } else {
                out.push_back(static_cast<byte>(0x80u | 127u));
                for (i32 shift = 56; shift >= 0; shift -= 8) {
                    out.push_back(static_cast<byte>((length >> shift) & 0xFFu));
                }
            }

            // Mask key, then payload XORed with the key cycled over its length.
            for (const byte key_byte : mask_key) {
                out.push_back(key_byte);
            }
            for (usize i = 0; i < length; ++i) {
                const u8 masked = static_cast<u8>(frame.payload[i]) ^ static_cast<u8>(mask_key[i % 4]);
                out.push_back(static_cast<byte>(masked));
            }
            return out;
        }

        /**
         * @struct DecodeResult
         * @brief The outcome of attempting to decode one frame from a buffer.
         */
        struct DecodeResult {
            bool complete = false; ///< Whether a whole frame was available and decoded.
            Frame frame; ///< The decoded frame; meaningful only when complete.
            usize consumed = 0; ///< How many bytes of the input the frame occupied.
        };

        /**
         * @brief Attempts to decode one frame from the front of @p data.
         * @param data The bytes received so far (may hold a partial or trailing frame).
         * @return A result that is either "need more bytes" or a decoded frame plus its size.
         * @throws WebSocketException if the frame violates the protocol.
         *
         * Returns {@code complete == false} and consumes nothing when @p data does
         * not yet hold a whole frame, so a reader can simply append more and call
         * again. A server frame must not be masked; one that is, is a protocol
         * error, as is a reserved opcode or an over-long/fragmented control frame.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        static DecodeResult decode(Span<const byte> data) {
            if (data.size() < 2) {
                return DecodeResult{}; // need at least the two header bytes
            }

            const u8 b0 = static_cast<u8>(data[0]);
            const u8 b1 = static_cast<u8>(data[1]);

            const bool fin = (b0 & 0x80u) != 0;
            if ((b0 & 0x70u) != 0) {
                // RSV1-3 must be zero unless an extension negotiated them; none is.
                throw WebSocketException("reserved frame bits are set");
            }
            const Opcode opcode = parse_opcode(b0 & 0x0Fu);

            const bool masked = (b1 & 0x80u) != 0;
            if (masked) {
                throw WebSocketException("a server frame must not be masked");
            }

            // Resolve the payload length across its three encodings.
            usize cursor = 2;
            usize length = static_cast<usize>(b1 & 0x7Fu);
            if (length == 126) {
                if (data.size() < cursor + 2) {
                    return DecodeResult{};
                }
                length = (static_cast<usize>(static_cast<u8>(data[cursor])) << 8)
                       | static_cast<usize>(static_cast<u8>(data[cursor + 1]));
                cursor += 2;
            } else if (length == 127) {
                if (data.size() < cursor + 8) {
                    return DecodeResult{};
                }
                length = 0;
                for (usize i = 0; i < 8; ++i) {
                    length = (length << 8) | static_cast<usize>(static_cast<u8>(data[cursor + i]));
                }
                cursor += 8;
            }

            if (is_control_opcode(opcode)) {
                if (!fin) {
                    throw WebSocketException("a control frame cannot be fragmented");
                }
                if (length > MAX_CONTROL_PAYLOAD) {
                    throw WebSocketException("a control frame payload cannot exceed 125 bytes");
                }
            }

            if (data.size() < cursor + length) {
                return DecodeResult{}; // payload not fully arrived yet
            }

            Frame frame;
            frame.opcode = opcode;
            frame.fin = fin;
            frame.payload.assign(
                data.begin() + static_cast<isize>(cursor),
                data.begin() + static_cast<isize>(cursor + length));

            return DecodeResult{.complete = true, .frame = Ops::move(frame), .consumed = cursor + length};
        }
    private:
        /**
         * @brief Validates and converts a 4-bit opcode value.
         * @param value The low nibble of the first frame byte.
         * @return The opcode.
         * @throws WebSocketException if the opcode is reserved.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        static Opcode parse_opcode(u8 value) {
            switch (value) {
                case 0x0: return Opcode::CONTINUATION;
                case 0x1: return Opcode::TEXT;
                case 0x2: return Opcode::BINARY;
                case 0x8: return Opcode::CLOSE;
                case 0x9: return Opcode::PING;
                case 0xA: return Opcode::PONG;
                default:
                    throw WebSocketException(Ops::fmt("reserved WebSocket opcode: {}", value));
            }
        }
    };
}

#include <version>

import stdx;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
using stdx::collections::Vector;
using stdx::net::ws::CloseCode;
using stdx::net::ws::Frame;
using stdx::net::ws::FrameCodec;
using stdx::net::ws::Handshake;
using stdx::net::ws::Message;
using stdx::net::ws::MessageType;
using stdx::net::ws::Opcode;
using stdx::net::ws::WebSocket;
using stdx::net::ws::WebSocketException;

using namespace stdx::test;

/**
 * @brief An in-memory ByteStream for driving a WebSocket offline.
 *
 * Serves canned server->client bytes from receive() and records everything the
 * WebSocket sends, so the frame codec, control-frame handling, and message
 * reassembly can be exercised with no socket.
 */
class MemoryStream {
public:
    static constexpr bool IS_BYTE_STREAM = true;
private:
    Vector<byte> _inbound;
    usize _read = 0;
    Vector<byte> _outbound;
public:
    MemoryStream() = default;

    void queue(Span<const byte> bytes) {
        _inbound.insert(_inbound.end(), bytes.begin(), bytes.end());
    }

    Optional<usize> try_receive(Span<byte> buffer) {
        const usize n = Math::min(buffer.size(), _inbound.size() - _read);
        for (usize i = 0; i < n; ++i) {
            buffer[i] = _inbound[_read + i];
        }
        _read += n;
        return n;
    }

    usize receive(Span<byte> buffer) {
        return *try_receive(buffer);
    }

    Optional<usize> try_send(Span<const byte> buffer) {
        _outbound.insert(_outbound.end(), buffer.begin(), buffer.end());
        return buffer.size();
    }

    usize send(Span<const byte> buffer) {
        return *try_send(buffer);
    }

    void send_all(Span<const byte> buffer) {
        static_cast<void>(try_send(buffer));
    }

    [[nodiscard]]
    Span<const byte> written() const noexcept {
        return Span<const byte>(_outbound.data(), _outbound.size());
    }
};

[[nodiscard]]
static Vector<byte> bytes_of(StringView s) {
    return Vector<byte>(
        reinterpret_cast<const byte*>(s.data()),
        reinterpret_cast<const byte*>(s.data()) + s.size()
    );
}

/**
 * @brief Builds an unmasked server frame for feeding a WebSocket under test.
 */
[[nodiscard]]
static Vector<byte> server_frame(Opcode opcode, Span<const byte> payload, bool fin = true) {
    Vector<byte> out;
    out.push_back(static_cast<byte>((fin ? 0x80u : 0x00u) | static_cast<u8>(opcode)));
    const usize len = payload.size();
    if (len <= 125) {
        out.push_back(static_cast<byte>(len)); // mask bit clear: a server frame
    } else if (len <= 0xFFFFu) {
        out.push_back(static_cast<byte>(126));
        out.push_back(static_cast<byte>((len >> 8) & 0xFFu));
        out.push_back(static_cast<byte>(len & 0xFFu));
    } else {
        out.push_back(static_cast<byte>(127));
        for (i32 shift = 56; shift >= 0; shift -= 8) {
            out.push_back(static_cast<byte>((len >> shift) & 0xFFu));
        }
    }
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

/**
 * @brief base64 and the Sec-WebSocket-Accept derivation against the RFC 6455 vector.
 */
void test_ws_handshake_accept() {
    // RFC 6455 section 1.3 worked example.
    const String accept = Handshake::compute_accept("dGhlIHNhbXBsZSBub25jZQ==");
    expect_eq(accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="s, "RFC 6455 Sec-WebSocket-Accept example");

    expect(Handshake::verify_accept("dGhlIHNhbXBsZSBub25jZQ==", "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="),
        "verify_accept agrees with the known value");
    expect(!Handshake::verify_accept("dGhlIHNhbXBsZSBub25jZQ==", "wrong"), "verify_accept rejects a wrong value");

    // base64 of known inputs (RFC 4648 vectors).
    expect_eq(Handshake::base64_encode(bytes_of("")), ""s, "base64 of empty");
    expect_eq(Handshake::base64_encode(bytes_of("f")), "Zg=="s, "base64 one byte pads with ==");
    expect_eq(Handshake::base64_encode(bytes_of("fo")), "Zm8="s, "base64 two bytes pads with =");
    expect_eq(Handshake::base64_encode(bytes_of("foo")), "Zm9v"s, "base64 three bytes, no pad");
    expect_eq(Handshake::base64_encode(bytes_of("foobar")), "Zm9vYmFy"s, "base64 six bytes");
}

/**
 * @brief Client frames are masked, and masking round-trips back to the payload.
 */
void test_ws_encode_masks() {
    Frame frame = {
        .opcode = Opcode::TEXT,
        .fin = true,
        .payload = bytes_of("Hello"),
    };

    const Array<byte, 4> key = {byte{0x37}, byte{0xFA}, byte{0x21}, byte{0x3D}};
    const Vector<byte> wire = FrameCodec::encode(frame, key);

    // 0x81 = FIN + TEXT; 0x85 = mask bit + length 5.
    expect_eq(static_cast<u8>(wire[0]), 0x81u, "first byte is FIN|TEXT");
    expect_eq(static_cast<u8>(wire[1]), 0x85u, "second byte is MASK|len=5");
    expect_eq(wire.size(), 2uz + 4uz + 5uz, "header + mask key + payload");

    // Unmask the payload and confirm it is the original text.
    String recovered;
    for (usize i = 0; i < 5; ++i) {
        recovered += static_cast<char>(static_cast<u8>(wire[6 + i]) ^ static_cast<u8>(key[i % 4]));
    }
    expect_eq(recovered, "Hello"s, "masked payload unmasks to the original");
}

/**
 * @brief The three length encodings are chosen by payload size.
 */
void test_ws_length_encodings() {
    const Array<byte, 4> key = {byte{0}, byte{0}, byte{0}, byte{0}};

    Frame small; small.payload = bytes_of(String(125, 'a'));
    expect_eq(static_cast<u8>(FrameCodec::encode(small, key)[1]) & 0x7Fu, 125u, "125 bytes uses the 7-bit length");

    Frame medium; medium.payload = bytes_of(String(126, 'a'));
    expect_eq(static_cast<u8>(FrameCodec::encode(medium, key)[1]) & 0x7Fu, 126u, "126 bytes switches to the 16-bit length");

    Frame large; large.payload = bytes_of(String(70000, 'a'));
    expect_eq(static_cast<u8>(FrameCodec::encode(large, key)[1]) & 0x7Fu, 127u, "70000 bytes switches to the 64-bit length");
}

/**
 * @brief decode() round-trips a server frame and reports bytes consumed.
 */
void test_ws_decode_roundtrip() {
    const Vector<byte> wire = server_frame(Opcode::BINARY, bytes_of("payload"));
    const FrameCodec::DecodeResult result = FrameCodec::decode(Span<const byte>(wire.data(), wire.size()));

    expect(result.complete, "a whole server frame decodes");
    expect(result.frame.opcode == Opcode::BINARY, "opcode preserved");
    expect(result.frame.fin, "fin preserved");
    expect_eq(result.consumed, wire.size(), "consumed the whole frame");
    expect_eq(
        StringView(reinterpret_cast<const char*>(result.frame.payload.data()), result.frame.payload.size()),
        "payload"sv, "payload preserved"
    );
}

/**
 * @brief decode() asks for more bytes rather than failing on a partial frame.
 */
void test_ws_decode_partial() {
    const Vector<byte> wire = server_frame(Opcode::TEXT, bytes_of("incomplete"));
    // Feed everything but the last two payload bytes.
    const FrameCodec::DecodeResult result = FrameCodec::decode(Span<const byte>(wire.data(), wire.size() - 2));
    expect(!result.complete, "a partial frame is not complete");
    expect_eq(result.consumed, 0uz, "a partial frame consumes nothing");
}

/**
 * @brief Protocol violations are rejected.
 */
void test_ws_decode_rejects() {
    // A masked server frame: byte[1] has the mask bit set.
    Vector<byte> masked = server_frame(Opcode::TEXT, bytes_of("x"));
    masked[1] = static_cast<byte>(static_cast<u8>(masked[1]) | 0x80u);
    expect_throws<WebSocketException>(
        [&] -> void { static_cast<void>(FrameCodec::decode(Span<const byte>(masked.data(), masked.size()))); },
        "a masked server frame is rejected"
    );

    // A fragmented control frame (CLOSE with fin=false).
    Vector<byte> frag_ctrl = server_frame(Opcode::CLOSE, bytes_of(""), false);
    expect_throws<WebSocketException>(
        [&] -> void { static_cast<void>(FrameCodec::decode(Span<const byte>(frag_ctrl.data(), frag_ctrl.size()))); },
        "a fragmented control frame is rejected"
    );
}

/**
 * @brief WebSocket::receive reassembles a fragmented text message.
 */
void test_ws_receive_fragmented() {
    MemoryStream stream;
    stream.queue(Span<const byte>(server_frame(Opcode::TEXT, bytes_of("Hel"), false)));
    stream.queue(Span<const byte>(server_frame(Opcode::CONTINUATION, bytes_of("lo wor"), false)));
    stream.queue(Span<const byte>(server_frame(Opcode::CONTINUATION, bytes_of("ld"), true)));

    WebSocket<MemoryStream> ws(Ops::move(stream));
    const Optional<Message> message = ws.receive();
    expect(message.has_value(), "a fragmented message is delivered");
    expect(message->type == MessageType::TEXT, "message type is text");
    expect_eq(message->text(), "Hello world"sv, "fragments are reassembled in order");
}

/**
 * @brief A ping is answered with a pong, then the data message is delivered.
 */
void test_ws_receive_handles_ping() {
    MemoryStream stream;
    stream.queue(Span<const byte>(server_frame(Opcode::PING, bytes_of("hi"))));
    stream.queue(Span<const byte>(server_frame(Opcode::TEXT, bytes_of("after ping"))));

    WebSocket<MemoryStream> ws(Ops::move(stream));
    const Optional<Message> message = ws.receive();
    expect(message.has_value(), "the data message after a ping is delivered");
    expect_eq(message->text(), "after ping"sv, "ping is handled transparently");

    // The WebSocket must have sent a masked PONG carrying the ping payload.
    const Span<const byte> sent = ws.stream().written();
    expect(sent.size() >= 2, "a pong was written");
    expect_eq(static_cast<u8>(sent[0]), 0x8Au, "the reply is a PONG frame (FIN|0xA)");
    expect_eq(static_cast<u8>(sent[1]) & 0x80u, 0x80u, "the client pong is masked");
}

/**
 * @brief A close frame surfaces as end-of-stream and is echoed.
 */
void test_ws_receive_close() {
    MemoryStream stream;
    stream.queue(Span<const byte>(server_frame(Opcode::CLOSE, bytes_of(""))));

    WebSocket<MemoryStream> ws(Ops::move(stream));
    const Optional<Message> message = ws.receive();
    expect(!message.has_value(), "a close frame is reported as end-of-stream");
    expect(ws.is_closed(), "the socket is marked closed");

    const Span<const byte> sent = ws.stream().written();
    expect(sent.size() >= 2, "a close was echoed");
    expect_eq(static_cast<u8>(sent[0]), 0x88u, "the echo is a CLOSE frame (FIN|0x8)");
}

/**
 * @brief send_text writes a masked text frame carrying the payload.
 */
void test_ws_send_text() {
    MemoryStream stream;
    WebSocket<MemoryStream> ws(Ops::move(stream));
    ws.send_text("hi");

    const Span<const byte> sent = ws.stream().written();
    expect_eq(static_cast<u8>(sent[0]), 0x81u, "a text frame (FIN|TEXT)");
    expect_eq(static_cast<u8>(sent[1]), 0x82u, "masked, length 2");
    expect_eq(sent.size(), 2uz + 4uz + 2uz, "header + mask + payload");
}
#endif

int main(int argc, char* argv[]) {
    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    return run(argc, argv, {
        {"WebSocket.handshake_accept", test_ws_handshake_accept},
        {"WebSocket.encode_masks", test_ws_encode_masks},
        {"WebSocket.length_encodings", test_ws_length_encodings},
        {"WebSocket.decode_roundtrip", test_ws_decode_roundtrip},
        {"WebSocket.decode_partial", test_ws_decode_partial},
        {"WebSocket.decode_rejects", test_ws_decode_rejects},
        {"WebSocket.receive_fragmented", test_ws_receive_fragmented},
        {"WebSocket.receive_handles_ping", test_ws_receive_handles_ping},
        {"WebSocket.receive_close", test_ws_receive_close},
        {"WebSocket.send_text", test_ws_send_text},
    });
    #else
    System::out.println("[test] Test disabled (enable with STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY).");
    return System::EXIT_SUCCESS;
    #endif
}

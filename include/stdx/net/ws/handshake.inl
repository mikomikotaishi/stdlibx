#pragma once

using stdx::collections::Vector;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::net::ws
 * @brief WebSocket (RFC 6455) client types in the shape of {@code java.net.http.WebSocket}.
 */
export namespace stdx::net::ws {
    /**
     * @class Handshake
     * @brief The RFC 6455 opening handshake: the client key and the accept check.
     *
     * A WebSocket connection begins as an HTTP/1.1 GET carrying
     * {@code Upgrade: websocket} and a random {@code Sec-WebSocket-Key}; the
     * server answers {@code 101 Switching Protocols} with a
     * {@code Sec-WebSocket-Accept} derived from that key. This computes both
     * sides of that exchange.
     *
     * The derivation uses SHA-1, which is cryptographically broken — but it is
     * safe here precisely because it is not used for security: RFC 6455 fixes it
     * as a handshake token whose only job is to prove the server understood the
     * upgrade, not to protect anything. It must not be "upgraded" to a stronger
     * hash; the value is defined by the spec. SHA-1 and base64 are computed via
     * OpenSSL directly (already linked for TLS) rather than pulled from
     * stdx::crypto, which lives in a different module partition.
     */
    class Handshake {
    public:
        /// The fixed GUID RFC 6455 §4.2.2 appends to the client key before hashing.
        static constexpr StringView MAGIC_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

        /**
         * @brief Generates a fresh, base64-encoded {@code Sec-WebSocket-Key}.
         * @return 16 random bytes encoded as base64 (a 24-character string).
         * @throws WebSocketException if the CSPRNG fails.
         *
         * The key is a nonce, not a secret: it only has to be unpredictable
         * enough that a cached or proxied response cannot be mistaken for a live
         * handshake, which 16 random bytes satisfy.
         */
        [[nodiscard]]
        THROWS(WebSocketException)
        static String generate_key() {
            Array<byte, 16> raw = {};
            if (RAND_bytes(reinterpret_cast<unsigned char*>(raw.data()), static_cast<i32>(raw.size())) != 1) {
                throw WebSocketException("failed to generate Sec-WebSocket-Key");
            }
            return base64_encode(Span<const byte>(raw.data(), raw.size()));
        }

        /**
         * @brief Computes the {@code Sec-WebSocket-Accept} a server must return for @p client_key.
         * @param client_key The value sent in {@code Sec-WebSocket-Key}.
         * @return base64(SHA-1(client_key + MAGIC_GUID)).
         *
         * This is the client's expectation; comparing it to the header the server
         * actually sent is how {@link verify_accept} confirms the peer is a real
         * WebSocket endpoint and not something that echoed a 101 by accident.
         */
        [[nodiscard]]
        static String compute_accept(StringView client_key) {
            String combined(client_key);
            combined += MAGIC_GUID;

            Array<byte, 20> digest = {}; // SHA-1 is 160 bits
            unsigned int digest_len = 0;
            EVP_Digest(
                combined.data(),
                combined.size(),
                reinterpret_cast<unsigned char*>(digest.data()),
                &digest_len,
                EVP_sha1(),
                nullptr
            );

            return base64_encode(Span<const byte>(digest.data(), static_cast<usize>(digest_len)));
        }

        /**
         * @brief Whether @p server_accept matches what @p client_key requires.
         * @param client_key The key the client sent.
         * @param server_accept The {@code Sec-WebSocket-Accept} the server returned.
         * @return true if they match.
         */
        [[nodiscard]]
        static bool verify_accept(StringView client_key, StringView server_accept) {
            return compute_accept(client_key) == server_accept;
        }

        /**
         * @brief Standard base64 of @p data (RFC 4648, with padding, no newlines).
         * @param data The bytes to encode.
         * @return The base64 text.
         *
         * Exposed because the handshake needs it and nothing else in the library
         * provides it yet; kept here rather than promoted to a general utility
         * until there is a second caller.
         */
        [[nodiscard]]
        static String base64_encode(Span<const byte> data) {
            static constexpr StringView ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            String out;
            out.reserve(((data.size() + 2) / 3) * 4);

            usize i = 0;
            while (i + 3 <= data.size()) {
                const u32 triple = (static_cast<u32>(static_cast<u8>(data[i])) << 16)
                    | (static_cast<u32>(static_cast<u8>(data[i + 1])) << 8)
                    | static_cast<u32>(static_cast<u8>(data[i + 2]));
                out += ALPHABET[(triple >> 18) & 0x3Fu];
                out += ALPHABET[(triple >> 12) & 0x3Fu];
                out += ALPHABET[(triple >> 6) & 0x3Fu];
                out += ALPHABET[triple & 0x3Fu];
                i += 3;
            }

            // Tail: 1 or 2 leftover bytes, padded with '=' to a 4-char group.
            const usize remaining = data.size() - i;
            if (remaining == 1) {
                const u32 triple = static_cast<u32>(static_cast<u8>(data[i])) << 16;
                out += ALPHABET[(triple >> 18) & 0x3Fu];
                out += ALPHABET[(triple >> 12) & 0x3Fu];
                out += '=';
                out += '=';
            } else if (remaining == 2) {
                const u32 triple = (static_cast<u32>(static_cast<u8>(data[i])) << 16)
                    | (static_cast<u32>(static_cast<u8>(data[i + 1])) << 8);
                out += ALPHABET[(triple >> 18) & 0x3Fu];
                out += ALPHABET[(triple >> 12) & 0x3Fu];
                out += ALPHABET[(triple >> 6) & 0x3Fu];
                out += '=';
            }
            return out;
        }
    };
}
#endif

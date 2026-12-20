#pragma once

using stdx::collections::Vector;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::net::ws
 * @brief WebSocket (RFC 6455) client types in the shape of {@code java.net.http.WebSocket}.
 */
export namespace stdx::net::ws {
    /**
     * @class WebSocketClient
     * @brief Opens RFC 6455 connections, the way {@code HttpClient.newWebSocketBuilder} does.
     *
     * The entry point to WebSocket, mirroring how {@code java.net.http} roots its
     * WebSocket support in the HTTP client: a connection begins as an HTTP/1.1
     * GET with upgrade headers, so this performs that exchange over the same
     * transports the {@link stdx::net::http::HttpClient} uses — a
     * {@link TcpStream} for {@code ws}, a verified {@link TlsStream} for
     * {@code wss} — and hands back a connected {@link WebSocket} on success.
     *
     * Synchronous, like the rest of this core: {@link connect} blocks through the
     * handshake and returns a ready connection. Because {@code wss} yields a
     * {@link TlsStream} and {@code ws} a {@link TcpStream}, the returned type
     * differs by scheme; {@link connect_tls} and {@link connect_plain} name the
     * two concretely for callers that want a fixed type.
     */
    class [[nodiscard]] WebSocketClient {
    private:
        static constexpr usize READ_CHUNK = 16 * 1024;

        TlsContext _tls; ///< Shared TLS configuration for wss connections.

        [[nodiscard]]
        static u16 port_for(const Uri& uri) noexcept {
            if (const Optional<u16> explicit_port = uri.port()) {
                return *explicit_port;
            }
            return uri.scheme() == "wss" ? u16{443} : u16{80};
        }

        [[nodiscard]]
        static String request_target(const Uri& uri) {
            String target(uri.path().empty() ? "/"sv : uri.path());
            if (const Optional<StringView> query = uri.query()) {
                target += '?';
                target += *query;
            }
            return target;
        }

        /**
         * @brief Builds the HTTP/1.1 upgrade request bytes for @p uri.
         * @param uri The ws/wss target.
         * @param key The generated Sec-WebSocket-Key.
         * @return The request to write before reading the 101 response.
         */
        [[nodiscard]]
        static Vector<byte> upgrade_request(const Uri& uri, StringView key) {
            String head;
            head += Ops::fmt(
                "GET {} HTTP/1.1\r\n"
                "Host: {}",
                request_target(uri), uri.host()
            );
            if (const Optional<u16> explicit_port = uri.port()) {
                head += Ops::fmt(":{}", *explicit_port);
            }
            head += Ops::fmt(
                "\r\n"
                "Upgrade: websocket\r\n"
                "Connection: Upgrade\r\n"
                "Sec-WebSocket-Key: {}\r\n"
                "Sec-WebSocket-Version: 13\r\n"
                "\r\n",
                key
            );
            return Vector<byte>(
                reinterpret_cast<const byte*>(head.data()),
                reinterpret_cast<const byte*>(head.data()) + head.size()
            );
        }

        /**
         * @brief Drives the handshake on @p stream, verifying the 101 response.
         * @tparam Stream The connected transport.
         * @param stream The transport to upgrade.
         * @param uri The target URI.
         * @param leftover Receives any bytes read past the response head (the first frames).
         * @throws WebSocketException if the server does not complete the upgrade.
         */
        template <typename Stream>
        THROWS(WebSocketException)
        void perform_handshake(Stream& stream, const Uri& uri, Vector<byte>& leftover) {
            const String key = Handshake::generate_key();
            const Vector<byte> request = upgrade_request(uri, key);
            stream.send_all(Span<const byte>(request.data(), request.size()));

            // Read until the end of the response headers (CRLFCRLF). Anything
            // past that terminator is the start of the frame stream and is handed
            // back so no bytes are lost.
            Vector<byte> buffer;
            usize header_end = 0;
            while (true) {
                if (const Optional<usize> at = find_header_terminator(buffer)) {
                    header_end = *at;
                    break;
                }
                Array<byte, READ_CHUNK> chunk{};
                const usize n = stream.receive(Span<byte>(chunk.data(), chunk.size()));
                if (n == 0) {
                    throw WebSocketException("connection closed during WebSocket handshake");
                }
                buffer.insert(buffer.end(), chunk.data(), chunk.data() + n);
            }

            verify_response(
                StringView(reinterpret_cast<const char*>(buffer.data()), header_end), key);

            leftover.assign(
                buffer.begin() + static_cast<isize>(header_end), buffer.end());
        }

        /**
         * @brief Checks the handshake response head: 101, Upgrade, and the accept token.
         * @param head The response bytes up to and including CRLFCRLF.
         * @param key The client key, to recompute the expected accept value.
         * @throws WebSocketException if any required part is wrong or missing.
         */
        THROWS(WebSocketException)
        static void verify_response(StringView head, StringView key) {
            const usize line_end = head.find("\r\n");
            const StringView status_line = head.substr(0, line_end);
            // "HTTP/1.1 101 Switching Protocols"
            if (!status_line.contains("101")) {
                throw WebSocketException(Ops::fmt("server refused the upgrade: {}", status_line));
            }

            if (!header_has_token(head, "Upgrade", "websocket")) {
                throw WebSocketException("handshake response missing 'Upgrade: websocket'");
            }
            if (!header_has_token(head, "Connection", "Upgrade")) {
                throw WebSocketException("handshake response missing 'Connection: Upgrade'");
            }

            const Optional<StringView> accept = header_value(head, "Sec-WebSocket-Accept");
            if (!accept.has_value()) {
                throw WebSocketException("handshake response missing Sec-WebSocket-Accept");
            }
            if (!Handshake::verify_accept(key, *accept)) {
                throw WebSocketException("Sec-WebSocket-Accept did not match the key sent");
            }
        }

        [[nodiscard]]
        static Optional<usize> find_header_terminator(const Vector<byte>& buffer) noexcept {
            if (buffer.size() < 4) {
                return nullopt;
            }
            for (usize i = 0; i + 3 < buffer.size(); ++i) {
                if (static_cast<char>(buffer[i]) == '\r' && static_cast<char>(buffer[i + 1]) == '\n'
                    && static_cast<char>(buffer[i + 2]) == '\r' && static_cast<char>(buffer[i + 3]) == '\n') {
                    return i + 4;
                }
            }
            return nullopt;
        }

        /**
         * @brief The value of header @p name in @p head, trimmed, if present.
         */
        [[nodiscard]]
        static Optional<StringView> header_value(StringView head, StringView name) noexcept {
            usize pos = head.find("\r\n");
            if (pos == StringView::npos) {
                return nullopt;
            }
            pos += 2; // skip the status line
            while (pos < head.size()) {
                const usize eol = head.find("\r\n", pos);
                if (eol == StringView::npos || eol == pos) {
                    break;
                }
                const StringView field = head.substr(pos, eol - pos);
                const usize colon = field.find(':');
                if (colon != StringView::npos && name_equal(trim(field.substr(0, colon)), name)) {
                    return trim(field.substr(colon + 1));
                }
                pos = eol + 2;
            }
            return nullopt;
        }

        /**
         * @brief Whether header @p name carries @p token (case-insensitive).
         */
        [[nodiscard]]
        static bool header_has_token(StringView head, StringView name, StringView token) noexcept {
            const Optional<StringView> value = header_value(head, name);
            if (!value.has_value()) {
                return false;
            }
            return name_equal(trim(*value), token);
        }

        [[nodiscard]]
        static StringView trim(StringView s) noexcept {
            usize begin = 0;
            usize end = s.size();
            while (begin < end && (s[begin] == ' ' || s[begin] == '\t')) { ++begin; }
            while (end > begin && (s[end - 1] == ' ' || s[end - 1] == '\t')) { --end; }
            return s.substr(begin, end - begin);
        }

        [[nodiscard]]
        static bool name_equal(StringView a, StringView b) noexcept {
            if (a.size() != b.size()) {
                return false;
            }
            for (usize i = 0; i < a.size(); ++i) {
                char ca = a[i];
                char cb = b[i];
                if (ca >= 'A' && ca <= 'Z') { ca = static_cast<char>(ca + 32); }
                if (cb >= 'A' && cb <= 'Z') { cb = static_cast<char>(cb + 32); }
                if (ca != cb) {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]]
        THROWS(WebSocketException, UnknownHostException)
        static Endpoint resolve(const Uri& uri) {
            const Resolver resolver;
            const Optional<Endpoint> endpoint = resolver.resolve_one(uri.host(), port_for(uri));
            if (!endpoint.has_value()) {
                throw UnknownHostException(Ops::fmt("could not resolve {}", uri.host()));
            }
            return *endpoint;
        }
    public:
        /**
         * @brief Builds a client with a default TLS configuration.
         * @throws TlsException if the TLS context cannot be created.
         */
        THROWS(TlsException)
        WebSocketClient():
            _tls{TlsContext::client()} {}

        /**
         * @brief Opens a secure (wss) WebSocket connection.
         * @param uri A {@code wss://} URI.
         * @return The connected WebSocket over a verified TLS transport.
         * @throws WebSocketException if the scheme is wrong or the handshake fails.
         * @throws transport and resolver exceptions as the TLS/TCP layers raise them.
         */
        [[nodiscard]]
        THROWS(WebSocketException, UnknownHostException, SocketException, ConnectException, TlsException, CertificateException)
        WebSocket<TlsStream> connect_tls(const Uri& uri) {
            if (uri.scheme() != "wss") {
                throw WebSocketException(Ops::fmt("connect_tls requires a wss URI, got: {}", uri.scheme()));
            }
            TlsStream stream = TlsStream::connect(resolve(uri), uri.host(), _tls);
            Vector<byte> leftover;
            perform_handshake(stream, uri, leftover);
            return feed_leftover(WebSocket<TlsStream>(Ops::move(stream)), leftover);
        }

        /**
         * @brief Opens a plaintext (ws) WebSocket connection.
         * @param uri A {@code ws://} URI.
         * @return The connected WebSocket over a plaintext TCP transport.
         * @throws WebSocketException if the scheme is wrong or the handshake fails.
         */
        [[nodiscard]]
        THROWS(WebSocketException, UnknownHostException, SocketException, ConnectException)
        WebSocket<TcpStream> connect_plain(const Uri& uri) {
            if (uri.scheme() != "ws") {
                throw WebSocketException(Ops::fmt("connect_plain requires a ws URI, got: {}", uri.scheme()));
            }
            TcpStream stream = TcpStream::connect(resolve(uri));
            Vector<byte> leftover;
            perform_handshake(stream, uri, leftover);
            return feed_leftover(WebSocket<TcpStream>(Ops::move(stream)), leftover);
        }
    private:
        /**
         * @brief Pushes any post-handshake bytes back into the socket's read buffer.
         * @tparam S The WebSocket's transport type.
         * @param socket The freshly constructed socket.
         * @param leftover Bytes already read past the handshake response head.
         * @return The socket, with the leftover bytes queued for the decoder.
         *
         * A server may coalesce its first frame into the same TCP segment as the
         * 101 response, so those bytes are read during the handshake and must not
         * be dropped; handing them to the socket's inbound buffer makes the first
         * receive() see them.
         */
        template <typename S>
        [[nodiscard]]
        static S feed_leftover(S socket, const Vector<byte>& leftover) {
            if (!leftover.empty()) {
                socket.prime(Span<const byte>(leftover.data(), leftover.size()));
            }
            return socket;
        }
    };
}
#endif

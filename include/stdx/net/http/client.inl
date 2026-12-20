#pragma once

using stdx::collections::Vector;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::net::http
 * @brief HTTP client types in the shape of {@code java.net.http}.
 */
export namespace stdx::net::http {
    /**
     * @class HttpClient
     * @brief A synchronous HTTP/1.1 client over plaintext and TLS transports.
     *
     * The analogue of {@code java.net.http.HttpClient} for HTTP/1.1: it resolves
     * the request URI, opens a {@link TcpStream} for {@code http} or a verified
     * {@link TlsStream} for {@code https}, writes the request, and reads the
     * whole response into memory. Each {@link send} uses a fresh connection and
     * closes it (the client sends {@code Connection: close}); connection reuse
     * and HTTP/2 are later work, which is why the ALPN list already offered by
     * {@link TlsContext} advertises only {@code http/1.1} for now.
     *
     * @code{.cpp}
     * HttpClient client;
     * HttpResponse response = client.send(
     *     HttpRequest::to(Uri("https://example.com/")).GET());
     * if (response.is_success()) {
     *     System::out.println(response.text());
     * }
     * @endcode
     */
    class [[nodiscard]] HttpClient {
    private:
        static constexpr usize READ_CHUNK = 16 * 1024; ///< How much to read from the socket per receive() while draining a body.

        TlsContext _tls; ///< Shared TLS configuration for https requests.

        /**
         * @brief The effective port for @p uri, applying scheme defaults.
         * @param uri The request URI.
         * @return The explicit port, or 80 for http / 443 for https.
         */
        [[nodiscard]]
        static u16 port_for(const Uri& uri) noexcept {
            if (const Optional<u16> explicit_port = uri.port()) {
                return *explicit_port;
            }
            return uri.scheme() == "https" ? u16{443} : u16{80};
        }

        /**
         * @brief Builds the request-line target (path + optional query).
         * @param uri The request URI.
         * @return The origin-form request target, defaulting to "/" for an empty path.
         */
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
         * @brief Serializes @p request into HTTP/1.1 wire bytes.
         * @param request The request to encode.
         * @return The full request head and body as a byte buffer.
         *
         * The client owns three fields so a correct request does not depend on
         * the caller setting them: {@code Host} (mandatory in HTTP/1.1),
         * {@code Content-Length} (whenever there is a body), and
         * {@code Connection: close} (since this client does not reuse the
         * connection). A caller-supplied value for any of these is left alone.
         */
        [[nodiscard]]
        static Vector<byte> serialize(const HttpRequest& request) {
            const Uri& uri = request.uri();
            String head;

            head += http_method_name(request.method());
            head += ' ';
            head += request_target(uri);
            head += " HTTP/1.1\r\n";

            const HttpHeaders& headers = request.headers();

            // Host is required; synthesize it from the URI unless given.
            if (!headers.contains("Host")) {
                head += "Host: ";
                head += uri.host();
                if (const Optional<u16> explicit_port = uri.port()) {
                    head += ':';
                    head += Ops::fmt("{}", *explicit_port);
                }
                head += "\r\n";
            }

            headers.for_each([&head](StringView name, StringView value) -> void {
                head += Ops::fmt("{}: {}\r\n", name, value);
            });

            if (!request.body().empty() && !headers.contains("Content-Length")) {
                head += Ops::fmt("Content-Length: {}\r\n", request.body().size());
            }
            if (!headers.contains("Connection")) {
                head += "Connection: close\r\n";
            }
            head += "\r\n";

            Vector<byte> wire(
                reinterpret_cast<const byte*>(head.data()),
                reinterpret_cast<const byte*>(head.data()) + head.size()
            );
            const Span<const byte> body = request.body();
            wire.insert(wire.end(), body.begin(), body.end());
            return wire;
        }

        /**
         * @brief Reads the whole response off @p stream and parses it.
         * @tparam Stream A connected ByteStream (TcpStream or TlsStream).
         * @param stream The transport to read from.
         * @return The parsed response.
         * @throws HttpException if the response is malformed or ends prematurely.
         *
         * Reads until the header terminator (CRLFCRLF), parses the status line
         * and fields, then drains the body per the framing the headers declare —
         * Content-Length, chunked transfer-encoding, or (lacking both) until the
         * peer closes, which is legal under Connection: close.
         */
        template <typename Stream>
        [[nodiscard]]
        THROWS(HttpException)
        static HttpResponse read_response(Stream& stream) {
            Vector<byte> buffer;
            const usize header_end = read_until_headers(stream, buffer);

            HttpResponse response;
            usize cursor = parse_status_line(buffer, header_end, response);
            parse_fields(buffer, cursor, header_end, response);

            // Bytes already read past the header terminator are the start of the body.
            Vector<byte> body(buffer.begin() + static_cast<isize>(header_end), buffer.end());

            if (const Optional<StringView> te = response._headers.first("Transfer-Encoding");
                te.has_value() && contains_token(*te, "chunked")) {
                read_chunked_body(stream, body, response);
            } else if (const Optional<StringView> cl = response._headers.first("Content-Length")) {
                read_counted_body(stream, body, parse_length(*cl), response);
            } else {
                read_until_close(stream, body, response);
            }
            return response;
        }

        /**
         * @brief Reads from @p stream into @p buffer until the CRLFCRLF header terminator.
         * @return The index just past the terminator (where the body begins).
         * @throws HttpException if the connection closes before the headers end.
         */
        template <typename Stream>
        [[nodiscard]]
        THROWS(HttpException)
        static usize read_until_headers(Stream& stream, Vector<byte>& buffer) {
            Array<byte, READ_CHUNK> chunk{};
            while (true) {
                if (const Optional<usize> at = find_header_terminator(buffer)) {
                    return *at;
                }
                const usize n = stream.receive(Span<byte>(chunk.data(), chunk.size()));
                if (n == 0) {
                    throw HttpException("connection closed before response headers completed");
                }
                buffer.insert(buffer.end(), chunk.data(), chunk.data() + n);
            }
        }

        /**
         * @brief Locates the end of the header block.
         * @return The index just past CRLFCRLF, or an empty Optional if not yet present.
         */
        [[nodiscard]]
        static Optional<usize> find_header_terminator(const Vector<byte>& buffer) noexcept {
            if (buffer.size() < 4) {
                return nullopt;
            }
            for (usize i = 0; i + 3 < buffer.size(); ++i) {
                if (static_cast<char>(buffer[i]) == '\r'
                    && static_cast<char>(buffer[i + 1]) == '\n'
                    && static_cast<char>(buffer[i + 2]) == '\r'
                    && static_cast<char>(buffer[i + 3]) == '\n') {
                    return i + 4;
                }
            }
            return nullopt;
        }

        /**
         * @brief Parses the status line into @p response.
         * @return The index of the first header field.
         * @throws HttpException if the status line is malformed.
         */
        [[nodiscard]]
        THROWS(HttpException)
        static usize parse_status_line(const Vector<byte>& buffer, usize header_end, HttpResponse& response) {
            const StringView head(reinterpret_cast<const char*>(buffer.data()), header_end);
            const usize line_end = head.find("\r\n");
            if (line_end == StringView::npos) {
                throw HttpException("malformed response: no status line");
            }
            const StringView line = head.substr(0, line_end);

            // "HTTP/1.1 200 OK" -> version SP code SP reason
            const usize sp1 = line.find(' ');
            if (sp1 == StringView::npos) {
                throw HttpException("malformed status line: no status code");
            }
            if (!line.substr(0, sp1).starts_with("HTTP/")) {
                throw HttpException("malformed status line: not an HTTP response");
            }
            const StringView after_version = line.substr(sp1 + 1);
            const usize sp2 = after_version.find(' ');
            const StringView code_text = sp2 == StringView::npos
                ? after_version
                : after_version.substr(0, sp2);

            response._status = parse_status_code(code_text);
            if (sp2 != StringView::npos) {
                response._reason = String(after_version.substr(sp2 + 1));
            }
            return line_end + 2;
        }

        /**
         * @brief Parses header fields between @p cursor and @p header_end into @p response.
         * @throws HttpException if a field line has no ':'.
         */
        THROWS(HttpException)
        static void parse_fields(const Vector<byte>& buffer, usize cursor, usize header_end, HttpResponse& response) {
            const StringView head(reinterpret_cast<const char*>(buffer.data()), header_end);
            while (cursor < header_end) {
                const usize eol = head.find("\r\n", cursor);
                if (eol == StringView::npos || eol == cursor) {
                    break; // the blank line that ends the headers
                }
                const StringView field = head.substr(cursor, eol - cursor);
                const usize colon = field.find(':');
                if (colon == StringView::npos) {
                    throw HttpException("malformed header field: no colon");
                }
                const StringView name = trim(field.substr(0, colon));
                const StringView value = trim(field.substr(colon + 1));
                response._headers.add(name, value);
                cursor = eol + 2;
            }
        }

        /**
         * @brief Reads exactly @p total body bytes (minus what is already buffered).
         * @throws HttpException if the connection closes early.
         */
        template <typename Stream>
        THROWS(HttpException)
        static void read_counted_body(Stream& stream, Vector<byte>& body, usize total, HttpResponse& response) {
            Array<byte, READ_CHUNK> chunk{};
            while (body.size() < total) {
                const usize want = Math::min(READ_CHUNK, total - body.size());
                const usize n = stream.receive(Span<byte>(chunk.data(), want));
                if (n == 0) {
                    throw HttpException("connection closed before Content-Length was satisfied");
                }
                body.insert(body.end(), chunk.data(), chunk.data() + n);
            }
            response._body = Ops::move(body);
        }

        /**
         * @brief Reads a chunked-encoded body, de-chunking into @p response.
         * @throws HttpException if the chunk framing is malformed or ends early.
         *
         * Each chunk is "<hex size>CRLF<data>CRLF"; a zero size ends the body
         * (trailers, if any, are read and discarded). The already-buffered bytes
         * in @p body are the start of the chunk stream and are consumed first.
         */
        template <typename Stream>
        THROWS(HttpException)
        static void read_chunked_body(Stream& stream, Vector<byte>& body, HttpResponse& response) {
            Vector<byte> raw = Ops::move(body); // undecoded chunk stream so far
            Vector<byte> decoded;
            usize pos = 0;

            while (true) {
                // Ensure a full chunk-size line (ends in CRLF) is available.
                usize line_end = find_crlf(raw, pos);
                while (line_end == UnsignedSize::MAX_VALUE) {
                    if (!fill(stream, raw)) {
                        throw HttpException("connection closed inside chunk size");
                    }
                    line_end = find_crlf(raw, pos);
                }

                const StringView size_line(reinterpret_cast<const char*>(raw.data() + pos), line_end - pos);
                const usize chunk_size = parse_hex_size(size_line);
                pos = line_end + 2;

                if (chunk_size == 0) {
                    break; // last chunk; trailers ignored
                }

                // Ensure the whole chunk plus its trailing CRLF is available.
                while (raw.size() < pos + chunk_size + 2) {
                    if (!fill(stream, raw)) {
                        throw HttpException("connection closed inside chunk data");
                    }
                }
                decoded.insert(
                    decoded.end(),
                    raw.begin() + static_cast<isize>(pos),
                    raw.begin() + static_cast<isize>(pos + chunk_size)
                );
                pos += chunk_size + 2; // skip data and its CRLF
            }

            response._body = Ops::move(decoded);
        }

        /**
         * @brief Reads until the peer closes the connection (the body is everything).
         * @throws HttpException never for an orderly close; a transport fault propagates.
         */
        template <typename Stream>
        static void read_until_close(Stream& stream, Vector<byte>& body, HttpResponse& response) {
            Array<byte, READ_CHUNK> chunk = {};
            while (true) {
                const usize n = stream.receive(Span<byte>(chunk.data(), chunk.size()));
                if (n == 0) {
                    break;
                }
                body.insert(body.end(), chunk.data(), chunk.data() + n);
            }
            response._body = Ops::move(body);
        }

        // --- small parsing helpers -------------------------------------------

        /// Reads one more block from the stream into raw; false on orderly close.
        template <typename Stream>
        [[nodiscard]]
        static bool fill(Stream& stream, Vector<byte>& raw) {
            Array<byte, READ_CHUNK> chunk = {};
            const usize n = stream.receive(Span<byte>(chunk.data(), chunk.size()));
            if (n == 0) {
                return false;
            }
            raw.insert(raw.end(), chunk.data(), chunk.data() + n);
            return true;
        }

        /// Index of the CRLF at or after from, or NPOS.
        [[nodiscard]]
        static usize find_crlf(const Vector<byte>& raw, usize from) noexcept {
            for (usize i = from; i + 1 < raw.size(); ++i) {
                if (static_cast<char>(raw[i]) == '\r' && static_cast<char>(raw[i + 1]) == '\n') {
                    return i;
                }
            }
            return UnsignedSize::MAX_VALUE;
        }

        [[nodiscard]]
        static StringView trim(StringView s) noexcept {
            usize begin = 0;
            usize end = s.size();
            while (begin < end && (s[begin] == ' ' || s[begin] == '\t')) {
                ++begin;
            }
            while (end > begin && (s[end - 1] == ' ' || s[end - 1] == '\t')) {
                --end;
            }
            return s.substr(begin, end - begin);
        }

        [[nodiscard]]
        static bool contains_token(StringView header, StringView token) noexcept {
            // Comma-separated, case-insensitive token search (e.g. Transfer-Encoding).
            usize start = 0;
            while (start <= header.size()) {
                usize comma = header.find(',', start);
                const StringView piece = trim(header.substr(start, comma == StringView::npos ? StringView::npos : comma - start));
                if (piece.size() == token.size()) {
                    bool equal = true;
                    for (usize i = 0; i < piece.size(); ++i) {
                        char a = piece[i];
                        char b = token[i];
                        if (a >= 'A' && a <= 'Z') {
                            a = static_cast<char>(a + 32);
                        }
                        if (b >= 'A' && b <= 'Z') {
                            b = static_cast<char>(b + 32);
                        }
                        if (a != b) {
                            equal = false;
                            break;
                        }
                    }
                    if (equal) {
                        return true;
                    }
                }
                if (comma == StringView::npos) {
                    break;
                }
                start = comma + 1;
            }
            return false;
        }

        [[nodiscard]]
        THROWS(HttpException)
        static i32 parse_status_code(StringView text) {
            if (text.size() != 3) {
                throw HttpException("malformed status line: status code is not three digits");
            }
            i32 code = 0;
            for (const char c : text) {
                if (c < '0' || c > '9') {
                    throw HttpException("malformed status line: non-digit in status code");
                }
                code = code * 10 + (c - '0');
            }
            return code;
        }

        [[nodiscard]]
        THROWS(HttpException)
        static usize parse_length(StringView text) {
            usize value = 0;
            if (text.empty()) {
                throw HttpException("empty Content-Length");
            }
            for (const char c : text) {
                if (c < '0' || c > '9') {
                    throw HttpException("non-digit in Content-Length");
                }
                value = value * 10 + static_cast<usize>(c - '0');
            }
            return value;
        }

        [[nodiscard]]
        THROWS(HttpException)
        static usize parse_hex_size(StringView line) {
            // A chunk-size line may carry ";ext" extensions after the number.
            const usize semi = line.find(';');
            const StringView digits = trim(semi == StringView::npos ? line : line.substr(0, semi));
            if (digits.empty()) {
                throw HttpException("empty chunk size");
            }
            usize value = 0;
            for (const char c : digits) {
                usize d;
                if (c >= '0' && c <= '9') {
                    d = static_cast<usize>(c - '0');
                } else if (c >= 'a' && c <= 'f') {
                    d = static_cast<usize>(c - 'a' + 10);
                } else if (c >= 'A' && c <= 'F') {
                    d = static_cast<usize>(c - 'A' + 10);
                } else {
                    throw HttpException("non-hex digit in chunk size");
                }
                value = value * 16 + d;
            }
            return value;
        }
    public:
        /**
         * @brief Builds a client with a default TLS configuration.
         * @throws TlsException if the TLS context cannot be created.
         */
        THROWS(TlsException)
        HttpClient():
            _tls{TlsContext::client()} {}

        /**
         * @brief Sends @p request and returns the full response.
         * @param request The request to send.
         * @return The response, with its body read into memory.
         * @throws HttpException if the URI is unsuitable or the response is malformed.
         * @throws UnknownHostException if the host cannot be resolved.
         * @throws SocketException, ConnectException on a transport failure.
         * @throws TlsException, CertificateException on a TLS failure (https only).
         *
         * Chooses the transport from the URI scheme: {@code https} opens a
         * verified {@link TlsStream} (the host is checked against the
         * certificate), {@code http} opens a plaintext {@link TcpStream}. Any
         * other scheme is rejected rather than guessed at.
         */
        [[nodiscard]]
        THROWS(HttpException, UnknownHostException, SocketException, ConnectException, TlsException, CertificateException)
        HttpResponse send(const HttpRequest& request) {
            const Uri& uri = request.uri();
            const StringView scheme = uri.scheme();
            if (scheme != "http" && scheme != "https") {
                throw HttpException(Ops::fmt("unsupported URI scheme: {}", scheme.empty() ? "(none)"sv : scheme));
            }
            if (uri.host().empty()) {
                throw HttpException("request URI has no host");
            }

            const u16 port = port_for(uri);
            const Resolver resolver;
            const Optional<Endpoint> endpoint = resolver.resolve_one(uri.host(), port);
            if (!endpoint.has_value()) {
                throw UnknownHostException(Ops::fmt("could not resolve {}", uri.host()));
            }

            if (scheme == "https") {
                TlsStream stream = TlsStream::connect(*endpoint, uri.host(), _tls);
                HttpResponse response = send(request, stream);
                stream.shutdown();
                stream.close();
                return response;
            }

            TcpStream stream = TcpStream::connect(*endpoint);
            HttpResponse response = send(request, stream);
            stream.close();
            return response;
        }

        /**
         * @brief Sends @p request over an already-connected @p stream and reads the response.
         * @tparam Stream A connected {@link ByteStream} (e.g. TcpStream, TlsStream, or a test double).
         * @param request The request to send.
         * @param stream The transport to write to and read from; the caller owns its lifetime.
         * @return The response, with its body read into memory.
         * @throws HttpException if the response is malformed or ends prematurely.
         *
         * The transport-agnostic core of the client: it serializes the request,
         * writes it, and parses the response, touching neither DNS nor sockets.
         * {@link send(const HttpRequest&)} is this plus connection setup and
         * teardown. Exposing it lets a caller drive the exchange over a
         * connection they already hold — and lets the HTTP state machine
         * (serialization, status-line and header parsing, Content-Length and
         * chunked framing) be tested against an in-memory stream with no network.
         *
         * Unlike the URI-driven overload this does not send a TLS close_notify or
         * close the stream; the caller decides what happens to a connection they
         * supplied.
         */
        template <typename Stream>
        [[nodiscard]]
        THROWS(HttpException)
        HttpResponse send(const HttpRequest& request, Stream& stream) {
            const Vector<byte> wire = serialize(request);
            stream.send_all(Span<const byte>(wire.data(), wire.size()));
            return read_response(stream);
        }
    };
}
#endif

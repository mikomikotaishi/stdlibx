#pragma once

/**
 * @namespace stdx::net
 * @brief Standard library networking operations.
 */
export namespace stdx::net {
    /**
     * @class TlsException
     * @brief Raised when a TLS handshake, read, or write fails.
     * @extends ProtocolException
     *
     * TLS failures are protocol failures layered over a working byte stream, so
     * this sits beside the other protocol-level faults rather than under
     * SocketException. The transport underneath may still be healthy when one of
     * these is thrown (e.g. a certificate that does not validate).
     */
    class TlsException : public ProtocolException {
    public:
        using ProtocolException::ProtocolException;
    };

    /**
     * @class CertificateException
     * @brief Raised when the peer's certificate chain fails verification.
     * @extends TlsException
     *
     * Distinct from a generic {@code TlsException} so a caller can tell "the peer
     * is not who it claims to be" apart from "the handshake broke": the first is
     * a trust decision, the second a transport or protocol fault.
     */
    class CertificateException : public TlsException {
    public:
        using TlsException::TlsException;
    };
}

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
export namespace stdx::net {
    /**
     * @internal
     * @brief Formats the top of the OpenSSL error queue into a message.
     * @param context A short prefix naming the operation that failed.
     * @return {@code context} followed by OpenSSL's description, if any.
     *
     * OpenSSL carries failure detail in a per-thread error queue rather than in
     * a return code, so a bare message would discard the reason. This reads the
     * proximate cause, clears the rest of the queue so a later unrelated call
     * cannot read a stale entry, and hands back a string for a TlsException.
     * It mirrors {@code raise_socket_error}'s role for the socket layer.
     */
    [[nodiscard]]
    inline String describe_tls_error(StringView context) {
        const unsigned long code = ERR_get_error();
        if (code != 0) {
            char buffer[256];
            ERR_error_string_n(code, buffer, sizeof(buffer));
            ERR_clear_error();
            return Ops::fmt("{}: {}", context, buffer);
        }
        return String(context);
    }

    /**
     * @class TlsContext
     * @brief Shared, reusable TLS configuration — the analogue of Java's {@code SSLContext}.
     *
     * One context configures trust roots, the protocol-version floor, peer
     * verification, and the ALPN protocol list once, and is then shared by every
     * {@link TlsStream} made from it. It is immutable after construction and safe
     * to share across threads for the duration of those streams; OpenSSL
     * reference-counts the underlying {@code SSL_CTX}.
     *
     * ALPN (Application-Layer Protocol Negotiation) is configured here even
     * though only HTTP/1.1 consumes it today. The intent is the HTTP version
     * roadmap: an HTTP/1.1 client advertises {@code "http/1.1"}; an HTTP/2 client
     * will advertise {@code "h2"} and read the negotiated result back from
     * {@link TlsStream::alpn_protocol}. (HTTP/3 is deliberately out of scope here:
     * it runs over QUIC/UDP, not TLS-over-TCP, so it is a separate transport
     * rather than another protocol string on this list.)
     */
    class [[nodiscard]] TlsContext {
    private:
        /// Custom deleter so the context frees its SSL_CTX however it exits scope.
        struct CtxDeleter {
            void operator()(SSL_CTX* ctx) const noexcept {
                if (ctx != nullptr) {
                    SSL_CTX_free(ctx);
                }
            }
        };
        UniquePointer<SSL_CTX, CtxDeleter> _ctx; ///< The owned, shared OpenSSL context.

        explicit TlsContext(SSL_CTX* ctx) noexcept:
            _ctx{ctx} {}

        /**
         * @internal
         * @brief Encodes ALPN protocol names into OpenSSL's wire format.
         * @param protocols The protocol identifiers, e.g. {@code {"h2", "http/1.1"}}.
         * @return The concatenation of each name prefixed by its one-byte length.
         *
         * OpenSSL's ALPN setter takes the protocol list as length-prefixed bytes
         * (RFC 7301's {@code ProtocolNameList} wire shape), not an array of C
         * strings, so the names are packed here once at construction.
         */
        [[nodiscard]]
        static Vector<byte> encode_alpn(Span<const StringView> protocols) {
            Vector<byte> wire;
            for (const StringView protocol : protocols) {
                // Each entry is one length byte followed by the name; a name
                // longer than 255 bytes cannot be represented and is not a real
                // ALPN identifier, so it is clamped defensively rather than
                // silently truncating the high bits.
                const usize length = Math::min(protocol.size(), 255uz);
                wire.push_back(static_cast<byte>(length));
                for (usize i = 0; i < length; ++i) {
                    wire.push_back(static_cast<byte>(protocol[i]));
                }
            }
            return wire;
        }
    public:
        TlsContext() = DELETE_METHOD("A TlsContext is always configured; build one with TlsContext::client().");

        /**
         * @brief Builds a client context with secure defaults.
         * @param alpn The ALPN protocols to advertise, most-preferred first.
         * @return A configured, shareable context.
         * @throws TlsException if OpenSSL cannot create or configure the context.
         *
         * The defaults are the safe ones so a caller gets a correct client
         * without opting into anything: peer verification on, the system trust
         * roots loaded, and the protocol floor at TLS 1.2. Hostname checking is
         * not set here because it is per-connection; {@link TlsStream::connect}
         * applies it from the name it is given.
         */
        [[nodiscard]]
        THROWS(TlsException)
        static TlsContext client(Span<const StringView> alpn = SINGLE_HTTP_1_1()) {
            SSL_CTX* raw = SSL_CTX_new(TLS_client_method());
            if (raw == nullptr) {
                throw TlsException(describe_tls_error("SSL_CTX_new failed"));
            }
            TlsContext context(raw);

            // Refuse everything below TLS 1.2; 1.0/1.1 are deprecated and unsafe.
            if (SSL_CTX_set_min_proto_version(raw, TLS1_2_VERSION) != 1) {
                throw TlsException(describe_tls_error("failed to set minimum TLS version"));
            }

            // Verify the peer chain. With SSL_VERIFY_PEER a client aborts the
            // handshake when the chain does not validate, which is the behaviour
            // a secure-by-default client must have.
            SSL_CTX_set_verify(raw, SSL_VERIFY_PEER, nullptr);

            // Load the platform trust store (e.g. /etc/ssl/certs). Without this
            // every public certificate would read as untrusted.
            if (SSL_CTX_set_default_verify_paths(raw) != 1) {
                throw TlsException(describe_tls_error("failed to load system trust roots"));
            }

            if (!alpn.empty()) {
                const Vector<byte> wire = encode_alpn(alpn);
                if (SSL_CTX_set_alpn_protos(
                    raw,
                    reinterpret_cast<const unsigned char*>(wire.data()),
                    static_cast<unsigned int>(wire.size())) != 0) {
                    // This setter is the odd one out: it returns 0 on success.
                    throw TlsException(describe_tls_error("failed to set ALPN protocols"));
                }
            }

            return context;
        }

        /**
         * @brief The default ALPN list: HTTP/1.1 only.
         * @return A single-element span naming {@code "http/1.1"}.
         *
         * A function rather than a constant so the backing array has static
         * storage duration and the returned span never dangles.
         */
        [[nodiscard]]
        static Span<const StringView> SINGLE_HTTP_1_1() noexcept {
            static constexpr Array<StringView, 1> PROTOCOLS = {"http/1.1"};
            return Span<const StringView>(PROTOCOLS);
        }

        /**
         * @brief The underlying OpenSSL context, for creating connection objects.
         * @return The borrowed {@code SSL_CTX}; the context still owns it.
         */
        [[nodiscard]]
        SSL_CTX* native_handle() const noexcept {
            return _ctx.get();
        }
    };

    /**
     * @class TlsStream
     * @brief A TLS-secured byte stream layered over a {@link TcpStream}.
     *
     * A decorator in the same shape as {@link TcpStream} over {@link Socket}: it
     * owns the transport beneath it by value and forwards the settings-plumbing
     * ({@link socket}, {@link is_open}, {@link native_handle}, {@link close}) to
     * it, reimplementing only the byte path so reads and writes pass through
     * OpenSSL. Because it declares {@code IS_BYTE_STREAM} and the {@code try_*}
     * pair, it models the {@link ByteStream} concept and drops into any generic
     * code already written against it.
     *
     * The {@code try_send}/{@code try_receive} would-block contract is preserved
     * exactly: OpenSSL's {@code SSL_ERROR_WANT_READ}/{@code WANT_WRITE} become an
     * empty {@link Optional}, the same answer a non-blocking socket gives, so a
     * reactor can drive a TlsStream with no special casing. (TLS can want to
     * *write* in order to complete a read, and vice versa, during a handshake or
     * renegotiation; both collapse to "not ready yet" here.)
     *
     * @code{.cpp}
     * TlsContext ctx = TlsContext::client();
     * TlsStream tls = TlsStream::connect(Endpoint(address, 443), "example.com", ctx);
     * tls.send_all(bytes_of(request));
     * const usize n = tls.receive(response_buffer);
     * @endcode
     */
    class [[nodiscard]] TlsStream {
    public:
        static constexpr bool IS_BYTE_STREAM = true;
        using ShutdownMode = Socket::ShutdownMode; ///< Which half of the connection to shut down.
    private:
        /// Frees the SSL object on every exit path; the transport is freed by TcpStream.
        struct SslDeleter {
            void operator()(SSL* ssl) const noexcept {
                if (ssl != nullptr) {
                    SSL_free(ssl);
                }
            }
        };

        TcpStream _transport; ///< The TCP connection carrying the encrypted bytes.
        UniquePointer<SSL, SslDeleter> _ssl; ///< The owned OpenSSL connection object.

        TlsStream(TcpStream transport, SSL* ssl) noexcept:
            _transport{Ops::move(transport)}, _ssl{ssl} {}

        /**
         * @internal
         * @brief Classifies an SSL_read/SSL_write result into would-block, EOF, or error.
         * @param result The value SSL_read/SSL_write returned (>0 is a byte count).
         * @param operation The call name, for an error message.
         * @return The byte count, or an empty Optional if the operation would block.
         * @throws TlsException on a genuine protocol or transport error.
         *
         * SSL_ERROR_WANT_READ/WANT_WRITE are the "not ready yet" answers and map
         * to nullopt. A clean SSL_ERROR_ZERO_RETURN (the peer sent close_notify)
         * is reported as 0 bytes, which is the stream's end-of-stream signal, the
         * same as a TCP half-close. Everything else is a real failure.
         */
        [[nodiscard]]
        THROWS(TlsException)
        Optional<usize> classify(i32 result, StringView operation) {
            if (result > 0) {
                return static_cast<usize>(result);
            }
            const i32 error = SSL_get_error(_ssl.get(), result);
            switch (error) {
                case SSL_ERROR_WANT_READ:
                case SSL_ERROR_WANT_WRITE:
                    return nullopt;
                case SSL_ERROR_ZERO_RETURN:
                    return 0uz; // peer's close_notify: end of stream
                default:
                    throw TlsException(describe_tls_error(operation));
            }
        }
    public:
        TlsStream() = DELETE_METHOD("A TlsStream is always connected and handshaked; take one from connect().");

        /**
         * @brief Opens a TLS connection to @p endpoint and verifies @p hostname.
         * @param endpoint The peer to connect to (typically port 443).
         * @param hostname The expected name, checked against the certificate and sent via SNI.
         * @param context The shared TLS configuration to use.
         * @return The connected, handshaked stream.
         * @throws ConnectException if the TCP connection cannot be made.
         * @throws SocketException if the socket cannot be opened.
         * @throws CertificateException if the peer's certificate does not validate or match @p hostname.
         * @throws TlsException if the handshake fails for any other reason.
         *
         * The hostname does three jobs, all required for a correct client:
         * it is sent as the SNI extension (so a virtual host serves the right
         * certificate), it is the name the certificate is checked against (so a
         * valid certificate for the wrong host is rejected), and X509_V_FLAG_X509_STRICT
         * is left to OpenSSL's defaults. Skipping any of these is the classic way
         * a TLS client ends up encrypting traffic to an impostor.
         */
        [[nodiscard]]
        THROWS(SocketException, ConnectException, CertificateException, TlsException)
        static TlsStream connect(const Endpoint& endpoint, StringView hostname, const TlsContext& context) {
            TcpStream transport = TcpStream::connect(endpoint);

            SSL* ssl = SSL_new(context.native_handle());
            if (ssl == nullptr) {
                throw TlsException(describe_tls_error("SSL_new failed"));
            }
            TlsStream stream(Ops::move(transport), ssl);

            // SNI and certificate hostname verification both need a NUL-terminated
            // name; StringView is not guaranteed to be terminated, so copy it.
            const String host(hostname);

            // SNI: tell the server which virtual host we mean.
            if (SSL_set_tlsext_host_name(ssl, host.c_str()) != 1) {
                throw TlsException(describe_tls_error("failed to set SNI hostname"));
            }

            // Verify the certificate actually belongs to this host. Setting the
            // expected name makes a successful handshake also mean the name
            // matched; without it, any valid certificate for any host would pass.
            //
            // Set the name on the verify-param object directly rather than via
            // SSL_set1_host/SSL_add1_host, both of which OpenSSL 4.0 deprecates in
            // favour of the X509_VERIFY_PARAM API they wrapped. SSL_get0_param
            // returns the SSL's own param (borrowed, not owned), and
            // X509_VERIFY_PARAM_set1_host is the non-deprecated call underneath.
            X509_VERIFY_PARAM* verify_param = SSL_get0_param(ssl);
            if (X509_VERIFY_PARAM_set1_host(verify_param, host.c_str(), 0) != 1) {
                throw TlsException(describe_tls_error("failed to set verification hostname"));
            }

            // Bind the SSL object to the connected descriptor and drive the
            // handshake. The transport is blocking here, so SSL_connect returns
            // only on success or a hard failure.
            if (SSL_set_fd(ssl, static_cast<i32>(stream._transport.native_handle())) != 1) {
                throw TlsException(describe_tls_error("failed to attach socket to TLS"));
            }

            if (SSL_connect(ssl) != 1) {
                // A verification failure is reported separately from a transport
                // or protocol failure so the caller can tell a trust problem from
                // a broken handshake.
                const long verify = SSL_get_verify_result(ssl);
                if (verify != X509_V_OK) {
                    throw CertificateException(
                        Ops::fmt("certificate verification failed: {}", X509_verify_cert_error_string(verify)));
                }
                throw TlsException(describe_tls_error("TLS handshake failed"));
            }

            return stream;
        }

        /**
         * @brief Sends as much of @p buffer as the TLS layer will take now.
         * @param buffer The bytes to send.
         * @return The number of bytes sent, or an empty Optional if the operation would block.
         * @throws TlsException if the send fails.
         */
        [[nodiscard]]
        THROWS(TlsException)
        Optional<usize> try_send(Span<const byte> buffer) {
            if (buffer.empty()) {
                return 0uz;
            }
            const i32 result = SSL_write(
                _ssl.get(), buffer.data(), static_cast<i32>(buffer.size())
            );
            return classify(result, "SSL_write");
        }

        /**
         * @brief Sends as much of @p buffer as the TLS layer will take, failing on would-block.
         * @param buffer The bytes to send.
         * @return The number of bytes sent, which may be fewer than requested.
         * @throws TlsException if the send fails or would block.
         */
        [[nodiscard]]
        THROWS(TlsException)
        usize send(Span<const byte> buffer) {
            const Optional<usize> sent = try_send(buffer);
            if (!sent.has_value()) {
                throw TlsException("SSL_write would block");
            }
            return *sent;
        }

        /**
         * @brief Sends every byte of @p buffer, reissuing as needed.
         * @param buffer The bytes to send.
         * @throws TlsException if the send fails or would block.
         */
        THROWS(TlsException)
        void send_all(Span<const byte> buffer) {
            usize offset = 0;
            while (offset < buffer.size()) {
                const Optional<usize> sent = try_send(buffer.subspan(offset));
                if (!sent.has_value()) {
                    throw TlsException("SSL_write would block before the whole buffer was written");
                }
                if (*sent == 0) {
                    throw TlsException("SSL_write made no progress");
                }
                offset += *sent;
            }
        }

        /**
         * @brief Receives whatever the TLS layer has ready, up to the size of @p buffer.
         * @param buffer The buffer to fill.
         * @return The number of bytes read, or an empty Optional if the operation would block.
         * @throws TlsException if the receive fails.
         *
         * A returned 0 is end-of-stream (the peer sent close_notify); an empty
         * Optional is "not ready yet". They are different answers and a reactor
         * loop must tell them apart, exactly as for a plaintext socket.
         */
        [[nodiscard]]
        THROWS(TlsException)
        Optional<usize> try_receive(Span<byte> buffer) {
            if (buffer.empty()) {
                return 0uz;
            }
            const i32 result = SSL_read(
                _ssl.get(), buffer.data(), static_cast<i32>(buffer.size())
            );
            return classify(result, "SSL_read");
        }

        /**
         * @brief Receives whatever the TLS layer has, failing on would-block.
         * @param buffer The buffer to fill.
         * @return The number of bytes read; 0 means the peer closed the TLS session.
         * @throws TlsException if the receive fails or would block.
         */
        [[nodiscard]]
        THROWS(TlsException)
        usize receive(Span<byte> buffer) {
            const Optional<usize> received = try_receive(buffer);
            if (!received.has_value()) {
                throw TlsException("SSL_read would block");
            }
            return *received;
        }

        /**
         * @brief Fills @p buffer completely, reissuing the receive as needed.
         * @param buffer The buffer to fill.
         * @return true if the buffer was filled, false if the peer closed first.
         * @throws TlsException if the receive fails or would block.
         */
        [[nodiscard]]
        THROWS(TlsException)
        bool receive_exactly(Span<byte> buffer) {
            usize offset = 0;
            while (offset < buffer.size()) {
                const Optional<usize> received = try_receive(buffer.subspan(offset));
                if (!received.has_value()) {
                    throw TlsException("SSL_read would block before the whole buffer was filled");
                }
                if (*received == 0) {
                    return false;
                }
                offset += *received;
            }
            return true;
        }

        /**
         * @brief The protocol chosen by ALPN during the handshake.
         * @return The negotiated protocol (e.g. {@code "http/1.1"}, {@code "h2"}),
         *         or an empty Optional if the peer did not negotiate one.
         *
         * This is the seam the HTTP version layer reads: an HTTP client offers a
         * protocol list through {@link TlsContext} and then dispatches on the
         * answer here.
         */
        [[nodiscard]]
        Optional<StringView> alpn_protocol() const noexcept {
            const unsigned char* data = nullptr;
            unsigned int length = 0;
            SSL_get0_alpn_selected(_ssl.get(), &data, &length);
            if (data == nullptr || length == 0) {
                return nullopt;
            }
            return StringView(reinterpret_cast<const char*>(data), length);
        }

        /**
         * @brief Sends a close_notify and shuts the TLS session down cleanly.
         * @throws TlsException if the shutdown alert cannot be written.
         *
         * A clean close lets the peer tell an orderly end-of-stream apart from a
         * truncated connection. A single SSL_shutdown (sending our close_notify
         * without waiting for the peer's) is enough for a client that is about to
         * close the socket anyway.
         */
        THROWS(TlsException)
        void shutdown() {
            if (_ssl) {
                const i32 result = SSL_shutdown(_ssl.get());
                // 0 means our close_notify was sent but the peer's has not been
                // read yet, which is fine for a client tearing the connection
                // down; only a negative result is a real error.
                if (result < 0) {
                    const i32 error = SSL_get_error(_ssl.get(), result);
                    if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE) {
                        throw TlsException(describe_tls_error("SSL_shutdown"));
                    }
                }
            }
        }

        /**
         * @brief The settings the socket has regardless of TLS.
         * @return A borrowed view of the underlying socket, valid while this stream is.
         */
        [[nodiscard]]
        SocketView socket() noexcept {
            return _transport.socket();
        }

        /**
         * @brief This end's address.
         * @return The local endpoint.
         * @throws SocketException if it cannot be read.
         */
        [[nodiscard]]
        THROWS(SocketException)
        Endpoint local_endpoint() const {
            return _transport.local_endpoint();
        }

        /**
         * @brief The peer's address.
         * @return The remote endpoint, or an empty Optional if closed or moved from.
         * @throws SocketException if it cannot be read.
         */
        [[nodiscard]]
        THROWS(SocketException)
        Optional<Endpoint> remote_endpoint() const {
            return _transport.remote_endpoint();
        }

        /**
         * @brief Whether the stream still holds a connection.
         * @return false once closed or moved from.
         */
        [[nodiscard]]
        bool is_open() const noexcept {
            return _transport.is_open();
        }

        /**
         * @brief The descriptor, to register with a Poller.
         * @return The descriptor, or Socket::INVALID_HANDLE if the stream is closed.
         */
        [[nodiscard]]
        Socket::NativeHandle native_handle() const noexcept {
            return _transport.native_handle();
        }

        /**
         * @brief Closes the TLS session and the connection beneath it.
         *
         * The SSL object is freed first (releasing OpenSSL's per-connection
         * state), then the transport closes the descriptor. Does not send a
         * close_notify; call @ref shutdown first for a clean TLS close.
         */
        void close() noexcept {
            _ssl.reset();
            _transport.close();
        }
    };
}
#endif

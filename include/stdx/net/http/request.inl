#pragma once

using stdx::collections::Vector;

/**
 * @namespace stdx::net::http
 * @brief HTTP client types in the shape of {@code java.net.http}.
 */
export namespace stdx::net::http {
    /**
     * @class HttpException
     * @brief Base for HTTP-level failures, distinct from transport faults.
     * @extends IOException
     *
     * A transport problem surfaces as a {@code SocketException}/{@code TlsException};
     * this covers things the HTTP layer itself rejects — a malformed status line,
     * a response that ends mid-body, an unsupported transfer coding.
     */
    class HttpException : public stdx::io::IOException {
    public:
        using IOException::IOException;
    };

    /**
     * @enum HttpMethod
     * @brief The HTTP request methods this client can send.
     */
    enum class HttpMethod : u8 {
        GET,
        HEAD,
        POST,
        PUT,
        DELETE,
        PATCH,
        OPTIONS,
    };

    /**
     * @brief The wire token for an {@link HttpMethod}.
     * @param method The method.
     * @return Its uppercase name as it appears on the request line.
     */
    [[nodiscard]]
    inline StringView http_method_name(HttpMethod method) noexcept {
        switch (method) {
            case HttpMethod::GET:
                return "GET"sv;
            case HttpMethod::HEAD:
                return "HEAD"sv;
            case HttpMethod::POST:
                return "POST"sv;
            case HttpMethod::PUT:
                return "PUT"sv;
            case HttpMethod::DELETE:
                return "DELETE"sv;
            case HttpMethod::PATCH:
                return "PATCH"sv;
            case HttpMethod::OPTIONS:
                return "OPTIONS"sv;
        }
        System::unreachable();
    }

    /**
     * @class HttpRequest
     * @brief An immutable HTTP request, built through {@link HttpRequest::Builder}.
     *
     * Mirrors {@code java.net.http.HttpRequest}: a value describing what to send
     * — method, target URI, headers, and an optional body — with no transport
     * state of its own. One request can be sent through any {@link HttpClient}
     * and sent more than once.
     */
    class [[nodiscard]] HttpRequest {
    public:
        class Builder;
    private:
        HttpMethod _method = HttpMethod::GET; ///< The request method.
        Uri _uri; ///< The absolute target URI (http/https).
        HttpHeaders _headers; ///< The request header fields.
        Vector<byte> _body; ///< The request body; empty for bodiless methods.

        HttpRequest() = default;
    public:
        /**
         * @brief The request method.
         * @return The method.
         */
        [[nodiscard]]
        HttpMethod method() const noexcept {
            return _method;
        }

        /**
         * @brief The target URI.
         * @return The URI.
         */
        [[nodiscard]]
        const Uri& uri() const noexcept {
            return _uri;
        }

        /**
         * @brief The request headers.
         * @return The headers.
         */
        [[nodiscard]]
        const HttpHeaders& headers() const noexcept {
            return _headers;
        }

        /**
         * @brief The request body bytes.
         * @return The body, which is empty when there is none.
         */
        [[nodiscard]]
        Span<const byte> body() const noexcept {
            return Span<const byte>(_body.data(), _body.size());
        }

        /**
         * @brief Starts building a request for @p uri.
         * @param uri The absolute target URI.
         * @return A builder seeded with that URI.
         */
        [[nodiscard]]
        static Builder to(const Uri& uri);
    };

    /**
     * @class HttpRequest::Builder
     * @brief Fluent builder for {@link HttpRequest}.
     *
     * Each setter returns {@code *this}, so a request reads as one expression:
     * {@code HttpRequest::to(uri).header("Accept", "text/html").GET()}. A
     * body-bearing terminal ({@link POST}/{@link PUT}/{@link PATCH}) takes the
     * body; the bodiless terminals ({@link GET}/{@link HEAD}/...) do not.
     *
     * Defined after {@link HttpRequest} is complete because it holds one by value;
     * a nested class cannot contain a member of its still-incomplete enclosing type.
     */
    class [[nodiscard]] HttpRequest::Builder {
    private:
        HttpRequest _request; ///< The request under construction.
        friend class HttpRequest;

        explicit Builder(const Uri& uri) {
            _request._uri = uri;
        }
    public:
        /**
         * @brief Adds a header field (appending, not replacing).
         * @param name The field name.
         * @param value The field value.
         * @return This builder.
         */
        Builder& header(StringView name, StringView value) {
            _request._headers.add(name, value);
            return *this;
        }

        /**
         * @brief Sets the body to a copy of @p body.
         * @param body The body bytes.
         * @return This builder.
         *
         * Setting a body does not pick a method; a terminal call does. This only
         * stages the bytes so the terminal can keep them.
         */
        Builder& body(Span<const byte> body) {
            _request._body.assign(body.begin(), body.end());
            return *this;
        }

        /**
         * @brief Sets the body to the bytes of @p text.
         * @param text The body text (its bytes are copied as-is).
         * @return This builder.
         */
        Builder& body(StringView text) {
            _request._body.assign(
                reinterpret_cast<const byte*>(text.data()),
                reinterpret_cast<const byte*>(text.data()) + text.size()
            );
            return *this;
        }

        /**
         * @brief Finalizes as a GET request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest GET() {
            _request._method = HttpMethod::GET;
            return finish();
        }

        /**
         * @brief Finalizes as a HEAD request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest HEAD() {
            _request._method = HttpMethod::HEAD;
            return finish();
        }

        /**
         * @brief Finalizes as a DELETE request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest DELETE() {
            _request._method = HttpMethod::DELETE;
            return finish();
        }

        /**
         * @brief Finalizes as an OPTIONS request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest OPTIONS() {
            _request._method = HttpMethod::OPTIONS;
            return finish();
        }

        /**
         * @brief Finalizes as a POST request carrying @p body.
         * @param body The body of the request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest POST(Span<const byte> body) {
            return with_body(HttpMethod::POST, body);
        }

        /**
         * @brief Finalizes as a PUT request carrying @p body.
         * @param body The body of the request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest PUT(Span<const byte> body) {
            return with_body(HttpMethod::PUT, body);
        }

        /**
         * @brief Finalizes as a PATCH request carrying @p body.
         * @param body The body of the request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest PATCH(Span<const byte> body) {
            return with_body(HttpMethod::PATCH, body);
        }

        /**
         * @brief Finalizes as a POST request carrying @p text.
         * @param text The text of the request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest POST(StringView text) {
            body(text);
            _request._method = HttpMethod::POST;
            return finish();
        }
        
        /**
         * @brief Finalizes as a PUT request carrying @p text.
         * @param text The text of the request.
         * @return The built request.
         */
        [[nodiscard]]
        HttpRequest PUT(StringView text) {
            body(text);
            _request._method = HttpMethod::PUT;
            return finish();
        }
    private:
        [[nodiscard]]
        HttpRequest with_body(HttpMethod method, Span<const byte> data) {
            body(data);
            _request._method = method;
            return finish();
        }

        [[nodiscard]]
        HttpRequest finish() {
            return Ops::move(_request);
        }
    };

    inline HttpRequest::Builder HttpRequest::to(const Uri& uri) {
        return Builder(uri);
    }
}

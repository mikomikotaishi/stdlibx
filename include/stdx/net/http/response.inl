#pragma once

using stdx::collections::Vector;

/**
 * @namespace stdx::net::http
 * @brief HTTP client types in the shape of {@code java.net.http}.
 */
export namespace stdx::net::http {
    /**
     * @class HttpResponse
     * @brief The result of sending an {@link HttpRequest}: status, headers, body.
     *
     * Mirrors {@code java.net.http.HttpResponse} for the common case where the
     * body is held in memory. The body is kept as raw bytes and offered as text
     * through {@link text}, since whether a response is textual is a matter of
     * its {@code Content-Type}, not something to assume.
     */
    class [[nodiscard]] HttpResponse {
    private:
        i32 _status = 0; ///< The HTTP status code (e.g. 200, 404).
        String _reason; ///< The reason phrase from the status line.
        HttpHeaders _headers; ///< The response header fields.
        Vector<byte> _body; ///< The response body bytes.

        friend class HttpClient;
        HttpResponse() = default;
    public:
        /**
         * @brief The status code.
         * @return The numeric status (e.g. 200).
         */
        [[nodiscard]]
        i32 status() const noexcept {
            return _status;
        }

        /**
         * @brief The reason phrase.
         * @return The text after the status code on the status line (e.g. "OK").
         */
        [[nodiscard]]
        StringView reason() const noexcept {
            return StringView(_reason);
        }

        /**
         * @brief Whether the status is in the 2xx range.
         * @return true for 200–299.
         */
        [[nodiscard]]
        bool is_success() const noexcept {
            return _status >= 200 && _status < 300;
        }

        /**
         * @brief The response headers.
         * @return The headers.
         */
        [[nodiscard]]
        const HttpHeaders& headers() const noexcept {
            return _headers;
        }

        /**
         * @brief The response body as bytes.
         * @return The body.
         */
        [[nodiscard]]
        Span<const byte> body() const noexcept {
            return Span<const byte>(_body.data(), _body.size());
        }

        /**
         * @brief The response body reinterpreted as text.
         * @return A view over the body bytes.
         *
         * No transcoding: the bytes are handed back as a StringView, so a UTF-8
         * body reads as UTF-8 and anything else reads as its own encoding. The
         * view is valid while this response is.
         */
        [[nodiscard]]
        StringView text() const noexcept {
            return StringView(reinterpret_cast<const char*>(_body.data()), _body.size());
        }
    };
}

#include <version>

import stdx;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
using stdx::collections::Vector;
using stdx::net::Uri;
using stdx::net::http::HttpClient;
using stdx::net::http::HttpException;
using stdx::net::http::HttpHeaders;
using stdx::net::http::HttpRequest;
using stdx::net::http::HttpResponse;

using namespace stdx::test;

/**
 * @class MemoryStream
 * @brief An in-memory {@link stdx::net::ByteStream} for driving the HTTP client offline.
 *
 * Serves a canned response from {@code receive()} and captures everything
 * written through {@code send()}, so the full serialize -> write -> parse path
 * can be exercised with no socket. Models ByteStream by declaring
 * {@code IS_BYTE_STREAM} and the {@code try_*} pair; the blocking wrappers the
 * client actually calls are built on them, matching the real stream contract
 * (a {@code try_receive} of 0 is end-of-stream).
 */
class MemoryStream {
public:
    static constexpr bool IS_BYTE_STREAM = true;
private:
    Vector<byte> _inbound; ///< Response bytes handed out by receive().
    usize _read = 0; ///< How much of _inbound has been consumed.
    Vector<byte> _outbound; ///< Request bytes captured from send().
public:
    explicit MemoryStream(StringView canned_response):
        _inbound(
            reinterpret_cast<const byte*>(canned_response.data()),
            reinterpret_cast<const byte*>(canned_response.data()) + canned_response.size()
        ) {}

    Optional<usize> try_receive(Span<byte> buffer) {
        const usize remaining = _inbound.size() - _read;
        const usize n = Math::min(buffer.size(), remaining);
        for (usize i = 0; i < n; ++i) {
            buffer[i] = _inbound[_read + i];
        }
        _read += n;
        return n; // 0 means end-of-stream, exactly as a real stream reports it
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

    /// The bytes the client wrote, for asserting request serialization.
    [[nodiscard]]
    StringView written() const noexcept {
        return StringView(reinterpret_cast<const char*>(_outbound.data()), _outbound.size());
    }
};

/**
 * @brief HttpHeaders: case-insensitive lookup, add vs set, ordering.
 */
void test_http_headers() {
    HttpHeaders h;
    h.add("X-A", "1");
    h.add("x-a", "2"); // same field, different case
    expect_eq(h.all("X-A").size(), 2uz, "repeated field is kept and matched case-insensitively");
    expect_eq(h.first("x-a").value(), "1"sv, "first() returns the earliest value");

    h.set("X-A", "3"); // set replaces all prior values
    expect_eq(h.all("x-a").size(), 1uz, "set() collapses to a single field");
    expect_eq(h.first("X-A").value(), "3"sv, "set() value wins");

    expect(h.contains("X-A"), "contains() is case-insensitive");
    expect(!h.contains("X-Absent"), "contains() is false for an unknown field");

    h.remove("x-a");
    expect(!h.contains("X-A"), "remove() clears the field");
    expect(h.empty(), "headers are empty after removing the only field");
}

/**
 * @brief Request serialization: method/target line and the three auto-headers.
 */
void test_http_request_serialization() {
    MemoryStream stream("HTTP/1.1 204 No Content\r\n\r\n");
    HttpClient client;
    const HttpResponse response = client.send(
        HttpRequest::to(Uri("http://example.com/path?q=1"))
            .header("Accept", "text/html")
            .POST("body"),
        stream
    );

    expect_eq(response.status(), 204, "status parsed from a bodiless response");

    const StringView sent = stream.written();
    expect(sent.starts_with("POST /path?q=1 HTTP/1.1\r\n"), "request line carries method, target, and version");
    expect(sent.contains("Host: example.com\r\n"), "Host is synthesized from the URI");
    expect(sent.contains("Accept: text/html\r\n"), "caller header is preserved");
    expect(sent.contains("Content-Length: 4\r\n"), "Content-Length is computed from the body");
    expect(sent.contains("Connection: close\r\n"), "Connection: close is added");
    expect(sent.ends_with("\r\n\r\nbody"), "a blank line separates head from body");
}

/**
 * @brief A GET request omits Content-Length when there is no body.
 */
void test_http_get_has_no_content_length() {
    MemoryStream stream("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
    HttpClient client;
    static_cast<void>(client.send(HttpRequest::to(Uri("http://h/")).GET(), stream));
    expect(!stream.written().contains("Content-Length"), "a bodiless GET sends no Content-Length");
}

/**
 * @brief Response parsing with Content-Length framing.
 */
void test_http_response_content_length() {
    MemoryStream stream(
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "hello"
    );
    HttpClient client;
    const HttpResponse r = client.send(HttpRequest::to(Uri("http://h/")).GET(), stream);

    expect_eq(r.status(), 200, "status code parsed");
    expect_eq(r.reason(), "OK"sv, "reason phrase parsed");
    expect(r.is_success(), "200 reads as success");
    expect_eq(r.headers().first("Content-Type").value(), "text/plain"sv, "header value parsed");
    expect_eq(r.text(), "hello"sv, "body read to exactly Content-Length");
}

/**
 * @brief Response parsing with chunked transfer-encoding, including extra reads.
 */
void test_http_response_chunked() {
    MemoryStream stream(
        "HTTP/1.1 200 OK\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n"
        "5\r\nhello\r\n"
        "6\r\n world\r\n"
        "0\r\n\r\n"
    );
    HttpClient client;
    const HttpResponse r = client.send(HttpRequest::to(Uri("http://h/")).GET(), stream);

    expect_eq(r.status(), 200, "chunked response status parsed");
    expect_eq(r.text(), "hello world"sv, "chunks are de-framed and concatenated");
}

/**
 * @brief A chunk-size line with an extension is parsed by its hex size only.
 */
void test_http_chunked_with_extension() {
    MemoryStream stream(
        "HTTP/1.1 200 OK\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n"
        "4;name=value\r\nabcd\r\n"
        "0\r\n\r\n"
    );
    HttpClient client;
    const HttpResponse r = client.send(HttpRequest::to(Uri("http://h/")).GET(), stream);
    expect_eq(r.text(), "abcd"sv, "chunk extensions after the size are ignored");
}

/**
 * @brief A body with no framing headers is read until the peer closes.
 */
void test_http_response_until_close() {
    MemoryStream stream(
        "HTTP/1.1 200 OK\r\n"
        "\r\n"
        "unframed body bytes"
    );
    HttpClient client;
    const HttpResponse r = client.send(HttpRequest::to(Uri("http://h/")).GET(), stream);
    expect_eq(r.text(), "unframed body bytes"sv, "a close-delimited body is read whole");
}

/**
 * @brief Malformed responses are rejected with HttpException.
 */
void test_http_malformed() {
    HttpClient client;

    expect_throws<HttpException>(
        [&] -> void {
            MemoryStream bad("NOT-HTTP garbage\r\n\r\n");
            static_cast<void>(client.send(HttpRequest::to(Uri("http://h/")).GET(), bad));
        },
        "a status line that is not HTTP is rejected"
    );

    expect_throws<HttpException>(
        [&] -> void {
            MemoryStream truncated("HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\nshort");
            static_cast<void>(client.send(HttpRequest::to(Uri("http://h/")).GET(), truncated));
        },
        "a body shorter than Content-Length is rejected"
    );

    expect_throws<HttpException>(
        [&] -> void {
            static_cast<void>(client.send(HttpRequest::to(Uri("ftp://h/")).GET()));
        },
        "an unsupported URI scheme is rejected before any I/O"
    );
}
#endif

int main(int argc, char* argv[]) {
    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    return run(argc, argv, {
        {"Http.headers", test_http_headers},
        {"Http.request_serialization", test_http_request_serialization},
        {"Http.get_has_no_content_length", test_http_get_has_no_content_length},
        {"Http.response_content_length", test_http_response_content_length},
        {"Http.response_chunked", test_http_response_chunked},
        {"Http.chunked_with_extension", test_http_chunked_with_extension},
        {"Http.response_until_close", test_http_response_until_close},
        {"Http.malformed", test_http_malformed},
    });
    #else
    System::out.println("[test] Test disabled (enable with STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY).");
    return System::EXIT_SUCCESS;
    #endif
}

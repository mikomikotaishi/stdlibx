#include <version>

import stdx;

// Online integration tests for the HTTP client. These reach the public internet
// (real DNS, TCP, TLS handshake, certificate verification), so they are built
// and registered with CTest only when STDLIBX_BUILD_ONLINE_TESTS=ON and are
// never part of a CI run. They cover exactly the parts the offline HttpTest
// cannot: the OpenSSL transport path end to end.

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
using stdx::net::Uri;
using stdx::net::http::HttpClient;
using stdx::net::http::HttpRequest;
using stdx::net::http::HttpResponse;

using namespace stdx::test;

/**
 * @brief HTTPS GET with Content-Length framing against a stable endpoint.
 */
void test_online_https_get() {
    HttpClient client;
    const HttpResponse r = client.send(
        HttpRequest::to(Uri("https://example.com/"))
            .header("Accept", "text/html")
            .GET()
    );

    expect_eq(r.status(), 200, "example.com returns 200 over HTTPS");
    expect(r.is_success(), "the response reads as success");
    expect(r.text().contains("Example Domain"), "the body is the expected page");
    expect(r.headers().first("Content-Type").has_value(), "a Content-Type header is present");
}

/**
 * @brief HTTPS GET of a large, chunked response exercises de-chunking on real data.
 */
void test_online_https_chunked() {
    HttpClient client;
    const HttpResponse r = client.send(
        HttpRequest::to(Uri("https://www.google.com/")).GET()
    );

    expect_eq(r.status(), 200, "google.com returns 200");
    expect(!r.body().empty(), "a non-empty body is read");
}

/**
 * @brief Plaintext HTTP exercises the TcpStream transport path end to end.
 */
void test_online_http_plaintext() {
    HttpClient client;
    const HttpResponse r = client.send(
        HttpRequest::to(Uri("http://example.com/")).GET()
    );

    expect(r.status() != 0, "a real status line was parsed over plaintext HTTP");
}

/**
 * @brief A bad certificate hostname is rejected rather than silently accepted.
 *
 * wrong.host.badssl.com serves a certificate that does not match the name, so a
 * correct client must refuse the handshake. Catching anything other than success
 * is the assertion; the exact exception type is CertificateException but the
 * point is simply that it does not connect.
 */
void test_online_bad_certificate_rejected() {
    HttpClient client;
    bool rejected = false;
    try {
        static_cast<void>(client.send(HttpRequest::to(Uri("https://wrong.host.badssl.com/")).GET()));
    } catch (const Exception& _) {
        rejected = true;
    }
    expect(rejected, "a certificate that does not match the host is rejected");
}
#endif

int main(int argc, char* argv[]) {
    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    return run(argc, argv, {
        {"HttpOnline.https_get", test_online_https_get},
        {"HttpOnline.https_chunked", test_online_https_chunked},
        {"HttpOnline.http_plaintext", test_online_http_plaintext},
        {"HttpOnline.bad_certificate_rejected", test_online_bad_certificate_rejected},
    });
    #else
    System::out.println("[test] Test disabled (enable with STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY).");
    return System::EXIT_SUCCESS;
    #endif
}

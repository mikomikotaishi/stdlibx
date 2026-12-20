#include <version>

import stdx;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
using stdx::net::Uri;
using stdx::net::http::HttpClient;
using stdx::net::http::HttpRequest;
using stdx::net::http::HttpResponse;
#endif

int main() {
    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    try {
        HttpClient client;

        // 1. A simple HTTPS GET. The client resolves the host, opens a verified
        //    TLS connection, sends the request, and reads the whole response.
        {
            const HttpResponse response = client.send(
                HttpRequest::to(Uri("https://example.com/"))
                    .header("Accept", "text/html")
                    .GET()
            );

            System::out.println("GET https://example.com/ -> {} {}", response.status(), response.reason());
            System::out.println("  Content-Type: {}", response.headers().first("Content-Type").value_or("(none)"));
            System::out.println("  body: {} bytes", response.body().size());
        }

        // 2. A POST with a request body. httpbin echoes what it received, so the
        //    response shows the server saw our body and headers.
        {
            const HttpResponse response = client.send(
                HttpRequest::to(Uri("https://httpbin.org/post"))
                    .header("Content-Type", "text/plain")
                    .POST("hello from stdlibx")
            );

            System::out.println("POST https://httpbin.org/post -> {}", response.status());
            // The echoed JSON contains our body; print the first line as a hint.
            const StringView body = response.text();
            const usize newline = body.find('\n');
            System::out.println("  {}", body.substr(0, newline == StringView::npos ? Math::min(body.size(), 80uz) : newline));
        }

        System::out.println("done");
        return System::EXIT_SUCCESS;
    } catch (const Exception& e) {
        System::err.println("request failed: {}", e.what());
        return System::EXIT_FAILURE;
    }
    #else
    System::out.println("HttpClientOnlineExample requires the OpenSSL crypto/TLS extension.");
    return System::EXIT_SUCCESS;
    #endif
}

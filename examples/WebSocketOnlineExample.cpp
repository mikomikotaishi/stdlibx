#include <version>

import stdx;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
using stdx::net::Uri;
using stdx::net::ws::CloseCode;
using stdx::net::ws::Message;
using stdx::net::ws::WebSocket;
using stdx::net::ws::WebSocketClient;
using stdx::net::TlsStream;
#endif

int main() {
    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    try {
        WebSocketClient client;
        WebSocket<TlsStream> ws = client.connect_tls(Uri("wss://echo.websocket.org/"));
        System::out.println("connected to wss://echo.websocket.org/");

        ws.send_text("hello from stdlibx");
        System::out.println("sent: hello from stdlibx");

        // Read a few frames; the echo server sends a greeting then echoes input.
        for (i32 _ = 0; _ < 3; ++_) {
            const Optional<Message> message = ws.receive();
            if (!message.has_value()) {
                System::out.println("server closed the connection");
                break;
            }
            System::out.println("received: {}", message->text());
        }

        ws.send_close(CloseCode::NORMAL, "done");
        System::out.println("closed");
        return System::EXIT_SUCCESS;
    } catch (const Exception& e) {
        System::err.println("websocket error: {}", e.what());
        return System::EXIT_FAILURE;
    }
    #else
    System::out.println("WebSocketOnlineExample requires the OpenSSL crypto/TLS extension.");
    return System::EXIT_SUCCESS;
    #endif
}

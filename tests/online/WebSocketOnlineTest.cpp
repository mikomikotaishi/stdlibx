#include <version>

import stdx;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
using stdx::net::Uri;
using stdx::net::ws::CloseCode;
using stdx::net::ws::Message;
using stdx::net::ws::MessageType;
using stdx::net::ws::WebSocket;
using stdx::net::ws::WebSocketClient;
using stdx::net::TlsStream;

using namespace stdx::test;

/**
 * @brief A wss echo round-trip: handshake, send text, receive the echo, close.
 *
 * echo.websocket.org echoes text frames back. The first message it sends may be
 * an informational greeting, so the test sends a sentinel and reads until it
 * sees that sentinel echoed, rather than asserting on the first frame.
 */
void test_ws_online_echo() {
    WebSocketClient client;
    WebSocket<TlsStream> ws = client.connect_tls(Uri("wss://echo.websocket.org/"));

    static constexpr StringView SENTINEL = "stdlibx-websocket-probe";
    ws.send_text(SENTINEL);

    bool saw_echo = false;
    for (i32 i = 0; i < 5 && !saw_echo; ++i) {
        const Optional<Message> message = ws.receive();
        if (!message.has_value()) {
            break; // server closed
        }
        if (message->type == MessageType::TEXT && message->text().contains(SENTINEL)) {
            saw_echo = true;
        }
    }
    expect(saw_echo, "the echo server returned the text we sent over wss");

    ws.send_close(CloseCode::NORMAL, "done");
}
#endif

int main(int argc, char* argv[]) {
    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    return run(argc, argv, {
        {"WebSocketOnline.echo", test_ws_online_echo},
    });
    #else
    System::out.println("[test] Test disabled (enable with STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY).");
    return System::EXIT_SUCCESS;
    #endif
}

/**
 * @file net.tls.cppm
 * @module stdx:net.tls
 * @brief TLS-secured byte stream for stdx::net, layered on OpenSSL's libssl.
 *
 * Kept in its own module partition, rather than folded into stdx:main with the
 * rest of stdx::net, for the same reason stdx:crypto is separate: the OpenSSL C
 * headers define macros (EIO, ENOEXEC and the rest of errno.h, which <openssl/ssl.h>
 * pulls in) that collide with this library's own constant names in the global
 * module fragment. Isolating the include here keeps that macro soup out of :main,
 * while `import :main` still gives this partition the TcpStream/Socket types the
 * TLS stream decorates.
 */

module;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/x509v3.h>
#include <openssl/x509_vfy.h>
#include <openssl/evp.h>  // EVP_Digest/EVP_sha1 for the WebSocket handshake accept token
#include <openssl/rand.h> // RAND_bytes for the Sec-WebSocket-Key and frame masks
#endif

#include "Macros.hpp"

export module stdx:net.tls;

import :main;

#include "stdx/net/tls.inl"

// The HTTP/1.1 client is assembled here rather than in :main because its HTTPS
// path drives TlsStream, which only exists in this partition. headers/request/
// response carry no OpenSSL dependency themselves, but live alongside the client
// so the whole java.net.http-style surface sits in one module unit.
#include "stdx/net/http/headers.inl"
#include "stdx/net/http/request.inl"
#include "stdx/net/http/response.inl"
#include "stdx/net/http/client.inl"

// WebSocket (RFC 6455), in the java.net.http.WebSocket shape, over the same
// TcpStream/TlsStream transports. The frame codec is pure and needs no OpenSSL;
// the handshake (SHA-1 + base64 of the accept token) and the wss path do, so the
// whole set lives in this partition alongside the HTTP client it mirrors.
#include "stdx/net/ws/frame.inl"
#include "stdx/net/ws/handshake.inl"
#include "stdx/net/ws/websocket.inl"
#include "stdx/net/ws/client.inl"
// The async surface (Listener + AsyncWebSocket driven by Reactor::Task) layers
// on the sync core and the reactor; it self-gates on the execution/async-task
// macros, so it compiles to nothing when the stdexec backend is absent.
#include "stdx/net/ws/async.inl"

#pragma once

/**
 * @namespace stdx::crypto
 * @brief Cryptography operations: hashing, signing, and symmetric encryption.
 */
namespace stdx::crypto {
    inline constexpr usize ED25519_PUBLIC_KEY_BYTES = 32; ///< Ed25519 public key size in bytes.
    inline constexpr usize ED25519_PRIVATE_KEY_BYTES = 32; ///< Ed25519 private (seed) key size in bytes.
    inline constexpr usize ED25519_SIGNATURE_BYTES = 64; ///< Ed25519 signature size in bytes.

    inline constexpr usize AES_GCM_KEY_BYTES = 32; ///< AES-256-GCM key size in bytes.
    inline constexpr usize AES_GCM_NONCE_BYTES = 12; ///< AES-256-GCM nonce/IV size in bytes (96-bit, the GCM-recommended length).
    inline constexpr usize AES_GCM_TAG_BYTES = 16; ///< AES-256-GCM authentication tag size in bytes.

    #ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
    /**
     * @brief Drains and formats the OpenSSL error queue into a message.
     * @param context A short prefix describing the operation that failed.
     * @return {@code context} followed by the most recent OpenSSL error string.
     *
     * OpenSSL reports failures through a per-thread error queue rather than a
     * return code that carries detail, so a bare "operation failed" throws away
     * the reason. This pulls the top entry (the proximate cause), clears the rest
     * of the queue so a later unrelated call cannot read a stale error, and
     * returns a message suitable for a {@code CryptoException}.
     */
    [[nodiscard]]
    String openssl_error(StringView context) {
        const unsigned long code = ERR_get_error();
        char buffer[256];
        if (code != 0) {
            ERR_error_string_n(code, buffer, sizeof(buffer));
            ERR_clear_error(); // discard any remaining queued errors
            return Ops::fmt("{}: {}", context, buffer);
        }
        return String(context);
    }

    /**
     * @brief Returns {@code true} if {@code actual} matches any of {@code candidates}.
     * @param actual The algorithm name to look up.
     * @param candidates The accepted name variants for a single algorithm.
     * @return {@code true} if a match is found.
     */
    [[nodiscard]]
    bool is_algorithm(StringView actual, Span<const StringView> candidates) {
        for (StringView candidate : candidates) {
            if (actual == candidate) {
                return true;
            }
        }
        return false;
    }

    static_assert(EVP_MAX_MD_SIZE >= 64); ///< Sanity: OpenSSL can hold a SHA-512 digest.
    #endif
}

#pragma once

using stdx::collections::Vector;
using stdx::io::ByteBuffer;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::crypto
 * @brief Cryptography operations: hashing, signing, and symmetric encryption.
 */
export namespace stdx::crypto {
    /**
     * @class MessageDigest
     * @brief Stateful hash engine.
     *
     * Data is fed incrementally via {@code update()}, and the final digest is
     * produced by {@code digest()}, which also resets the engine for reuse.
     *
     * @code{.cpp}
     * MessageDigest md = MessageDigest::instance("SHA-256");
     * md.update(chunk1);
     * md.update(chunk2);
     * ByteBuffer hash = md.digest(); // resets internal state
     * @endcode
     */
    class MessageDigest {
    private:
        MessageDigestAlgorithm _algorithm; ///< The selected hash algorithm.
        Vector<u8> _buffer; ///< Accumulates data fed via update().

        /**
         * @brief Maps the algorithm enum to an OpenSSL message-digest object.
         * @return A non-owning pointer to a static {@code EVP_MD}.
         *
         * BLAKE2b-256 is produced from OpenSSL's blake2b512 followed by
         * truncation to 32 bytes in {@code compute()}: OpenSSL exposes the
         * 512-bit BLAKE2b variant, and a 256-bit digest is its first 32 bytes.
         */
        [[nodiscard]]
        const EVP_MD* md() const noexcept {
            switch (_algorithm) {
                case MessageDigestAlgorithm::SHA_256:
                    return EVP_sha256();
                case MessageDigestAlgorithm::SHA_512:
                    return EVP_sha512();
                case MessageDigestAlgorithm::BLAKE2B_256:
                    return EVP_blake2b512();
            }
            System::unreachable();
        }

        /**
         * @brief Computes the hash of {@code data} without touching {@code buffer}.
         * @param data The input bytes.
         * @return The raw hash output (truncated to 32 bytes for BLAKE2b-256).
         * @throws HashFailedException if the underlying hash function reports an error.
         */
        [[nodiscard]]
        THROWS(HashFailedException)
        ByteBuffer compute(Span<const u8> data) const {
            EVP_MD_CTX* ctx = EVP_MD_CTX_new();
            if (ctx == nullptr) {
                throw HashFailedException(openssl_error("EVP_MD_CTX_new failed"));
            }

            // Guarantee the context is freed on every exit path, including the
            // throwing ones below - OpenSSL contexts are not RAII on their own.
            auto free_ctx = [ctx] -> void {
                EVP_MD_CTX_free(ctx);
            };

            u8 raw[EVP_MAX_MD_SIZE];
            unsigned int raw_len = 0;

            if (EVP_DigestInit_ex(ctx, md(), nullptr) != 1 ||
                EVP_DigestUpdate(ctx, data.data(), data.size()) != 1 ||
                EVP_DigestFinal_ex(ctx, raw, &raw_len) != 1) {
                const String message = openssl_error("Hash computation failed");
                free_ctx();
                throw HashFailedException(message);
            }
            free_ctx();

            // BLAKE2B_256 is blake2b512 truncated to its first 256 bits.
            const usize out_len = _algorithm == MessageDigestAlgorithm::BLAKE2B_256
                ? 32uz
                : static_cast<usize>(raw_len);

            ByteBuffer out(out_len, 0);
            stdx::ranges::copy(Span<const u8>(raw, out_len), out.begin());
            return out;
        }
    protected:
        explicit MessageDigest(MessageDigestAlgorithm algorithm = MessageDigestAlgorithm::SHA_256):
            _algorithm{algorithm} {}
    public:
        /**
         * @brief Returns a {@code MessageDigest} for the named algorithm.
         * @param algorithm The algorithm name.
         * @return A new {@code MessageDigest} instance.
         * @throws NoSuchAlgorithmException if the algorithm is not recognized.
         *
         * Accepted names: {@code "SHA-256"}, {@code "SHA256"}, {@code "SHA-512"},
         * {@code "SHA512"}, {@code "BLAKE2b-256"}, {@code "BLAKE2B-256"}, {@code "BLAKE2b256"}.
         */
        [[nodiscard]]
        THROWS(NoSuchAlgorithmException)
        static MessageDigest instance(StringView algorithm) {
            if (is_algorithm(algorithm, Array<StringView, 2>{"SHA-256", "SHA256"})) {
                return MessageDigest(MessageDigestAlgorithm::SHA_256);
            }
            if (is_algorithm(algorithm, Array<StringView, 2>{"SHA-512", "SHA512"})) {
                return MessageDigest(MessageDigestAlgorithm::SHA_512);
            }
            if (is_algorithm(algorithm, Array<StringView, 3>{"BLAKE2b-256", "BLAKE2B-256", "BLAKE2b256"})) {
                return MessageDigest(MessageDigestAlgorithm::BLAKE2B_256);
            }
            throw NoSuchAlgorithmException("Unsupported MessageDigest algorithm");
        }
        /**
         * @brief Returns a {@code MessageDigest} for the given algorithm enum value.
         * @param algorithm The algorithm enum value.
         * @return A new {@code MessageDigest} instance.
         *
         * Prefer this overload when the algorithm is known at compile time.
         */
        [[nodiscard]]
        static MessageDigest instance(MessageDigestAlgorithm algorithm) {
            return MessageDigest(algorithm);
        }
        /**
         * @brief Feeds {@code data} into the running digest without finalizing.
         * @param data The bytes to add.
         */
        void update(Span<const u8> data) {
            _buffer.insert(_buffer.end(), data.begin(), data.end());
        }
        /**
         * @brief Finlalizes the digest of all updated data and resets internal state.
         * @return The raw hash bytes.
         * @throws HashFailedException if the hash computation fails.
         */
        [[nodiscard]]
        THROWS(HashFailedException)
        ByteBuffer digest() {
            ByteBuffer result = compute(Span<const u8>(_buffer.data(), _buffer.size()));
            _buffer.clear();
            return result;
        }
        /**
         * @brief Feeds {@code data} then finalizes, equivalent to {@code update(data); digest()}.
         * @param data The bytes to hash.
         * @return The raw hash bytes.
         * @throws HashFailedException if the hash computation fails.
         */
        [[nodiscard]]
        THROWS(HashFailedException)
        ByteBuffer digest(Span<const u8> data) {
            update(data);
            return digest();
        }
        /**
         * @brief One-shot static convenience that hashes {@code data} without constructing an instance.
         * @param algorithm The algorithm to use.
         * @param data The bytes to hash.
         * @return The raw hash bytes.
         * @throws HashFailedException if the hash computation fails.
         */
        [[nodiscard]]
        THROWS(HashFailedException)
        static ByteBuffer digest(MessageDigestAlgorithm algorithm, Span<const u8> data) {
            return MessageDigest(algorithm).digest(data);
        }
    };
}
#endif

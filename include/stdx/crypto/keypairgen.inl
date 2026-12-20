#pragma once

using stdx::io::ByteBuffer;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::crypto
 * @brief Cryptography operations: hashing, signing, and symmetric encryption.
 */
export namespace stdx::crypto {
    /**
     * @class KeyPairGenerator
     * @brief Generates asymmetric key pairs.
     *
     * @code{.cpp}
     * // Enum-based (preferred when algorithm is known at compile time):
     * KeyPairGenerator kpg = KeyPairGenerator::instance(KeyPairGenerator::Algorithm::ED25519);
     *
     * // String-based (useful when algorithm comes from config/data):
     * KeyPairGenerator kpg = KeyPairGenerator::instance("Ed25519");
     *
     * KeyPair kp = kpg.generate_key_pair();
     * @endcode
     */
    class KeyPairGenerator {
    public:
        /**
         * @enum Algorithm
         * @brief Compile-time-safe selector for {@code KeyPairGenerator} algorithms.
         */
        enum class Algorithm : u8 {
            ED25519, ///< Edwards-curve Digital Signature Algorithm on Curve25519.
        };
    private:
        Algorithm _algorithm; ///< The selected asymmetric algorithm.
    protected:
        explicit KeyPairGenerator(Algorithm algorithm):
            _algorithm{algorithm} {}
    public:
        /**
         * @brief Returns a {@code KeyPairGenerator} for the named algorithm.
         * @param algorithm The algorithm name.
         * @return A new {@code KeyPairGenerator} instance.
         * @throws NoSuchAlgorithmException if the algorithm is not recognized.
         *
         * Accepted names: {@code "Ed25519"}, {@code "ED25519"}.
         */
        [[nodiscard]]
        THROWS(NoSuchAlgorithmException)
        static KeyPairGenerator instance(StringView algorithm) {
            if (!is_algorithm(algorithm, Array<StringView, 2>{"Ed25519", "ED25519"})) {
                throw NoSuchAlgorithmException("Unsupported KeyPairGenerator algorithm");
            }
            return KeyPairGenerator(Algorithm::ED25519);
        }

        /**
         * @brief Returns a {@code KeyPairGenerator} for the given algorithm enum value.
         * @param algorithm The algorithm enum value.
         * @return A new {@code KeyPairGenerator} instance.
         */
        [[nodiscard]]
        static KeyPairGenerator instance(Algorithm algorithm) {
            return KeyPairGenerator(algorithm);
        }

        /**
         * @brief Generates a new key pair.
         * @return A {@code KeyPair} containing a fresh {@code PublicKey} and {@code PrivateKey}.
         * @throws KeyGenerationException if the underlying key generation fails.
         *
         * The private key is OpenSSL's raw 32-byte Ed25519 seed and the public
         * key its raw 32-byte point encoding, both extracted via the
         * {@code EVP_PKEY_get_raw_*} accessors so the stored bytes carry no
         * ASN.1/DER wrapping.
         */
        [[nodiscard]]
        THROWS(KeyGenerationException)
        KeyPair generate_key_pair() const {
            if (_algorithm != Algorithm::ED25519) {
                throw NoSuchAlgorithmException("Unsupported key pair algorithm");
            }

            EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, nullptr);
            if (ctx == nullptr) {
                throw KeyGenerationException(openssl_error("EVP_PKEY_CTX_new_id failed"));
            }

            EVP_PKEY* pkey = nullptr;
            if (EVP_PKEY_keygen_init(ctx) != 1 || EVP_PKEY_keygen(ctx, &pkey) != 1) {
                const String message = openssl_error("Ed25519 key generation failed");
                EVP_PKEY_CTX_free(ctx);
                throw KeyGenerationException(message);
            }
            EVP_PKEY_CTX_free(ctx);

            ByteBuffer pub_bytes(ED25519_PUBLIC_KEY_BYTES, 0);
            ByteBuffer priv_bytes(ED25519_PRIVATE_KEY_BYTES, 0);
            usize pub_len = pub_bytes.size();
            usize priv_len = priv_bytes.size();

            if (EVP_PKEY_get_raw_public_key(pkey, pub_bytes.data(), &pub_len) != 1 ||
                EVP_PKEY_get_raw_private_key(pkey, priv_bytes.data(), &priv_len) != 1) {
                const String message = openssl_error("Failed to extract Ed25519 key material");
                EVP_PKEY_free(pkey);
                throw KeyGenerationException(message);
            }
            EVP_PKEY_free(pkey);

            return KeyPair {
                .public_key = PublicKey("Ed25519", Span<const u8>(pub_bytes.data(), pub_len)),
                .private_key = PrivateKey("Ed25519", Span<const u8>(priv_bytes.data(), priv_len)),
            };
        }
    };
}
#endif

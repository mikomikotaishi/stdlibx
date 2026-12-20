#pragma once

using stdx::io::ByteBuffer;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::crypto
 * @brief Cryptography operations: hashing, signing, and symmetric encryption.
 */
export namespace stdx::crypto {
    /**
     * @enum CipherMode
     * @brief Selects whether a {@code Cipher} encrypts or decrypts.
     */
    enum class CipherMode : u8 {
        ENCRYPT_MODE, ///< Cipher will encrypt plaintext to ciphertext.
        DECRYPT_MODE, ///< Cipher will decrypt ciphertext to plaintext.
    };

    /**
     * @class KeyGenerator
     * @brief Generates secret (symmetric) keys.
     *
     * @code{.cpp}
     * // Enum-based (preferred):
     * KeyGenerator kg = KeyGenerator::instance(KeyGenerator::Algorithm::AES_256_GCM);
     *
     * // String-based:
     * KeyGenerator kg = KeyGenerator::instance("AES-256-GCM");
     *
     * SecretKey key = kg.generate_key();
     * @endcode
     */
    class KeyGenerator {
    public:
        /**
         * @enum Algorithm
         * @brief Compile-time-safe selector for {@code KeyGenerator} algorithms.
         */
        enum class Algorithm : u8 {
            AES_256_GCM, ///< AES-256 in Galois/Counter Mode (AEAD).
        };
    private:
        Algorithm _algorithm; ///< The selected symmetric algorithm.
        mutable SecureRandom _rng; ///< Entropy source for key material.
    protected:
        explicit KeyGenerator(Algorithm algorithm):
            _algorithm{algorithm} {}
    public:
        /**
         * @brief Returns a {@code KeyGenerator} for the named algorithm.
         * @param algorithm The algorithm name.
         * @return A new {@code KeyGenerator} instance.
         * @throws NoSuchAlgorithmException if the algorithm is not recognized.
         *
         * Accepted names: {@code "AES-256-GCM"}, {@code "AES/GCM/NoPadding"},
         * {@code "AES_256_GCM"}, {@code "aes-256-gcm"}.
         */
        [[nodiscard]]
        THROWS(NoSuchAlgorithmException)
        static KeyGenerator instance(StringView algorithm) {
            if (!is_algorithm(
                    algorithm,
                    Array<StringView, 4>{"AES-256-GCM", "AES/GCM/NoPadding", "AES_256_GCM", "aes-256-gcm"}
                )) {
                throw NoSuchAlgorithmException("Unsupported KeyGenerator algorithm");
            }
            return KeyGenerator(Algorithm::AES_256_GCM);
        }

        /**
        * @brief Returns a {@code KeyGenerator} for the given algorithm enum value.
        * @param algorithm The algorithm enum value.
        * @return A new {@code KeyGenerator} instance.
        */
        [[nodiscard]]
        static KeyGenerator instance(Algorithm algorithm) {
            return KeyGenerator(algorithm);
        }

        /**
        * @brief Generates a new random secret key suitable for the configured algorithm.
        * @return A new {@code SecretKey}.
        * @throws NoSuchAlgorithmException if the algorithm is not supported.
        */
        [[nodiscard]]
        THROWS(NoSuchAlgorithmException)
        SecretKey generate_key() const {
            if (_algorithm != Algorithm::AES_256_GCM) {
                throw NoSuchAlgorithmException("Unsupported key generation algorithm");
            }

            ByteBuffer key = _rng.next_bytes(AES_GCM_KEY_BYTES);
            return SecretKey("AES-256-GCM", Span<const u8>(key.data(), key.size()));
        }
    };

    /**
     * @class Cipher
     * @brief Symmetric encryption/decryption engine.
     *
     * The transformation string follows the Java convention
     * {@code "Algorithm/Mode/Padding"} (e.g. {@code "AES/GCM/NoPadding"}),
     * though names such as {@code "AES-256-GCM"} are also accepted.
     *
     * For AES-256-GCM (AEAD), the ciphertext format is:
     * {@code [ nonce (12 B) | tag (16 B) | ciphertext ]}
     *
     * @code{.cpp}
     * Cipher cipher = Cipher::instance("AES/GCM/NoPadding");
     * cipher.init(CipherMode::ENCRYPT_MODE, secretKey);
     * ByteBuffer ciphertext = cipher.do_final(plaintext);
     *
     * cipher.init(CipherMode::DECRYPT_MODE, secretKey);
     * ByteBuffer plaintext = cipher.do_final(ciphertext);
     * @endcode
     */
    class Cipher {
    private:
        String _transformation; ///< The transformation string used to construct this cipher.
        CipherMode _mode; ///< Current operating mode (set by init()).
        SecretKey _key; ///< The key to encrypt/decrypt with (set by init()).
        bool _initialized; ///< Whether init() has been called successfully.
        mutable SecureRandom _rng; ///< Entropy source for nonce generation.

        /**
         * @brief Encrypts {@code input}, producing {@code nonce || tag || ciphertext}.
         * @throws AEADBadTagException if the OpenSSL encryption pipeline fails.
         */
        [[nodiscard]]
        THROWS(AEADBadTagException)
        ByteBuffer encrypt(Span<const u8> input, Span<const u8> key_material) const {
            ByteBuffer nonce(AES_GCM_NONCE_BYTES, 0);
            _rng.next_bytes(Span<u8>(nonce.data(), nonce.size()));

            // Layout: [ nonce | tag | ciphertext ]. GCM is a stream cipher, so
            // ciphertext length equals plaintext length.
            ByteBuffer output(AES_GCM_NONCE_BYTES + AES_GCM_TAG_BYTES + input.size(), 0);
            stdx::ranges::copy(nonce, output.begin());

            u8* tag_out = output.data() + AES_GCM_NONCE_BYTES;
            u8* cipher_out = tag_out + AES_GCM_TAG_BYTES;

            EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
            if (ctx == nullptr) {
                throw AEADBadTagException(openssl_error("EVP_CIPHER_CTX_new failed"));
            }

            i32 len = 0;
            bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1
                && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, AES_GCM_NONCE_BYTES, nullptr) == 1
                && EVP_EncryptInit_ex(ctx, nullptr, nullptr, key_material.data(), nonce.data()) == 1;

            if (ok) {
                // A zero-length plaintext is valid (GCM then authenticates the
                // empty string); EVP_EncryptUpdate tolerates a null/!count input.
                ok = EVP_EncryptUpdate(
                    ctx, cipher_out, &len, input.data(), static_cast<i32>(input.size())
                ) == 1;
            }
            i32 final_len = 0;
            if (ok) {
                // GCM emits no trailing block, but the finalize call is required
                // for the tag to be computed.
                ok = EVP_EncryptFinal_ex(ctx, cipher_out + len, &final_len) == 1
                    && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, AES_GCM_TAG_BYTES, tag_out) == 1;
            }

            const String message = ok ? ""s : openssl_error("AES-256-GCM encryption failed");
            EVP_CIPHER_CTX_free(ctx);
            if (ok) {
                throw AEADBadTagException(message);
            }
            return output;
        }

        /**
         * @brief Decrypts {@code nonce || tag || ciphertext}, verifying the tag.
         * @throws AEADBadTagException if authentication fails or the pipeline errors.
         * @throws InvalidArgumentException if the input is too short to hold the header.
         */
        [[nodiscard]]
        THROWS(AEADBadTagException, InvalidArgumentException)
        ByteBuffer decrypt(Span<const u8> input, Span<const u8> key_material) const {
            if (input.size() < AES_GCM_NONCE_BYTES + AES_GCM_TAG_BYTES) {
                throw InvalidArgumentException("Ciphertext is too short for AES-256-GCM payload");
            }

            const u8* nonce = input.data();
            u8* tag = const_cast<u8*>(input.data() + AES_GCM_NONCE_BYTES);
            const u8* cipher_text = input.data() + AES_GCM_NONCE_BYTES + AES_GCM_TAG_BYTES;
            const usize cipher_text_size = input.size() - AES_GCM_NONCE_BYTES - AES_GCM_TAG_BYTES;

            ByteBuffer plain(cipher_text_size, 0);

            EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
            if (ctx == nullptr) {
                throw AEADBadTagException(openssl_error("EVP_CIPHER_CTX_new failed"));
            }

            i32 len = 0;
            bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1
                && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, AES_GCM_NONCE_BYTES, nullptr) == 1
                && EVP_DecryptInit_ex(ctx, nullptr, nullptr, key_material.data(), nonce) == 1;

            if (ok) {
                ok = EVP_DecryptUpdate(
                    ctx, plain.data(), &len, cipher_text, static_cast<i32>(cipher_text_size)
                ) == 1 && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, AES_GCM_TAG_BYTES, tag) == 1;
            }

            // EVP_DecryptFinal_ex returns 0 (without touching the error queue)
            // precisely when the tag does not verify. That is the authentication
            // failure the caller must see as AEADBadTagException, not a generic
            // error, so it is not routed through openssl_error().
            bool authentic = false;
            if (ok) {
                i32 final_len = 0;
                authentic = EVP_DecryptFinal_ex(ctx, plain.data() + len, &final_len) == 1;
            }

            const bool pipeline_failed = !ok;
            const String message = pipeline_failed ? openssl_error("AES-256-GCM decryption failed") : ""s;
            EVP_CIPHER_CTX_free(ctx);

            if (pipeline_failed) {
                throw AEADBadTagException(message);
            }
            if (!authentic) {
                throw AEADBadTagException("Cipher authentication failed");
            }
            return plain;
        }
    protected:
        explicit Cipher(StringView transformation):
            _transformation{transformation}, _mode{CipherMode::ENCRYPT_MODE}, _key{}, _initialized{false} {}
    public:
        /**
         * @brief Returns a {@code Cipher} for the named transformation.
         * @param transformation The transformation name.
         * @return A new, uninitialized {@code Cipher} instance.
         * @throws NoSuchAlgorithmException if the transformation is not recognized.
         *
         * Accepted names: {@code "AES-256-GCM"}, {@code "AES/GCM/NoPadding"},
         * {@code "AES_256_GCM"}, {@code "aes-256-gcm"}.
         */
        [[nodiscard]]
        THROWS(NoSuchAlgorithmException)
        static Cipher instance(StringView transformation) {
            if (!is_algorithm(
                    transformation,
                    Array<StringView, 4>{"AES-256-GCM", "AES/GCM/NoPadding", "AES_256_GCM", "aes-256-gcm"}
                )) {
                throw NoSuchAlgorithmException("Unsupported cipher transformation");
            }
            return Cipher(transformation);
        }

        /**
         * @brief Initializes the cipher for encryption or decryption with the given key.
         * @param mode The operating mode.
         * @param key The secret key to use; must be non-empty and the correct size.
         * @throws InvalidKeyException if the key is empty or the wrong size.
         */
        THROWS(InvalidKeyException)
        void init(CipherMode mode, const SecretKey& key) {
            if (key.empty()) {
                throw InvalidKeyException("Cipher key cannot be empty");
            }
            if (key.encoded().size() != AES_GCM_KEY_BYTES) {
                throw InvalidKeyException("Invalid AES-256-GCM key size");
            }

            _mode = mode;
            _key = key;
            _initialized = true;
        }

        /**
         * @brief Encrypts or decrypts {@code input} in a single step and returns the result.
         * @param input The plaintext (encrypt) or nonce || tag || ciphertext (decrypt).
         * @return The ciphertext (encrypt) or plaintext (decrypt).
         * @throws AEADBadTagException if the authentication tag is invalid (decrypt only).
         * @throws InvalidArgumentException if the ciphertext is too short (decrypt only).
         * @throws IllegalStateException if {@code init()} has not been called.
         *
         * In {@code ENCRYPT_MODE}, prepends a random nonce and the GCM tag; in
         * {@code DECRYPT_MODE}, strips both and verifies the tag before returning
         * plaintext.
         */
        [[nodiscard]]
        THROWS(AEADBadTagException, InvalidArgumentException, IllegalStateException)
        ByteBuffer do_final(Span<const u8> input) const {
            if (!_initialized) {
                throw IllegalStateException("Cipher is not initialized");
            }

            const Span<const u8> key_material = _key.encoded();
            if (_mode == CipherMode::ENCRYPT_MODE) {
                return encrypt(input, key_material);
            }
            return decrypt(input, key_material);
        }
    };
}
#endif

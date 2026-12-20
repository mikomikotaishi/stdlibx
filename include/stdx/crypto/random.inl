#pragma once

using stdx::io::ByteBuffer;

#ifdef STDLIBX_EXTENSIONS_COMPILE_CRYPTO_OPENSSL_LIBRARY
/**
 * @namespace stdx::crypto
 * @brief Cryptography operations: hashing, signing, and symmetric encryption.
 */
export namespace stdx::crypto {
    /**
     * @class SecureRandom
     * @brief Cryptographically secure random number and byte generator.
     *
     * All output is produced by OpenSSL's {@code RAND_bytes}, which draws from
     * the library's CSPRNG seeded by the operating system's secure random
     * facility.
     */
    class SecureRandom {
    private:
        /**
         * @brief Fills {@code dst} with {@code len} CSPRNG bytes or throws.
         * @throws CryptoException if {@code RAND_bytes} reports failure.
         *
         * RAND_bytes returns 1 only on success; anything else means the CSPRNG
         * could not produce the requested bytes (e.g. the entropy source failed),
         * which must not be silently treated as valid randomness.
         */
        THROWS(CryptoException)
        static void fill(u8* dst, usize len) {
            if (len == 0) {
                return;
            }
            if (RAND_bytes(dst, static_cast<i32>(len)) != 1) {
                throw CryptoException(openssl_error("RAND_bytes failed"));
            }
        }
    public:
        SecureRandom() = default;

        /**
         * @brief Returns a cryptographically secure random value in {@code [min, max)}.
         * @param min Inclusive lower bound.
         * @param max Exclusive upper bound.
         * @return A random value in {@code [min, max)}.
         * @throws InvalidArgumentException if {@code min >= max}.
         *
         * Integer results use rejection sampling against the largest multiple of
         * the range that fits in the sampled width, which removes the modulo bias
         * a plain {@code raw % range} would introduce.
         */
        template <Numeric T>
            requires (NotSameAs<T, bool>)
        [[nodiscard]]
        THROWS(InvalidArgumentException)
        T next(T min, T max) {
            if (min >= max) {
                throw InvalidArgumentException("min must be less than max");
            }
            if constexpr (Integral<T>) {
                // Unbiased rejection sampling at 64-bit width.
                //
                // threshold = 2^64 mod range, computed as (-range) % range.
                // Samples in [threshold, 2^64) number floor(2^64/range)*range,
                // an exact multiple of range, so reducing them mod range is
                // uniform. (-range) % range == 0 for range == 1 or any power of
                // two, so no sample is ever rejected in those cases.
                const u64 range = static_cast<u64>(max) - static_cast<u64>(min);
                const u64 threshold = (-range) % range;
                u64 raw;
                do {
                    fill(reinterpret_cast<u8*>(&raw), sizeof(raw));
                } while (raw < threshold);
                return static_cast<T>(static_cast<u64>(min) + (raw % range));
            } else if constexpr (FloatingPoint<T>) {
                u64 bits;
                fill(reinterpret_cast<u8*>(&bits), sizeof(bits));
                // Convert 53 random bits to a value in [0, 1)
                const f64 unit = static_cast<f64>(bits >> 11) * (1.0 / static_cast<f64>(1ull << 53));
                return static_cast<T>(unit) * (max - min) + min;
            }
        }

        /**
         * @brief Returns a cryptographically secure random integer in {@code [0, max)}.
         * @param max Exclusive upper bound.
         * @throws InvalidArgumentException if {@code max <= 0}.
         */
        template <Integral Int>
            requires (NotSameAs<Int, bool>)
        [[nodiscard]]
        THROWS(InvalidArgumentException)
        Int next(Int max = NumericLimits<Int>::max()) {
            return next<Int>(Int{0}, max);
        }

        /**
         * @brief Returns a cryptographically secure random floating-point value in {@code [0, max)}.
         * @param max Exclusive upper bound.
         * @throws InvalidArgumentException if {@code max <= 0}.
         */
        template <FloatingPoint Flt>
        [[nodiscard]]
        THROWS(InvalidArgumentException)
        Flt next(Flt max = NumericLimits<Flt>::max()) {
            return next<Flt>(Flt{0}, max);
        }

        /**
         * @brief Returns a cryptographically secure random value in {@code [0, 1)}.
         *
         * Generates 53 bits of CSPRNG output and scales to the double-precision
         * unit interval, matching the bit-width used by {@code Random::next_unit<f64>()}.
         *
         * @throws CryptoException if the underlying CSPRNG fails.
         */
        template <FloatingPoint Flt = f64>
        [[nodiscard]]
        THROWS(CryptoException)
        Flt next_unit() {
            u64 bits;
            fill(reinterpret_cast<u8*>(&bits), sizeof(bits));
            return static_cast<Flt>(static_cast<f64>(bits >> 11) * (1.0 / static_cast<f64>(1ull << 53)));
        }

        /**
         * @brief Returns {@code true} with cryptographically secure probability {@code probability}.
         * @param probability Clamped to {@code [0, 1]}.
         * @throws CryptoException if the underlying CSPRNG fails.
         */
        [[nodiscard]]
        THROWS(CryptoException)
        bool chance(f64 probability = 0.5) {
            // Must static_cast 0.0 and 1.0 to f64 due to GCC treating _Float64 and double differently
            return next_unit() < Math::clamp(probability, static_cast<f64>(0.0), static_cast<f64>(1.0));
        }

        /**
         * @brief Fills {@code out} with cryptographically secure random bytes in-place.
         * @param out The buffer to fill.
         * @throws CryptoException if the underlying CSPRNG fails.
         */
        THROWS(CryptoException)
        void next_bytes(Span<u8> out) {
            fill(out.data(), out.size());
        }

        /**
         * @brief Returns a new buffer of {@code size} cryptographically secure random bytes.
         * @param size The number of random bytes to generate.
         * @return A {@code ByteBuffer} of length {@code size} filled with random data.
         * @throws CryptoException if the underlying CSPRNG fails.
         */
        [[nodiscard]]
        THROWS(CryptoException)
        ByteBuffer next_bytes(usize size) {
            ByteBuffer out(size, 0);
            next_bytes(Span<u8>(out.data(), out.size()));
            return out;
        }
    };
}
#endif

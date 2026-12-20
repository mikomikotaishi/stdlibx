#pragma once

using stdx::collections::HashMap;
using stdx::io::Cerr;
using stdx::io::Cin;
using stdx::io::Cout;
using stdx::io::IOErrc;
using stdx::io::InputStream;
using stdx::io::File;
using stdx::io::OutputStream;
using stdx::meta::AddRvalueReferenceType;
using stdx::meta::IsNothrowAssignableValue;
using stdx::meta::IsNothrowInvocableReturnValue;
using stdx::meta::IsNothrowInvocableValue;
using stdx::meta::IsNothrowMoveConstructibleValue;
using stdx::meta::RemoveReferenceType;
using stdx::meta::TypeIdentityType;
using stdx::sys::Runtime;
using stdx::time::LocalTime;
using stdx::time::Milliseconds;
using stdx::time::Nanoseconds;
using stdx::time::Seconds;
using stdx::time::SteadyClock;
using stdx::time::SystemClock;

/**
 * @namespace stdx::core
 * @brief The core objects of the standard library.
 */
export namespace stdx::core {
    /**
     * @class System
     * @brief Utility class for system-level operations, constants, and global streams.
     */
    class System final {
    public:
        static constexpr auto EXIT_SUCCESS = ::stdx::core::EXIT_SUCCESS;
        static constexpr auto EXIT_FAILURE = ::stdx::core::EXIT_FAILURE;

        static constexpr auto HUGE_VAL = ::stdx::core::HUGE_VAL;
        static constexpr auto HUGE_VALF = ::stdx::core::HUGE_VALF;
        static constexpr auto HUGE_VALL = ::stdx::core::HUGE_VALL;
        static constexpr auto INFINITY = ::stdx::core::INFINITY;
        static constexpr auto NAN = ::stdx::core::NAN;
        #ifdef __APPLE__
        static inline const int MATH_ERRHANDLING = ::stdx::core::MATH_ERRHANDLING;
        #else
        static constexpr auto MATH_ERRHANDLING = ::stdx::core::MATH_ERRHANDLING;
        #endif
        static constexpr auto MATH_ERRNO = ::stdx::core::MATH_ERRNO;
        static constexpr auto MATH_ERREXCEPT = ::stdx::core::MATH_ERREXCEPT;
        static constexpr auto FP_NORMAL = ::stdx::core::FP_NORMAL;
        static constexpr auto FP_SUBNORMAL = ::stdx::core::FP_SUBNORMAL;
        static constexpr auto FP_ZERO = ::stdx::core::FP_ZERO;
        static constexpr auto FP_INFINITE = ::stdx::core::FP_INFINITE;
        static constexpr auto FP_NAN = ::stdx::core::FP_NAN;

        static constexpr auto RAND_MAX = ::stdx::core::RAND_MAX;

        static constexpr auto FE_ALL_EXCEPT = ::stdx::core::FE_ALL_EXCEPT;
        static constexpr auto FE_DIVBYZERO = ::stdx::core::FE_DIVBYZERO;
        static constexpr auto FE_INEXACT = ::stdx::core::FE_INEXACT;
        static constexpr auto FE_INVALID = ::stdx::core::FE_INVALID;
        static constexpr auto FE_OVERFLOW = ::stdx::core::FE_OVERFLOW;
        static constexpr auto FE_UNDERFLOW = ::stdx::core::FE_UNDERFLOW;

        static constexpr auto FE_TONEAREST = ::stdx::core::FE_TONEAREST;
        static constexpr auto FE_DOWNWARD = ::stdx::core::FE_DOWNWARD;
        static constexpr auto FE_UPWARD = ::stdx::core::FE_UPWARD;
        static constexpr auto FE_TOWARDZERO = ::stdx::core::FE_TOWARDZERO;

        static inline const auto FE_DFL_ENV = ::stdx::core::FE_DFL_ENV;
    private:
        class GlobalInputStream {
        public:
            [[nodiscard]]
            virtual operator const InputStream&() const noexcept = 0;

            [[nodiscard]]
            virtual operator File::Handle*() const noexcept = 0;

            [[nodiscard]]
            virtual String readln() const = 0;

            [[nodiscard]]
            virtual String readln(StringView prompt) const = 0;

            virtual int sync() const noexcept = 0;
        };

        class GlobalOutputStream {
        public:
            [[nodiscard]]
            virtual operator const OutputStream&() const noexcept = 0;

            [[nodiscard]]
            virtual operator File::Handle*() const noexcept = 0;

            virtual void flush() const = 0;
        };
    public:
        System() = DELETE_METHOD("System is a static utility class and cannot be instantiated.");

        class In final : public GlobalInputStream {
        private:
            inline static const InputStream& in = Cin;

            friend class System;

            In() noexcept = default;
            ~In() = default;
            In(const In&) = DELETE_METHOD("System::In is not copyable.");
            In& operator=(const In&) = DELETE_METHOD("System::In is not copyable.");
        public:
            [[nodiscard]]
            operator const InputStream&() const noexcept override {
                return in;
            }

            [[nodiscard]]
            operator InputStream&() const noexcept {
                return const_cast<InputStream&>(in);
            }

            [[nodiscard]]
            operator File::Handle*() const noexcept override {
                return File::stdin();
            }

            [[nodiscard]]
            String readln() const override {
                String line;
                stdx::io::getline(const_cast<InputStream&>(in), line);
                return line;
            }

            [[nodiscard]]
            String readln(StringView prompt) const override {
                stdx::io::print(File::stdout(), "{}", prompt);
                return readln();
            }

            int sync() const noexcept override {
                return Cin.sync();
            }
        };

        class Out final : public GlobalOutputStream {
        private:
            inline static const OutputStream& out = Cout;

            friend class System;

            Out() noexcept = default;
            ~Out() = default;
            Out(const Out&) = DELETE_METHOD("System::Out is not copyable.");
            Out& operator=(const Out&) = DELETE_METHOD("System::Out is not copyable.");
        public:
            [[nodiscard]]
            operator const OutputStream&() const noexcept override {
                return out;
            }

            [[nodiscard]]
            operator File::Handle*() const noexcept override {
                return File::stdout();
            }

            template <typename... Args>
            void print(FormatString<Args...> fmt, Args&&... args) const {
                stdx::io::print(File::stdout(), fmt, Ops::forward<Args>(args)...);
            }

            void printf(StringView fmt) const {
                stdx::io::printf(File::stdout(), fmt);
            }

            template <typename... Args>
            void printf(TypeIdentityType<PrintfString<Args...>> fmt, Args&&... args) const {
                stdx::io::printf(File::stdout(), fmt, Ops::forward<Args>(args)...);
            }

            template <typename... Args>
            void println(FormatString<Args...> fmt, Args&&... args) const {
                stdx::io::println(File::stdout(), fmt, Ops::forward<Args>(args)...);
            }

            template <typename T>
            void print(T&& x) const {
                stdx::io::print(File::stdout(), Ops::forward<T>(x));
            }

            template <NotConvertibleTo<StringView> T>
            void printf(T&& x) const {
                stdx::io::printf(File::stdout(), Ops::forward<T>(x));
            }

            void println() const {
                stdx::io::println(File::stdout());
            }

            template <typename T>
            void println(T&& x) const {
                stdx::io::println(File::stdout(), Ops::forward<T>(x));
            }

            void flush() const override {
                Cout.flush();
            }
        };

        class Err final : public GlobalOutputStream {
        private:
            inline static const OutputStream& err = Cerr;

            friend class System;

            Err() noexcept = default;
            ~Err() = default;
            Err(const Err&) = DELETE_METHOD("System::Err is not copyable.");
            Err& operator=(const Err&) = DELETE_METHOD("System::Err is not copyable.");
        public:
            [[nodiscard]]
            operator const OutputStream&() const noexcept override {
                return err;
            }

            [[nodiscard]]
            operator File::Handle*() const noexcept override {
                return File::stderr();
            }

            template <typename... Args>
            void print(FormatString<Args...> fmt, Args&&... args) const {
                stdx::io::print(File::stderr(), fmt, Ops::forward<Args>(args)...);
            }

            void printf(StringView fmt) const {
                stdx::io::printf(File::stderr(), fmt);
            }

            template <typename... Args>
            void printf(TypeIdentityType<PrintfString<Args...>> fmt, Args&&... args) const {
                stdx::io::printf(File::stderr(), fmt, Ops::forward<Args>(args)...);
            }

            template <typename... Args>
            void println(FormatString<Args...> fmt, Args&&... args) const {
                stdx::io::println(File::stderr(), fmt, Ops::forward<Args>(args)...);
            }

            template <typename T>
            void print(T&& x) const {
                stdx::io::print(File::stderr(), Ops::forward<T>(x));
            }

            template <NotConvertibleTo<StringView> T>
            void printf(T&& x) const {
                stdx::io::printf(File::stderr(), Ops::forward<T>(x));
            }

            void println() const {
                stdx::io::println(File::stderr());
            }

            template <typename T>
            void println(T&& x) const {
                stdx::io::println(File::stderr(), Ops::forward<T>(x));
            }

            void flush() const override {
                Cerr.flush();
            }
        };

        inline static const In in;
        inline static const Out out;
        inline static const Err err;

        [[nodiscard]]
        static u64 current_time_millis() noexcept {
            return static_cast<u64>(
                stdx::time::duration_cast<Milliseconds>(
                    SystemClock::now().time_since_epoch()
                ).count()
            );
        }

        [[nodiscard]]
        static String local_timestamp() {
            Instant<SystemClock> now = SystemClock::now();
            #if __cpp_lib_chrono >= 201907L
            LocalTime<Seconds> currentTime = stdx::time::current_zone()
                ->to_local(stdx::time::floor<Seconds>(now));
            return Ops::fmt("{:%Y-%m-%d %H:%M:%S}", currentTime);
            #else
            // libc++ ships no time-zone database yet; fall back to the C
            // library's local-time conversion.
            std::time_t time = SystemClock::to_time_t(now);
            char buffer[32]{};
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", std::localtime(&time));
            return String(buffer);
            #endif
        }

        [[nodiscard]]
        static u64 nano_time() noexcept {
            return static_cast<u64>(
                stdx::time::duration_cast<Nanoseconds>(
                    SteadyClock::now().time_since_epoch()
                ).count()
            );
        }

        [[nodiscard]]
        static StringView line_separator() noexcept {
            #ifdef _WIN32
            return "\r\n"sv;
            #else
            return "\n"sv;
            #endif
        }

        #ifdef __cpp_lib_unreachable
        [[noreturn]]
        static void unreachable() noexcept {
            Runtime::unreachable();
        }
        #endif

        [[noreturn]]
        static void terminate() noexcept {
            Runtime::terminate();
        }

        [[nodiscard]]
        static TerminateHandler get_terminate() noexcept {
            return Runtime::get_terminate();
        }

        static TerminateHandler set_terminate(TerminateHandler handler) noexcept {
            return Runtime::set_terminate(handler);
        }

        [[nodiscard]]
        static constexpr i32 uncaught_exceptions() noexcept {
            return Runtime::uncaught_exceptions();
        }

        [[nodiscard]]
        static ExceptionPointer current_exception() noexcept {
            return Runtime::current_exception();
        }

        [[noreturn]]
        static constexpr void rethrow_exception(ExceptionPointer p) {
            Runtime::rethrow_exception(p);
        }

        template <typename E>
        [[noreturn]]
        static constexpr void throw_with_nested(E&& e) {
            Runtime::throw_with_nested(Ops::forward<E>(e));
        }

        template <typename E>
        static constexpr void rethrow_if_nested(E&& e) {
            Runtime::rethrow_if_nested(Ops::forward<E>(e));
        }
    };
}

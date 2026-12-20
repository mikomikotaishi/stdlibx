#pragma once

/**
 * @namespace stdx::sys
 * @brief Standard library system operations.
 */
export namespace stdx::sys {
    using JumpBuffer = std::jmp_buf;

    /**
     * @class Runtime
     * @brief Utility class providing static wrappers for the C++ runtime.
     */
    class Runtime final {
    public:
        Runtime() = DELETE_METHOD("Runtime is a static utility class and cannot be instantiated.");

        [[noreturn]]
        static void long_jump(JumpBuffer env, i32 status) noexcept {
            std::longjmp(env, status);
        }

        #ifdef __cpp_lib_unreachable
        [[noreturn]]
        static void unreachable() noexcept {
            std::unreachable();
        }
        #endif

        #ifdef __cpp_lib_observable_checkpoint
        static void observable_checkpoint() noexcept {
            std::observable_checkpoint();
        }
        #endif

        [[nodiscard]]
        static constexpr bool is_constant_evaluated() noexcept {
            return std::is_constant_evaluated();
        }

        #ifdef __cpp_lib_debugging
        static void breakpoint() noexcept {
            std::breakpoint();
        }

        static void breakpoint_if_debugging() noexcept {
            std::breakpoint_if_debugging();
        }

        [[nodiscard]]
        static bool is_debugger_present() noexcept {
            return std::is_debugger_present();
        }
        #endif

        [[noreturn]]
        static void terminate() noexcept {
            std::terminate();
        }

        [[nodiscard]]
        static TerminateHandler get_terminate() noexcept {
            return std::get_terminate();
        }

        static TerminateHandler set_terminate(TerminateHandler handler) noexcept {
            return std::set_terminate(handler);
        }

        [[nodiscard]]
        static constexpr i32 uncaught_exceptions() noexcept {
            return std::uncaught_exceptions();
        }

        [[nodiscard]]
        static ExceptionPointer current_exception() noexcept {
            return std::current_exception();
        }

        [[noreturn]]
        static constexpr void rethrow_exception(ExceptionPointer p) {
            std::rethrow_exception(p);
        }

        template <typename E>
        [[noreturn]]
        static constexpr void throw_with_nested(E&& e) {
            std::throw_with_nested(Ops::forward<E>(e));
        }

        template <typename E>
        static constexpr void rethrow_if_nested(E&& e) {
            std::rethrow_if_nested(Ops::forward<E>(e));
        }
    };
}

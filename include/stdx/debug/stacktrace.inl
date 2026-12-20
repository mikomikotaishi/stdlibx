#pragma once

/**
 * @namespace stdx::debug
 * @brief Standard library debugging operations.
 */
export namespace stdx::debug {
    #ifdef __cpp_lib_stacktrace
    using StackTraceEntry = std::stacktrace_entry;

    template <typename Alloc>
    using BasicStackTrace = std::basic_stacktrace<Alloc>;

    using StackTrace = std::stacktrace;
    #endif
}
